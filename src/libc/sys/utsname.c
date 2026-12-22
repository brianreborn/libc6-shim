#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/sysctl.h>
#include <sys/utsname.h>
#include "../../shim.h"
#include "utsname.h"

/*
 * Linux apps (including libcuda via nv-sglrun) expect uname(2) to look like
 * Linuxulator: sysname "Linux", release from compat.linux.osrelease (default
 * 5.15.0), machine "x86_64". Reporting FreeBSD here has caused subtle NVIDIA
 * userspace failures; keep nodename/version from the host.
 */
static void shim_linux_osname(char *dst, size_t dstsz) {
  const char *env = getenv("SHIM_LINUX_OSNAME");
  if (env && env[0]) {
    strlcpy(dst, env, dstsz);
    return;
  }
  size_t len = dstsz;
  if (sysctlbyname("compat.linux.osname", dst, &len, NULL, 0) != 0 || dst[0] == 0)
    strlcpy(dst, "Linux", dstsz);
}

static void shim_linux_osrelease(char *dst, size_t dstsz) {
  const char *env = getenv("SHIM_LINUX_OSRELEASE");
  if (env && env[0]) {
    strlcpy(dst, env, dstsz);
    return;
  }
  size_t len = dstsz;
  if (sysctlbyname("compat.linux.osrelease", dst, &len, NULL, 0) != 0 || dst[0] == 0)
    strlcpy(dst, "5.15.0", dstsz);
}

static int shim_uname_impl(struct linux_utsname* linux_name) {

  struct utsname name;

  int err = uname(&name);
  if (err == 0) {
    char osname[65];
    char osrelease[65];
    char *p;

    memset(linux_name, 0, sizeof(struct linux_utsname));

    shim_linux_osname(osname, sizeof(osname));
    shim_linux_osrelease(osrelease, sizeof(osrelease));

    strlcpy(linux_name->sysname,  osname,    65);
    strlcpy(linux_name->nodename, name.nodename, 65);
    strlcpy(linux_name->release,  osrelease, 65);

    /* Match linuxulator: host kern.version with newlines stripped. */
    strlcpy(linux_name->version, name.version, 65);
    for (p = linux_name->version; *p != 0; ++p) {
      if (*p == '\n') {
        *p = 0;
        break;
      }
    }

    strlcpy(linux_name->machine,
#ifdef __x86_64__
      "x86_64"
#elif defined(__i386__)
      access("/libexec/ld-elf32.so.1", F_OK) == 0 ? "x86_64" : "i686"
#else
      name.machine
#endif
      , 65);

    strlcpy(linux_name->domainname, "", 65);
  }

  return err;
}

SHIM_WRAP(uname);
