/* QEMU host configuration for the TI-Nspire CX II (ndless), hand-written. */
#ifndef NSP_CONFIG_HOST_H
#define NSP_CONFIG_HOST_H
#define CONFIG_NSPIRE 1
#define HOST_ARM 1
#define HOST_LONG_BITS 32
#define CONFIG_POSIX 1
#define CONFIG_IOVEC_UNUSED 1
#define CONFIG_BDRV_WHITELIST NULL
#define CONFIG_UNAME_RELEASE ""
#define CONFIG_AUDIO_DRIVERS
#define CONFIG_QEMU_PREFIX "/"
#define CONFIG_QEMU_DATADIR "/"
#define CONFIG_QEMU_CONFDIR "/"
#define CONFIG_QEMU_BINDIR "/"
#define CONFIG_QEMU_LOCALSTATEDIR "/"
#define CONFIG_QEMU_SHAREDIR "/"
#define QEMU_VERSION "0.15.1"
#define QEMU_PKGVERSION " (nspire)"
#define CONFIG_FNMATCH 1
#endif
