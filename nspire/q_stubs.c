/*
 * Parts of QEMU that have nothing to talk to on a calculator: network, USB,
 * Bluetooth, sound, migration, remote debugging, daemon handling.
 * Commands that end up here answer with a plain "not available".
 *
 * Released under the GNU GPL, version 2 or later.
 */
#include "qemu-common.h"
#include "sysemu.h"
#include "monitor.h"
#include "net.h"
#include "block_int.h"
#include "blockdev.h"
#include "acl.h"
#include "gdbstub.h"
#include "disas.h"
#include "migration.h"
#include "block-migration.h"
#include "kvm.h"
#include "audio/audio.h"
#include "hw/usb.h"
#include "hw/usb-uhci.h"
#include "hw/pc.h"
#include "hw/pci.h"
#include "hw/pcie_aer.h"
#include "hw/xen.h"
#include "hw/bt.h"
#include "bt-host.h"
#include "balloon.h"
#include "qemu_socket.h"

static int unavailable(Monitor *mon)
{
    if (mon) {
        monitor_printf(mon, "Not available on the calculator\n");
    }
    return -1;
}

/* ---- memory (instead of oslib-posix.c) ---- */
void *qemu_oom_check(void *ptr)
{
    if (!ptr) {
        nsp_fatal("Not enough free memory on the calculator.\n\n"
                  "Choose less RAM in QEMU's first menu (or -m in an options file), "
                  "or restart the calculator to free some.");
    }
    return ptr;
}

void *qemu_memalign(size_t alignment, size_t size)
{
    return qemu_oom_check(nsp_memalign(alignment, size));
}

void *qemu_vmalloc(size_t size)
{
    return qemu_memalign(4096, size);
}

void qemu_vfree(void *ptr)
{
    nsp_free(ptr);
}

int qemu_get_thread_id(void)
{
    return 1;
}

int qemu_create_pidfile(const char *filename)
{
    return -1;
}

ssize_t qemu_write_full(int fd, const void *buf, size_t count)
{
    errno = ENOSYS;
    return 0;
}

int ftruncate(int fd, off_t length)
{
    errno = ENOSYS;
    return -1;
}

/* ---- process handling (instead of os-posix.c) ---- */
void os_setup_early_signal_handling(void) {}
void os_setup_signal_handling(void) {}
void os_setup_post(void) {}
void os_set_line_buffering(void) {}
void os_set_proc_name(const char *s) {}
void os_daemonize(void) {}
void os_pidfile_error(void) {}
void os_parse_cmd_args(int index, const char *optarg)
{
    /* daemon, chroot and the like: nothing to do */
}
char *os_find_datadir(const char *argv0)
{
    return qemu_strdup("");
}
int socket_init(void)
{
    return 0;
}

/* ---- network ---- */
int default_net;
static QemuOptsList *unused_opts;

int net_init_clients(void) { return 0; }
void net_check_clients(void) {}
void net_cleanup(void) {}
int net_client_parse(QemuOptsList *opts_list, const char *str)
{
    if (strcmp(str, "none")) {
        nsp_log("network option ignored: %s\n", str);
    }
    return 0;
}
void do_info_network(Monitor *mon) { unavailable(mon); }
int do_set_link(Monitor *mon, const QDict *q, QObject **r) { return unavailable(mon); }
void net_host_device_add(Monitor *mon, const QDict *q) { unavailable(mon); }
void net_host_device_remove(Monitor *mon, const QDict *q) { unavailable(mon); }
int do_netdev_add(Monitor *mon, const QDict *q, QObject **r) { return unavailable(mon); }
int do_netdev_del(Monitor *mon, const QDict *q, QObject **r) { return unavailable(mon); }
int qemu_show_nic_models(const char *arg, const char *const *models) { return 0; }
void qemu_check_nic_model(NICInfo *nd, const char *model) {}
int qemu_find_nic_model(NICInfo *nd, const char * const *models, const char *def) { return -1; }

/* ---- hot plug ---- */
void pci_device_hot_add(Monitor *mon, const QDict *q) { unavailable(mon); }
void drive_hot_add(Monitor *mon, const QDict *q) { unavailable(mon); }
void do_pci_device_hot_remove(Monitor *mon, const QDict *q) { unavailable(mon); }
void pcie_aer_inject_error_print(Monitor *mon, const QObject *data) { unavailable(mon); }
int do_pcie_aer_inejct_error(Monitor *mon, const QDict *q, QObject **r)
{
    return unavailable(mon);
}

