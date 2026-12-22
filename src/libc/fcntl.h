#include <fcntl.h>

#define LINUX_F_GETFD  1
#define LINUX_F_SETFD  2
#define LINUX_F_GETFL  3
#define LINUX_F_SETFL  4
#define LINUX_F_GETLK  5
#define LINUX_F_SETLK  6
#define LINUX_F_SETLKW 7
#define LINUX_F_SETOWN 8
#define LINUX_F_GETOWN 9

#define LINUX_F_DUPFD_CLOEXEC 1030
#define LINUX_F_ADD_SEALS     1033

/* Linux x86 open(2) flags — must match linuxulator linux_file.h (octal). */
#define LINUX_O_RDONLY    0x00000
#define LINUX_O_WRONLY    0x00001
#define LINUX_O_RDWR      0x00002
#define LINUX_O_CREAT     0x00040
#define LINUX_O_EXCL      0x00080
#define LINUX_O_NOCTTY    0x00100
#define LINUX_O_TRUNC     0x00200
#define LINUX_O_APPEND    0x00400
#define LINUX_O_NONBLOCK  0x00800
#define LINUX_O_NDELAY    LINUX_O_NONBLOCK
#define LINUX_O_SYNC      0x01000
#define LINUX_O_ASYNC     0x02000
#define LINUX_O_DIRECT    0x04000
#define LINUX_O_LARGEFILE 0x08000
#define LINUX_O_DIRECTORY 0x10000
#define LINUX_O_NOFOLLOW  0x20000
#define LINUX_O_NOATIME   0x40000
#define LINUX_O_CLOEXEC   0x80000
#define LINUX_O_PATH      0x200000
#define LINUX_O_TMPFILE   (0x400000 | LINUX_O_DIRECTORY)

#define KNOWN_LINUX_OPEN_FLAGS ( \
 LINUX_O_RDONLY    |             \
 LINUX_O_WRONLY    |             \
 LINUX_O_RDWR      |             \
 LINUX_O_CREAT     |             \
 LINUX_O_EXCL      |             \
 LINUX_O_NOCTTY    |             \
 LINUX_O_TRUNC     |             \
 LINUX_O_APPEND    |             \
 LINUX_O_NONBLOCK  |             \
 LINUX_O_SYNC      |             \
 LINUX_O_ASYNC     |             \
 LINUX_O_DIRECT    |             \
 LINUX_O_LARGEFILE |             \
 LINUX_O_DIRECTORY |             \
 LINUX_O_NOFOLLOW  |             \
 LINUX_O_NOATIME   |             \
 LINUX_O_CLOEXEC   |             \
 LINUX_O_PATH      |             \
 LINUX_O_TMPFILE                 \
)

/* Linux AT_* for openat; AT_FDCWD matches FreeBSD (-100). */
#define LINUX_AT_FDCWD            -100
#define LINUX_AT_SYMLINK_NOFOLLOW 0x100
#define LINUX_AT_REMOVEDIR        0x200
#define LINUX_AT_SYMLINK_FOLLOW   0x400
#define LINUX_AT_EACCESS          0x200
#define LINUX_AT_NO_AUTOMOUNT     0x800
#define LINUX_AT_EMPTY_PATH       0x1000

int linux_to_native_open_flags(int linux_flags);
