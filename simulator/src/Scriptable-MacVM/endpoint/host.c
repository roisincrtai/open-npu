// Guest-only ARM64 Linux software PCI host. This bridge lives until guest shutdown.
#include <linux/module.h>
#include <linux/pci.h>
#include <linux/pci-ecam.h>
#include <linux/miscdevice.h>
#include <linux/vmalloc.h>
#include <linux/mm.h>
#include "opennpu.h"

static struct pci_config_window window;
static u32 config[64];
static void *bar;
#define PORT 0x80
static u32 cursor;
static int cfg_read(struct pci_bus *bus, unsigned int fn, int off, int size, u32 *out)
{
    *out = ~0U;
    if (fn || off < 0 || off >= sizeof(config))
        return PCIBIOS_DEVICE_NOT_FOUND;
    if (off == PORT + ONPU_CAP_DATA && size == 4) {
        *out = smp_load_acquire((u32 *)(bar + cursor));
        return PCIBIOS_SUCCESSFUL;
    }
    *out = (config[off/4] >> ((off%4)*8)) & (~0U >> ((4-size)*8));
    return PCIBIOS_SUCCESSFUL;
}

static int cfg_write(struct pci_bus *bus, unsigned int fn, int off, int size, u32 val)
{
    if (fn || off < 0 || off >= sizeof(config))
        return PCIBIOS_DEVICE_NOT_FOUND;
    if (off == PORT + ONPU_CAP_INDEX && size == 4) {
        if (val >= ONPU_BAR_BYTES || val%4) return PCIBIOS_BAD_REGISTER_NUMBER;
        cursor = val;
    }
    if (off == PORT + ONPU_CAP_DATA && size == 4)
        smp_store_release((u32 *)(bar + cursor), val);
    // Unassigned BAR. Never advertise guest physical RAM to PCI users.
    if (off == PCI_BASE_ADDRESS_0 && size == 4)
        config[off/4] = val == ~0U ? ~(ONPU_BAR_BYTES - 1U) : 0;
    if (off == PCI_COMMAND)
        config[1] = (PCI_STATUS_CAP_LIST << 16) | (val & PCI_COMMAND_MEMORY);
    return PCIBIOS_SUCCESSFUL;
}

static struct pci_ops ops = { .read = cfg_read, .write = cfg_write };
static int map_bar(struct file *file, struct vm_area_struct *vma)
{
    if (vma->vm_pgoff || vma->vm_end - vma->vm_start != ONPU_BAR_BYTES ||
        !(vma->vm_flags & VM_SHARED) || (vma->vm_flags & VM_EXEC))
        return -EINVAL;
    return remap_vmalloc_range(vma, bar, 0);
}
static const struct file_operations bar_ops = { .owner = THIS_MODULE, .mmap = map_bar };
static struct miscdevice endpoint = {
    .minor = MISC_DYNAMIC_MINOR, .name = "opennpu-endpoint", .mode = 0600, .fops = &bar_ops
};

static int __init onpu_guest_init(void)
{
    struct pci_host_bridge *host = pci_alloc_host_bridge(0);
    int err;
    if (!host) return -ENOMEM;
    bar = vmalloc_user(ONPU_BAR_BYTES);
    if (!bar) { pci_free_host_bridge(host); return -ENOMEM; }
    config[0] = ONPU_VENDOR | ((u32)ONPU_DEVICE << 16);
    config[1] = PCI_STATUS_CAP_LIST << 16;
    config[2] = 0x12000001;
    config[PCI_CAPABILITY_LIST/4] = 0x40;
    config[0x40/4] = PCI_CAP_ID_EXP | (PORT << 8) | (2 << 16);
    config[PORT/4] = PCI_CAP_ID_VNDR | (ONPU_CAP_SIZE << 16);
    config[(PORT + ONPU_CAP_ID)/4] = ONPU_ID;
    host->domain_nr = 0x4e50;
    host->sysdata = &window;
    host->ops = &ops;
    err = misc_register(&endpoint);
    if (!err) {
        err = pci_scan_root_bus_bridge(host);
        if (!err) {
            pci_bus_add_devices(host->bus);
            return 0;
        }
        misc_deregister(&endpoint);
    }
    pci_free_host_bridge(host);
    vfree(bar);
    return err;
}
module_init(onpu_guest_init);
MODULE_LICENSE("Proprietary");
MODULE_DESCRIPTION("OpenNPU guest PCI host bridge");
