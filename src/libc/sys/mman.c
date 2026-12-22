#include <assert.h>
#include <unistd.h>
#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include "../../shim.h"

#define LINUX_MAP_SHARED     0x0001
#define LINUX_MAP_PRIVATE    0x0002
#define LINUX_MAP_FIXED      0x0010
#define LINUX_MAP_ANON       0x0020
#define LINUX_MAP_32BIT      0x0040
#define LINUX_MAP_GROWSDOWN  0x0100
#define LINUX_MAP_DENYWRITE  0x0800
#define LINUX_MAP_EXECUTABLE 0x1000
#define LINUX_MAP_LOCKED     0x2000
#define LINUX_MAP_NORESERVE  0x4000
#define LINUX_MAP_POPULATE   0x8000
#define LINUX_MAP_NONBLOCK   0x10000
#define LINUX_MAP_STACK      0x20000
#define LINUX_MAP_HUGETLB    0x40000
#define LINUX_MAP_SYNC       0x80000
#define LINUX_MAP_FIXED_NOREPLACE 0x100000

#define KNOWN_LINUX_MMAP_FLAGS ( \
 LINUX_MAP_SHARED     |          \
 LINUX_MAP_PRIVATE    |          \
 LINUX_MAP_FIXED      |          \
 LINUX_MAP_ANON       |          \
 LINUX_MAP_32BIT      |          \
 LINUX_MAP_GROWSDOWN  |          \
 LINUX_MAP_DENYWRITE  |          \
 LINUX_MAP_EXECUTABLE |          \
 LINUX_MAP_LOCKED     |          \
 LINUX_MAP_NORESERVE  |          \
 LINUX_MAP_POPULATE   |          \
 LINUX_MAP_NONBLOCK   |          \
 LINUX_MAP_STACK      |          \
 LINUX_MAP_HUGETLB    |          \
 LINUX_MAP_SYNC       |          \
 LINUX_MAP_FIXED_NOREPLACE       \
)

static void* shim_mmap64_impl(void *addr, size_t len, int prot, int linux_flags, int fd, linux_off64_t offset) {

  int unknown = linux_flags & ~KNOWN_LINUX_MMAP_FLAGS;
  if (unknown) {
    LOG("%s: dropping unknown Linux mmap flags 0x%x", __func__, unknown);
    linux_flags &= KNOWN_LINUX_MMAP_FLAGS;
  }

  /* Linux requires exactly one of SHARED/PRIVATE. */
  if (!((linux_flags & LINUX_MAP_SHARED) ^ (linux_flags & LINUX_MAP_PRIVATE))) {
    errno = EINVAL;
    return MAP_FAILED;
  }

  int flags = 0;

  if (linux_flags & LINUX_MAP_SHARED) {
    flags |= MAP_SHARED;
  }

  if (linux_flags & LINUX_MAP_PRIVATE) {
    flags |= MAP_PRIVATE;
  }

  if (linux_flags & LINUX_MAP_FIXED) {
    flags |= MAP_FIXED;
  }

  if (linux_flags & LINUX_MAP_FIXED_NOREPLACE) {
    flags |= MAP_FIXED;
#ifdef MAP_EXCL
    flags |= MAP_EXCL;
#endif
  }

  if (linux_flags & LINUX_MAP_ANON) {
    flags |= MAP_ANON;
    fd = -1;
    offset = 0;
  } else {
    /* Match linuxulator: file-backed maps use MAP_NOSYNC. */
#ifdef MAP_NOSYNC
    flags |= MAP_NOSYNC;
#endif
  }

  if (linux_flags & (LINUX_MAP_GROWSDOWN | LINUX_MAP_STACK)) {
    flags |= MAP_STACK;
  }

  if (linux_flags & LINUX_MAP_32BIT) {
#ifdef __x86_64__
    /* Linux ignores MAP_32BIT when MAP_FIXED is set. */
    if ((linux_flags & LINUX_MAP_FIXED) == 0 &&
        (linux_flags & LINUX_MAP_FIXED_NOREPLACE) == 0) {
      flags |= MAP_32BIT;
    }
#else
    errno = EINVAL;
    return MAP_FAILED;
#endif
  }

  /* MAP_EXECUTABLE, MAP_DENYWRITE, MAP_NORESERVE, MAP_LOCKED,
   * MAP_POPULATE, MAP_NONBLOCK, MAP_HUGETLB, MAP_SYNC: no-ops or
   * best-effort ignored on FreeBSD (same spirit as linuxulator). */

  /*
   * Linux often honors address hints. FreeBSD may ignore them unless
   * MAP_FIXED is set. Try MAP_FIXED|MAP_EXCL first when a hint was given,
   * matching linux_mmap_common().
   */
  if (addr != NULL && (flags & MAP_FIXED) == 0) {
    int hint_flags = flags | MAP_FIXED;
#ifdef MAP_EXCL
    hint_flags |= MAP_EXCL;
#endif
    void* p = mmap(addr, len, prot, hint_flags, fd, offset);
    if (p != MAP_FAILED) {
      return p;
    }
  }

  return mmap(addr, len, prot, flags, fd, offset);
}

void* shim_mmap_impl(void *addr, size_t len, int prot, int linux_flags, int fd, linux_off_t offset) {
  return shim_mmap64_impl(addr, len, prot, linux_flags, fd, offset);
}

SHIM_WRAP(mmap);
SHIM_WRAP(mmap64);

static int shim_munmap_impl(void* addr, size_t len) {
  if ((uintptr_t)addr & (getpagesize() - 1)) {
    errno = EINVAL;
    return -1;
  }
  return munmap(addr, len);
}

SHIM_WRAP(munmap);

static void* shim_mremap_impl(void* old_address, size_t old_size, size_t new_size, int flags, va_list args) {
  errno = ENOSYS;
  return (void*)-1;
}

SHIM_WRAP(mremap);

#define LINUX_MS_ASYNC      1
#define LINUX_MS_INVALIDATE 2
#define LINUX_MS_SYNC       4

static int linux_to_native_msync_flags(int linux_flags) {

  if (linux_flags & ~(LINUX_MS_ASYNC | LINUX_MS_INVALIDATE | LINUX_MS_SYNC)) {
    errno = EINVAL;
    return -1;
  }

  int flags = 0;
  if (linux_flags & LINUX_MS_ASYNC)      flags |= MS_ASYNC;
  if (linux_flags & LINUX_MS_INVALIDATE) flags |= MS_INVALIDATE;
  if (linux_flags & LINUX_MS_SYNC)       flags |= MS_SYNC;

  return flags;
}

static int shim_msync_impl(void *addr, size_t len, int linux_flags) {
  int flags = linux_to_native_msync_flags(linux_flags);
  if (flags < 0) {
    return -1;
  }
  return msync(addr, len, flags);
}

SHIM_WRAP(msync);
