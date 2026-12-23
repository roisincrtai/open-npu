#ifndef OPENNPU_ABI_H
#define OPENNPU_ABI_H
#include <linux/ioctl.h>
#include <linux/types.h>

#define ONPU_VENDOR 0x1af4
#define ONPU_DEVICE 0x10f0
#define ONPU_ID 0x55504e4f
#define ONPU_ABI 1
#define ONPU_MAX_QUEUE 8192
#define ONPU_MAX_IMAGE 131072
#define ONPU_HBM _IOR(0xb7, 0x03, __u32)
struct onpu_identity { char product[32], model[32]; };
#define ONPU_IDENTIFY _IOR(0xb7, 0x02, struct onpu_identity)

struct onpu_stats {
    __aligned_u64 completed, failed, cycles, image_bytes;
};
#define ONPU_STATS _IOR(0xb7, 0x04, struct onpu_stats)

struct onpu_job {
    __aligned_u64 queue;
    __aligned_u64 image;
    __u32 queue_bytes;
    __u32 image_bytes;
    __aligned_u64 cycles;
};
#define ONPU_SUBMIT _IOWR(0xb7, 0x01, struct onpu_job)
#endif
