/* utmqemu ARCH args... : run the QEMU system emulator bundled with UTM. */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    char p[512]; snprintf(p, sizeof p, "/Applications/UTM.app/Contents/Frameworks/qemu-%s-softmmu.framework/qemu-%s-softmmu", argv[1], argv[1]);
    void *h = dlopen(p, RTLD_NOW); if (!h) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    void (*init)(int, char **) = dlsym(h, "qemu_init"); int (*loop)(void) = dlsym(h, "qemu_main_loop"); void (*clean)(int) = dlsym(h, "qemu_cleanup");
    init(argc - 1, argv + 1); int r = loop(); clean(r); return r; }
