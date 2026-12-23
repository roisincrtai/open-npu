// Generic PCI transport. One synchronous modern Virtio split queue.
// The guest submits buffers and consumes completions. All hardware is external.
#include <linux/module.h>
#include <linux/pci.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/delay.h>
#include <linux/idr.h>
#include <linux/kref.h>
#include <linux/dma-mapping.h>
#include <linux/virtio_pci.h>
#include "opennpu.h"

#define DEPTH 8
struct descriptor { __le64 addr; __le32 len; __le16 flags, next; };
struct memory {
    struct descriptor desc[DEPTH];
    struct { __le16 flags, index, entries[DEPTH], event; } avail;
    struct {
        __le16 flags, index;
        struct { __le32 id, len; } entries[DEPTH];
        __le16 event;
    } used __aligned(4);
    struct {
        __le32 queue, image;
        u8 data[ONPU_MAX_QUEUE + ONPU_MAX_IMAGE];
    } request __aligned(64);
    union {
        struct { __le64 cycles; __le32 error, length; u8 data[ONPU_MAX_IMAGE]; } result;
        struct { struct onpu_identity names; __le32 gb, pci; } info;
    } response __aligned(64);
};
static DEFINE_IDA(indices);
struct onpu {
    struct kref refs;
    struct pci_dev *pci;
    struct mutex lock;
    struct miscdevice misc;
    char name[32];
    int index;
    void __iomem *common, *notify, *signature;
    u32 multiplier, notify_size, doorbell;
    struct memory *mem;
    dma_addr_t dma;
    u16 next;
    struct onpu_stats stats;
    bool failed;
};

