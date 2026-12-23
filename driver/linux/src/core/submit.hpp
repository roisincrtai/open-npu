#pragma once
#include "system.hpp"
#include <cerrno>
#ifdef __linux__
#include "opennpu.h"
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace npu {
inline int submit_chip(const Queue& q, Image& image, uint64_t& cycles) {
#ifdef __linux__
    static_assert(sizeof(Descriptor)==32 && sizeof(onpu_job)==32);
    if (q.size()>ONPU_MAX_QUEUE/32 || image.size()>ONPU_MAX_IMAGE) return E2BIG;
    int fd=open("/dev/opennpu0",O_RDWR|O_CLOEXEC);
    if (fd<0) return errno;
    onpu_job job{reinterpret_cast<uintptr_t>(q.data()),reinterpret_cast<uintptr_t>(image.data()),
                 uint32_t(q.size()*32),uint32_t(image.size()),0};
    int error=ioctl(fd,ONPU_SUBMIT,&job)<0 ? errno : 0;
    close(fd);
    cycles=job.cycles;
    return error;
#else
    (void)q; (void)image; (void)cycles;
    return ENODEV;
#endif
}
}
