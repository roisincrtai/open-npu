// One synchronous PIO queue. No host addresses are submitted to a device.
#include <linux/module.h>
#include <linux/pci.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/delay.h>
#include <linux/vmalloc.h>
#include "opennpu.h"

#include <linux/idr.h>
#include <linux/kref.h>
static DEFINE_IDA(indices);
struct onpu {
    struct kref refs;
    struct pci_dev *pci;
    struct mutex lock;
    struct miscdevice misc;
    char name[32];
    int index, cap;
    bool failed;
};

// The indexed PIO window is the mandatory baseline for all ABI 1 devices.
// Each access sets the byte offset explicitly. Reads have no side effects.
static u32 reg_get(struct onpu *dev, unsigned offset)
{
    u32 value;
    if (dev->failed ||
        pci_write_config_dword(dev->pci, dev->cap + ONPU_CAP_INDEX, offset) ||
        pci_read_config_dword(dev->pci, dev->cap + ONPU_CAP_DATA, &value)) {
        dev->failed = true;
        return ~0U;
    }
    return value;
}
static void reg_set(struct onpu *dev, unsigned offset, u32 value)
{
    if (dev->failed ||
        pci_write_config_dword(dev->pci, dev->cap + ONPU_CAP_INDEX, offset) ||
        pci_write_config_dword(dev->pci, dev->cap + ONPU_CAP_DATA, value))
        dev->failed = true;
}
static void transfer(struct onpu *dev, void *buf, unsigned offset, size_t count, bool write)
{
    size_t i;
    for (i = 0; i < count && !dev->failed; i += 4) {
        size_t bytes = min_t(size_t, 4, count - i);
        __le32 word = 0;
        if (write) {
            memcpy(&word, buf + i, bytes);
            reg_set(dev, offset + i, le32_to_cpu(word));
        } else {
            word = cpu_to_le32(reg_get(dev, offset + i));
            memcpy(buf + i, &word, bytes);
        }
    }
}
static long control(struct file *f, unsigned cmd, unsigned long arg)
{
    struct onpu *dev = f->private_data;
    struct onpu_job j;
    struct onpu_identity id;
    void __user *ptr = (void __user *)arg;
    unsigned long deadline;
    void *buf = NULL;
    int err = -ENODEV;

    if (mutex_lock_interruptible(&dev->lock)) return -ERESTARTSYS;
    if (!dev->pci || dev->failed || reg_get(dev, ONPU_REG_ID) != ONPU_ID ||
        reg_get(dev, ONPU_REG_ABI) != ONPU_ABI) goto out;
    if (cmd == ONPU_IDENTIFY) {
        transfer(dev, &id, ONPU_REG_PRODUCT, sizeof(id), false);
        id.product[31] = id.model[31] = 0;
        err = copy_to_user(ptr, &id, sizeof(id)) ? -EFAULT : 0;
        goto out;
    }
    err = -ENOTTY;
    if (cmd != ONPU_SUBMIT) goto out;
    err = -EFAULT;
    if (copy_from_user(&j, ptr, sizeof(j))) goto out;
    err = -EINVAL;
    if (!j.queue_bytes || j.queue_bytes > ONPU_MAX_QUEUE || j.queue_bytes%32 ||
        !j.image_bytes || j.image_bytes > ONPU_MAX_IMAGE) goto out;
    err = -EBUSY;
    if (reg_get(dev, ONPU_REG_STATUS) != ONPU_IDLE) goto out;
    buf = vmalloc(max(j.queue_bytes,j.image_bytes));
    err = -ENOMEM;
    if (!buf) goto out;
    err = -EFAULT;
    if (copy_from_user(buf, u64_to_user_ptr(j.queue), j.queue_bytes)) goto out;
    transfer(dev, buf, ONPU_QUEUE, j.queue_bytes, true);
    if (copy_from_user(buf, u64_to_user_ptr(j.image), j.image_bytes)) goto out;
    transfer(dev, buf, ONPU_IMAGE, j.image_bytes, true);
    reg_set(dev, ONPU_REG_QUEUE_SIZE, j.queue_bytes);
    reg_set(dev, ONPU_REG_IMAGE_SIZE, j.image_bytes);
    if (dev->failed) { err = -EIO; goto out; }
    reg_set(dev, ONPU_REG_STATUS, ONPU_START);
    deadline = jiffies + 90*HZ;
    while (reg_get(dev, ONPU_REG_STATUS) == ONPU_START) {
        if (time_after(jiffies, deadline)) {
            dev->failed = true;
            err = -ETIMEDOUT;
            goto out;
        }
        usleep_range(50,150);
    }
    err = -EIO;
    if (reg_get(dev, ONPU_REG_STATUS) == ONPU_DONE) {
        transfer(dev, buf, ONPU_IMAGE, j.image_bytes, false);
        if (dev->failed) goto out;
        j.cycles = ((u64)reg_get(dev, ONPU_REG_CYCLES_HI)<<32) | reg_get(dev, ONPU_REG_CYCLES_LO);
        err = copy_to_user(u64_to_user_ptr(j.image), buf, j.image_bytes) ||
              copy_to_user(ptr, &j, sizeof(j)) ? -EFAULT : 0;
    }
    reg_set(dev, ONPU_REG_STATUS, ONPU_IDLE);
out:
    vfree(buf);
    if (dev->failed && !err) err = -EIO;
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
    int err, cap = pci_find_capability(pci, PCI_CAP_ID_VNDR);
    u32 id;
    u8 size;
    if (!cap || pci_read_config_byte(pci,cap+2,&size) || size < ONPU_CAP_SIZE ||
        pci_read_config_dword(pci,cap+ONPU_CAP_ID,&id) || id != ONPU_ID)
        return -ENODEV;
    dev = kzalloc(sizeof(*dev), GFP_KERNEL);
    if (!dev) return -ENOMEM;
    kref_init(&dev->refs);
    mutex_init(&dev->lock);
    dev->pci = pci;
    dev->cap = cap;
    err = ida_alloc(&indices, GFP_KERNEL);
    if (err < 0) goto fail;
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
fail:
    kref_put(&dev->refs, free_chip);
    return err;
}
static void detach(struct pci_dev *pci)
{
    struct onpu *dev = pci_get_drvdata(pci);
    misc_deregister(&dev->misc);
    mutex_lock(&dev->lock);
    dev->pci = NULL;
    mutex_unlock(&dev->lock);
    ida_free(&indices, dev->index);
    kref_put(&dev->refs, free_chip);
}
static const struct pci_device_id ids[] = { { PCI_DEVICE(ONPU_VENDOR,ONPU_DEVICE) }, {} };
MODULE_DEVICE_TABLE(pci, ids);
static struct pci_driver onpu_driver = {
    .name="opennpu", .id_table=ids, .probe=probe, .remove=detach
};
module_pci_driver(onpu_driver);
MODULE_LICENSE("Proprietary");
MODULE_DESCRIPTION("OpenNPU PCI queue ABI 1");