// The transport is little endian. Access each common configuration field
// at its declared width. Keep descriptor memory coherent across the doorbell.
static u32 get(struct onpu *dev, unsigned int offset, unsigned int width)
{
    u32 value;
    if (width==1) value=__raw_readb(dev->common+offset);
    else if (width==2) value=le16_to_cpu(__raw_readw(dev->common+offset));
    else value=le32_to_cpu(__raw_readl(dev->common+offset));
    rmb();
    return value;
}
static void put(struct onpu *dev,unsigned int offset,unsigned int width,u32 value)
{
    wmb();
    if (width==1) __raw_writeb(value,dev->common+offset);
    else if (width==2) __raw_writew(cpu_to_le16(value),dev->common+offset);
    else __raw_writel(cpu_to_le32(value),dev->common+offset);
}
static int map_caps(struct onpu *dev)
{
    struct pci_dev *p=dev->pci;
    int pos=pci_find_capability(p,PCI_CAP_ID_VNDR);
    int ttl=48;
    while (pos && --ttl) {
        u8 type,bar;
        u32 offset,len;
        void __iomem **target=NULL;
        if (pci_read_config_byte(p,pos+3,&type) || pci_read_config_byte(p,pos+4,&bar) ||
            pci_read_config_dword(p,pos+8,&offset) || pci_read_config_dword(p,pos+12,&len))
            return -EIO;
        if (type==VIRTIO_PCI_CAP_COMMON_CFG && len>=56) target=&dev->common;
        if (type==VIRTIO_PCI_CAP_DEVICE_CFG && len>=8) target=&dev->signature;
        if (type==VIRTIO_PCI_CAP_NOTIFY_CFG && len>=2 && !dev->notify) {
            target=&dev->notify;
            dev->notify_size=len;
            if (pci_read_config_dword(p,pos+16,&dev->multiplier)) return -EIO;
        }
        if (target && !*target) {
            if (bar>=6 || !(pci_resource_flags(p,bar)&IORESOURCE_MEM) ||
                (u64)offset+len>pci_resource_len(p,bar)) return -ENODEV;
            *target=pci_iomap_range(p,bar,offset,len);
            if (!*target) return -ENOMEM;
        }
        while (pos && --ttl) {
            u8 next,id;
            if (pci_read_config_byte(p,pos+PCI_CAP_LIST_NEXT,&next)) return -EIO;
            pos=next&~3;
            if (!pos) break;
            if (pos<64 || pci_read_config_byte(p,pos,&id)) return -EINVAL;
            if (id==PCI_CAP_ID_VNDR) break;
        }
        if (ttl<=1) return -EINVAL;
    }
    return dev->common && dev->notify && dev->signature ? 0 : -ENODEV;
}
static void ring_address(struct onpu *dev,u32 offset,dma_addr_t addr)
{
    put(dev,offset,4,lower_32_bits(addr));
    put(dev,offset+4,4,upper_32_bits(addr));
}
static int initialize(struct onpu *dev)
{
    __le32 signature[2];
    u64 notify;
    int i,err=map_caps(dev);
    if (err) return err;
    memcpy_fromio(signature,dev->signature,sizeof(signature));
    if (le32_to_cpu(signature[0])!=ONPU_ID || le32_to_cpu(signature[1])!=ONPU_ABI)
        return -ENODEV;
    if (dma_set_mask_and_coherent(&dev->pci->dev,DMA_BIT_MASK(64))) return -EIO;
    dev->mem=dma_alloc_coherent(&dev->pci->dev,sizeof(*dev->mem),&dev->dma,GFP_KERNEL);
    if (!dev->mem) return -ENOMEM;
    put(dev,20,1,0);
    for (i=0;i<100 && get(dev,20,1);++i) msleep(1);
    if (i==100) return -ETIMEDOUT;
    pci_set_master(dev->pci);
    put(dev,20,1,1);
    put(dev,20,1,3);
    put(dev,0,4,1);
    if (!(get(dev,4,4)&1)) return -ENODEV;
    put(dev,8,4,0); put(dev,12,4,0);
    put(dev,8,4,1); put(dev,12,4,1); // VIRTIO_F_VERSION_1
    put(dev,20,1,11);
    if (!(get(dev,20,1)&8)) return -EIO;
    put(dev,22,2,0);
    if (get(dev,24,2)<DEPTH) return -EIO;
    put(dev,24,2,DEPTH);
    notify=(u64)get(dev,30,2)*dev->multiplier;
    if (notify+2>dev->notify_size) return -EIO;
    dev->doorbell=notify;
    ring_address(dev,32,dev->dma+offsetof(struct memory,desc));
    ring_address(dev,40,dev->dma+offsetof(struct memory,avail));
    ring_address(dev,48,dev->dma+offsetof(struct memory,used));
    dev->mem->avail.flags=cpu_to_le16(1); // synchronous polling
    put(dev,28,2,1);
    if (get(dev,28,2)!=1 || get(dev,24,2)!=DEPTH) return -EIO;
    put(dev,20,1,15);
    return get(dev,20,1)==15 ? 0 : -EIO;
}
static void release_transport(struct onpu *dev)
{
    struct pci_dev *p=dev->pci;
    if (dev->mem) {
        int i;
        put(dev,20,1,0);
        for (i=0;i<100 && get(dev,20,1);++i) msleep(1);
        pci_clear_master(p);
        dma_free_coherent(&p->dev,sizeof(*dev->mem),dev->mem,dev->dma);
    }
    if (dev->common) pci_iounmap(p,dev->common);
    if (dev->notify) pci_iounmap(p,dev->notify);
    if (dev->signature) pci_iounmap(p,dev->signature);
    pci_release_regions(p);
    pci_disable_device(p);
}
static int submit(struct onpu *dev,u32 q,u32 bytes,u32 reply)
{
    struct memory *m=dev->mem;
    u16 slot=dev->next%DEPTH;
    unsigned long deadline=jiffies+90*HZ;
    m->request.queue=cpu_to_le32(q);
    m->request.image=cpu_to_le32(bytes);
    m->desc[0]=(struct descriptor){cpu_to_le64(dev->dma+offsetof(struct memory,request)),
                                   cpu_to_le32(8+q+bytes),cpu_to_le16(1),cpu_to_le16(1)};
    m->desc[1]=(struct descriptor){cpu_to_le64(dev->dma+offsetof(struct memory,response)),
                                   cpu_to_le32(reply),cpu_to_le16(2),0};
    m->avail.entries[slot]=0;
    dma_wmb();
    ++dev->next;
    WRITE_ONCE(m->avail.index,cpu_to_le16(dev->next));
    wmb();
    __raw_writew(0,dev->notify+dev->doorbell);
    while (le16_to_cpu(READ_ONCE(m->used.index))!=dev->next) {
        if (time_after(jiffies,deadline)) {dev->failed=true;return -ETIMEDOUT;}
        usleep_range(50,150);
    }
    dma_rmb();
    if (m->used.entries[slot].id || le32_to_cpu(m->used.entries[slot].len)!=reply)
        return -EIO;
    return 0;
}
static long control(struct file *file,unsigned cmd,unsigned long arg)
{
    struct onpu *dev=file->private_data;
    struct memory *m;
    struct onpu_job j;
    void __user *ptr=(void __user *)arg;
    int err=-ENODEV;
    if (mutex_lock_interruptible(&dev->lock)) return -ERESTARTSYS;
    if (!dev->pci) goto out;
    if (cmd==ONPU_STATS) {
        err=copy_to_user(ptr,&dev->stats,sizeof(dev->stats)) ? -EFAULT : 0;
        goto out;
    }
    if (dev->failed) goto out;
    m=dev->mem;
    if (cmd==ONPU_IDENTIFY || cmd==ONPU_HBM) {
        err=submit(dev,0,0,sizeof(m->response.info));
        if (err) goto out;
        if (le32_to_cpu(m->response.info.pci)!=dev->pci->device) { err=-EPROTO; goto out; }
        if (cmd==ONPU_HBM) {
            u32 gb=le32_to_cpu(m->response.info.gb);
            err=copy_to_user(ptr,&gb,sizeof(gb)) ? -EFAULT : 0;
        } else {
            struct onpu_identity *id=&m->response.info.names;
            id->model[31]=id->product[31]=0;
            err=copy_to_user(ptr,id,sizeof(*id)) ? -EFAULT : 0;
        }
        goto out;
    }
    err=-ENOTTY;
    if (cmd!=ONPU_SUBMIT) goto out;
    err=-EFAULT;
    if (copy_from_user(&j,ptr,sizeof(j))) goto out;
    err=-EINVAL;
    if (!j.queue_bytes || j.queue_bytes>ONPU_MAX_QUEUE || j.queue_bytes%32 ||
        !j.image_bytes || j.image_bytes>ONPU_MAX_IMAGE) goto out;
    err=-EFAULT;
    if (copy_from_user(m->request.data,u64_to_user_ptr(j.queue),j.queue_bytes) ||
        copy_from_user(m->request.data+j.queue_bytes,u64_to_user_ptr(j.image),j.image_bytes)) goto out;
    err=submit(dev,j.queue_bytes,j.image_bytes,16+j.image_bytes);
    if (err || m->response.result.error || le32_to_cpu(m->response.result.length)!=j.image_bytes) {
        dev->stats.failed++;
        if (!err) err=-EIO;
        goto out;
    }
    j.cycles=le64_to_cpu(m->response.result.cycles);
    dev->stats.completed++;
    dev->stats.cycles+=j.cycles;
    dev->stats.image_bytes+=j.image_bytes;
    err=copy_to_user(u64_to_user_ptr(j.image),m->response.result.data,j.image_bytes) ||
        copy_to_user(ptr,&j,sizeof(j)) ? -EFAULT : 0;
out:
    mutex_unlock(&dev->lock);
    return err;
}
static void free_chip(struct kref *refs)
{
    kfree(container_of(refs, struct onpu, refs));
}
static int chip_open(struct inode *inode, struct file *file)
{
    struct onpu *dev = container_of(file->private_data, struct onpu, misc);
    kref_get(&dev->refs);
    file->private_data = dev;
    return 0;
}
static int chip_close(struct inode *inode, struct file *file)
{
    struct onpu *dev = file->private_data;
    kref_put(&dev->refs, free_chip);
    return 0;
}
static const struct file_operations ops = {
    .owner = THIS_MODULE, .open = chip_open, .release = chip_close, .unlocked_ioctl = control
};
static int probe(struct pci_dev *pci, const struct pci_device_id *match)
{
    struct onpu *dev;
    int err;
    if (pci->vendor!=ONPU_VENDOR || pci->class>>8!=0x1200) return -ENODEV;
    dev = kzalloc(sizeof(*dev), GFP_KERNEL);
    if (!dev) return -ENOMEM;
    kref_init(&dev->refs);
    mutex_init(&dev->lock);
    dev->pci = pci;
    err=pci_enable_device_mem(pci);
    if (err) goto fail;
    err=pci_request_regions(pci,"opennpu");
    if (err) { pci_disable_device(pci); goto fail; }
    err=initialize(dev);
    if (err) goto release;
    err = ida_alloc(&indices, GFP_KERNEL);
    if (err < 0) goto release;
    dev->index = err;
    snprintf(dev->name, sizeof(dev->name), "opennpu%d", dev->index);
    dev->misc = (struct miscdevice) {
        .minor = MISC_DYNAMIC_MINOR, .name = dev->name, .mode = 0600,
        .parent = &pci->dev, .fops = &ops
    };
    pci_set_drvdata(pci, dev);
    err = misc_register(&dev->misc);
    if (!err) return 0;
    ida_free(&indices, dev->index);
release:
    release_transport(dev);
fail:
    kref_put(&dev->refs, free_chip);
    return err;
}
static void detach(struct pci_dev *pci)
{
    struct onpu *dev = pci_get_drvdata(pci);
    misc_deregister(&dev->misc);
    mutex_lock(&dev->lock);
    release_transport(dev);
    dev->pci = NULL;
    mutex_unlock(&dev->lock);
    ida_free(&indices, dev->index);
    kref_put(&dev->refs, free_chip);
}
// Match only the experimental PCI device IDs. The signature and ABI check
// in initialize() precedes DMA and rejects other lab hardware.
#define ONPU_MATCH(id) { PCI_DEVICE(ONPU_VENDOR,id), .class=0x120000, .class_mask=0xffff00 }
static const struct pci_device_id ids[] = {
    ONPU_MATCH(0x10f0), ONPU_MATCH(0x10f1), ONPU_MATCH(0x10f2), ONPU_MATCH(0x10f3),
    ONPU_MATCH(0x10f4), ONPU_MATCH(0x10f5), ONPU_MATCH(0x10f6), ONPU_MATCH(0x10f7),
    ONPU_MATCH(0x10f8), ONPU_MATCH(0x10f9), ONPU_MATCH(0x10fa), ONPU_MATCH(0x10fb),
    ONPU_MATCH(0x10fc), ONPU_MATCH(0x10fd), ONPU_MATCH(0x10fe), ONPU_MATCH(0x10ff), {}
};
MODULE_DEVICE_TABLE(pci, ids);
static struct pci_driver onpu_driver = {
    .name="opennpu", .id_table=ids, .probe=probe, .remove=detach
};
module_pci_driver(onpu_driver);
MODULE_LICENSE("Proprietary");
MODULE_DESCRIPTION("OpenNPU PCI queue ABI 1");
