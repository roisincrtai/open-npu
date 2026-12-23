#ifndef OPENNPU_ABI_H
#define OPENNPU_ABI_H
#include <linux/ioctl.h>
#include <linux/types.h>

#define ONPU_VENDOR 0xf1ed
#define ONPU_DEVICE 0x4e50
#define ONPU_ID 0x55504e4f
#define ONPU_ABI 1
#define ONPU_CAP_ID 4
#define ONPU_CAP_INDEX 8
#define ONPU_CAP_DATA 12
#define ONPU_CAP_SIZE 16
#define ONPU_MAX_QUEUE 8192
#define ONPU_MAX_IMAGE 131072
#define ONPU_BAR_BYTES 0x40000
#define ONPU_REG_ID 0
#define ONPU_REG_ABI 4
#define ONPU_REG_STATUS 8
#define ONPU_REG_QUEUE_SIZE 12
#define ONPU_REG_IMAGE_SIZE 16
#define ONPU_REG_CYCLES_LO 20
#define ONPU_REG_CYCLES_HI 24
#define ONPU_QUEUE 0x1000
#define ONPU_IMAGE 0x10000

#define ONPU_REG_PRODUCT 32
#define ONPU_REG_MODEL 64
struct onpu_identity { char product[32], model[32]; };
#define ONPU_IDENTIFY _IOR(0xb7, 0x02, struct onpu_identity)

enum onpu_status { ONPU_IDLE, ONPU_START, ONPU_DONE, ONPU_ERROR };
struct onpu_job {
    __aligned_u64 queue;
    __aligned_u64 image;
    __u32 queue_bytes;
    __u32 image_bytes;
    __aligned_u64 cycles;
};
#define ONPU_SUBMIT _IOWR(0xb7, 0x01, struct onpu_job)
#endif
