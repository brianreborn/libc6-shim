#include <assert.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <termios.h>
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

/*
 * Linux ioctl encoding (asm-generic):
 *   dir:  bits 30..31 (NONE=0, WRITE/IN=1, READ/OUT=2, R/W=3)
 *   size: bits 16..29 (14 bits)
 * FreeBSD ioctl encoding (ioccom.h):
 *   dir:  IOC_VOID=bit29, IOC_OUT=bit30, IOC_IN=bit31
 *   size: bits 16..28 (13 bits)
 * Linux IN/OUT are swapped vs FreeBSD bit sense; sizes >= 8192 set bit29 and
 * cannot be expressed. Match nvidia linux_ioctl_nvidia(): remap dir, reject
 * oversized commands.
 */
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
  /* Same gate as nvidia linux_ioctl_nvidia(): FreeBSD size field is 13 bits. */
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

static int shim_ioctl_impl(int fd, unsigned long request, va_list args) {

  int command = request & 0xffff;
  if ((command >= 0x4600 && command <= 0x46ff) || /* nvidia */
       command == 0x6d00                       || /* nvidia-modeset */
      (command >= 0x4d00 && command <= 0x510e) || /* SOUND_MIXER_WRITE_VOLUME to SNDCTL_SYNTH_MEMAVL */
      (command >= 0x6400 && command <= 0x64ff))   /* DRM */
  {
    unsigned long native;
    if (linux_to_native_req(request, &native) != 0) {
      return -1;
    }
    return ioctl(fd, native, va_arg(args, void*));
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

  /* isatty() probes; ENOTTY is the expected Linux result on non-ttys. */
  if (request == LINUX_TCGETS) {
    return ioctl(fd, TIOCGETA, va_arg(args, void*));
  }

  if (request == LINUX_TIOCGPGRP) {
    return ioctl(fd, TIOCGPGRP, va_arg(args, void*));
  }

  if (request == LINUX_TIOCSPGRP) {
    return ioctl(fd, TIOCSPGRP, va_arg(args, void*));
  }

  // steamclient.so wants this, but it already calls getifaddrs,
  // which presumably returns the same information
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