/* ---- migration ---- */
int do_migrate(Monitor *mon, const QDict *q, QObject **r) { return unavailable(mon); }
int do_migrate_cancel(Monitor *mon, const QDict *q, QObject **r) { return unavailable(mon); }
int do_migrate_set_speed(Monitor *mon, const QDict *q, QObject **r) { return unavailable(mon); }
int do_migrate_set_downtime(Monitor *mon, const QDict *q, QObject **r) { return unavailable(mon); }
void do_info_migrate_print(Monitor *mon, const QObject *data) { unavailable(mon); }
void do_info_migrate(Monitor *mon, QObject **ret) { *ret = NULL; }
uint64_t migrate_max_downtime(void) { return 30000000; }
int qemu_start_incoming_migration(const char *uri) { return -ENOSYS; }
void blk_mig_init(void) {}

/* ---- balloon ---- */
void monitor_print_balloon(Monitor *mon, const QObject *data) { unavailable(mon); }
int do_info_balloon(Monitor *mon, MonitorCompletion cb, void *opaque) { return -1; }
int do_balloon(Monitor *mon, const QDict *params, MonitorCompletion cb, void *opaque)
{
    return -1;
}

/* ---- access lists (used by VNC only) ---- */
qemu_acl *qemu_acl_find(const char *aclname) { return NULL; }
void qemu_acl_reset(qemu_acl *acl) {}
int qemu_acl_append(qemu_acl *acl, int deny, const char *match) { return -1; }
int qemu_acl_insert(qemu_acl *acl, int deny, const char *match, int index) { return -1; }
int qemu_acl_remove(qemu_acl *acl, const char *match) { return -1; }

/* ---- debugger and disassembler ---- */
int gdbserver_start(const char *port) { return -1; }
void gdb_set_stop_cpu(CPUState *env) {}
struct syminfo *syminfos = NULL;
void disas(FILE *out, void *code, unsigned long size) {}
void target_disas(FILE *out, target_ulong code, target_ulong size, int flags) {}
void monitor_disas(Monitor *mon, CPUState *env, target_ulong pc, int nb_insn,
                   int is_physical, int flags)
{
    unavailable(mon);
}
const char *lookup_symbol(target_ulong orig_addr) { return ""; }

/* ---- KVM, Xen ---- */
int kvm_init(void) { return -ENOSYS; }
int xen_init(void) { return -ENOSYS; }
void xen_piix_pci_write_config_client(uint32_t address, uint32_t val, int len) {}

/* ---- USB, Bluetooth ---- */
USBDevice *usbdevice_create(const char *cmdline) { return NULL; }
void usb_info(Monitor *mon) { unavailable(mon); }
void usb_host_info(Monitor *mon) { unavailable(mon); }
USBDevice *usb_host_device_open(const char *devname) { return NULL; }
int usb_host_device_close(const char *devname) { return -1; }
int usb_device_delete_addr(int busnr, int addr) { return -1; }
void usb_uhci_piix3_init(PCIBus *bus, int devfn) {}
USBDevice *usb_bt_init(HCIInfo *hci) { return NULL; }
struct HCIInfo *bt_new_hci(struct bt_scatternet_s *net) { return NULL; }
struct HCIInfo *bt_host_hci(const char *id) { return NULL; }
void bt_vhci_init(struct HCIInfo *info) {}
struct bt_device_s *bt_keyboard_init(struct bt_scatternet_s *net) { return NULL; }

/* ---- the calculator has no speaker ---- */
void AUD_set_active_out(SWVoiceOut *sw, int on) {}
void AUD_help(void) {}
void AUD_register_card(const char *name, QEMUSoundCard *card) {}
SWVoiceOut *AUD_open_out(QEMUSoundCard *card, SWVoiceOut *sw, const char *name,
                         void *opaque, audio_callback_fn fn, struct audsettings *s)
{
    return NULL;
}
void AUD_log(const char *cap, const char *fmt, ...) {}
int AUD_write(SWVoiceOut *sw, void *buf, int size) { return 0; }

/* ---- video cards that are not built ---- */
void pci_cirrus_vga_init(PCIBus *bus) { nsp_fatal("The cirrus video card is not included. Use -vga std."); }
void isa_cirrus_vga_init(void) { nsp_fatal("The cirrus video card is not included. Use -vga std."); }
