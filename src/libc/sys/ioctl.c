#include <assert.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/ttycom.h>
#include "../../shim.h"

#define NV_UVM_INITIALIZE   0x30000001
#define NV_UVM_DEINITIALIZE 0x30000002

#define NV_ERR_NOT_SUPPORTED 0x56

struct NvUvmInitParams
{
  uint64_t flags __attribute__((aligned(8)));
  uint32_t status;
};

#define LINUX_TIOCGWINSZ     0x5413
#define LINUX_TIOCGPGRP      0x540f
#define LINUX_TIOCSPGRP      0x5410
#define LINUX_TCGETS         0x5401
#define LINUX_FIONREAD       0x541b
#define LINUX_FIONBIO        0x5421
#define LINUX_SIOCGIFCONF    0x8912
#define LINUX_SNDCTL_SYSINFO 0x84f85801

#define LINUX_IOC_DIR(x) (((x) >> 30) & 0x0003)
#define LINUX_IOC_LEN(x) (((x) >> 16) & 0x3fff)
#define LINUX_IOC_GRP(x) (((x) >>  8) & 0x00ff)
#define LINUX_IOC_CMD(x) ( (x)        & 0x00ff)

static unsigned long linux_to_native_dir(int linux_dir) {
  switch (linux_dir) {
    case 0: return IOC_VOID;
    case 1: return IOC_IN;
    case 2: return IOC_OUT;
    case 3: return IOC_IN | IOC_OUT;
    default:
      assert(0);
      return IOC_VOID;
  }
}

static int linux_to_native_req(unsigned long request, unsigned long *out) {
  if ((request & (1UL << 29)) != 0) {
    errno = EINVAL;
    return -1;
  }
  *out = _IOC(linux_to_native_dir(LINUX_IOC_DIR(request)),
              LINUX_IOC_GRP(request),
              LINUX_IOC_CMD(request),
              LINUX_IOC_LEN(request));
  return 0;
}

static int shim_nvidia_ioctl_debug(void)
{
  const char *e = getenv("SHIM_NVIDIA_IOCTL_DEBUG");
  return e && e[0] && e[0] != '0';
}

static void shim_dump_ioctl_buf(const char *tag, unsigned long request, void *ptr)
{
  size_t dump_len = LINUX_IOC_LEN(request);
  unsigned int i;
  unsigned int *u;
  if (!ptr)
    return;
  if (dump_len == 0)
    dump_len = 16;
  if (dump_len > 256)
    dump_len = 256;
  fprintf(stderr,
          "shim_ioctl %s req=0x%lx dir=%lu len=%lu grp=0x%02lx nr=0x%02lx/%u buf=%p\n",
          tag, request,
          (unsigned long)LINUX_IOC_DIR(request),
          (unsigned long)LINUX_IOC_LEN(request),
          (unsigned long)LINUX_IOC_GRP(request),
          (unsigned long)LINUX_IOC_CMD(request),
          (unsigned)LINUX_IOC_CMD(request),
          ptr);
  u = (unsigned int *)ptr;
  for (i = 0; i < dump_len / 4; i++) {
    if ((i % 8) == 0)
      fprintf(stderr, "  %04x:", i * 4);
    fprintf(stderr, " %08x", u[i]);
    if ((i % 8) == 7)
      fprintf(stderr, "\n");
  }
  if ((dump_len / 4) % 8)
    fprintf(stderr, "\n");
  fflush(stderr);
}

static int shim_ioctl_impl(int fd, unsigned long request, va_list args) {

  int command = request & 0xffff;
  if ((command >= 0x4600 && command <= 0x46ff) || /* nvidia */
       command == 0x6d00                       || /* nvidia-modeset */
      (command >= 0x4d00 && command <= 0x510e) ||
      (command >= 0x6400 && command <= 0x64ff))
  {
    unsigned long native;
    void *ptr;
    int ret;
    if (linux_to_native_req(request, &native) != 0) {
      return -1;
    }
    ptr = va_arg(args, void*);
    if (shim_nvidia_ioctl_debug() && LINUX_IOC_GRP(request) == 0x46) {
      shim_dump_ioctl_buf("PRE", request, ptr);
    }
    ret = ioctl(fd, native, ptr);
    if (shim_nvidia_ioctl_debug() && LINUX_IOC_GRP(request) == 0x46) {
      fprintf(stderr, "shim_ioctl POST fd=%d ret=%d errno=%d\n", fd, ret, ret < 0 ? errno : 0);
      shim_dump_ioctl_buf("POST", request, ptr);
    }
    return ret;
  }

  if (request == LINUX_TIOCGWINSZ) {
    return ioctl(fd, TIOCGWINSZ, va_arg(args, void*));
  }

  if (request == LINUX_FIONREAD) {
    return ioctl(fd, FIONREAD, va_arg(args, int*));
  }

  if (request == LINUX_FIONBIO) {
    return ioctl(fd, FIONBIO, va_arg(args, int*));
  }

  if (request == LINUX_TCGETS) {
    return ioctl(fd, TIOCGETA, va_arg(args, void*));
  }

  if (request == LINUX_TIOCGPGRP) {
    return ioctl(fd, TIOCGPGRP, va_arg(args, void*));
  }

  if (request == LINUX_TIOCSPGRP) {
    return ioctl(fd, TIOCSPGRP, va_arg(args, void*));
  }

  if (request == LINUX_SIOCGIFCONF) {
    errno = EINVAL;
    return -1;
  }

  if (request == LINUX_SNDCTL_SYSINFO) {
    errno = EINVAL;
    return -1;
  }

  if (request == NV_UVM_INITIALIZE) {
    struct NvUvmInitParams* params = (struct NvUvmInitParams*)va_arg(args, void*);
    params->status = NV_ERR_NOT_SUPPORTED;
    return 0;
  }

  if (request == NV_UVM_DEINITIALIZE) {
    return 0;
  }

  UNIMPLEMENTED_ARGS("%d, 0x%lx, _", fd, request);
}

SHIM_WRAP(ioctl);
