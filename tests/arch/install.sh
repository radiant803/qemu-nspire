# Runs inside the Arch 0.5 CD's shell: installs a small Arch onto the first disk.
exec > /dev/tts/0 2>&1
set -x
cd /
mke2fs -m 1 /dev/discs/disc0/part1
mkdir -p /mnt /src
mount -t ext2 /dev/discs/disc0/part1 /mnt || mount /dev/discs/disc0/part1 /mnt
mount -t iso9660 /dev/cdroms/cdrom0 /src
P=/src/arch/pkg
mkdir -p /mnt/var/lib/pacman /mnt/tmp
cd /mnt/tmp; tar xzf $P/setup/pacman.pkg.tar.gz; ls; cd /
PM=/mnt/tmp/usr/bin/pacman; [ -x $PM ] || PM=`find /mnt/tmp -name 'pacman*' -type f | grep bin | head -n 1`
cp `find /mnt/tmp -name pacman.conf | head -n 1` /etc/pacman.conf || touch /etc/pacman.conf
mkdir -p /mnt/etc
for p in filesystem glibc bash ncurses readline zlib pam shadow sysvinit initscripts devfsd modutils util-linux e2fsprogs \
  fileutils sh-utils textutils findutils grep sed mawk gzip bzip2 tar diffutils procps psmisc net-tools netkit-base tcp_wrappers \
  sysklogd dcron less which mktemp file kbd gdbm popt pacman vim grub procinfo slocate kernel; do
  f=`ls $P/$p-[0-9]*.pkg.tar.gz`
  # one at a time: only libraries' order matters, and files we can do without go at once to save room
  $PM -r /mnt -A --nodeps $f || $PM -r /mnt -d -A $f || echo "FAILED $p"
  rm -rf /mnt/usr/share/locale /mnt/usr/share/i18n /mnt/usr/lib/locale /mnt/usr/lib/gconv /mnt/usr/lib/*_p.a /mnt/usr/lib/*.a \
    /mnt/usr/include/* /mnt/usr/src/linux* /mnt/usr/share/doc /mnt/usr/doc /mnt/usr/info /mnt/usr/share/vim/vim62/doc
done
rm -rf /mnt/tmp/* /mnt/tmp/.PKGINFO /mnt/tmp/.FILELIST
cd /mnt/lib/modules/*/kernel/drivers && ls && rm -rf net/wan net/wireless net/tokenring net/pcmcia usb sound media isdn scsi ieee1394 atm message bluetooth pcmcia hotplug
cd /
mount -t proc none /mnt/proc
ls -l /mnt/boot /mnt/boot/grub /mnt/usr/lib/grub /mnt/usr/share/grub /mnt/usr/lib/grub/*
mkdir -p /mnt/boot/grub
for d in /mnt/usr/lib/grub/i386-pc /mnt/usr/share/grub/i386-pc /mnt/usr/lib/grub; do [ -f $d/stage1 ] && cp $d/* /mnt/boot/grub/; done
cat > /mnt/boot/grub/menu.lst <<X
timeout 3
default 0
title Arch Linux 0.5
root (hd0,0)
kernel /boot/vmlinuz root=/dev/discs/disc0/part1 ro
X
echo "/dev/discs/disc0/part1 / ext2 defaults 0 1
none /proc proc defaults 0 0
/dev/cdroms/cdrom0 /mnt/cd iso9660 ro,user,noauto,unhide 0 0
/dev/floppy/0 /mnt/fl vfat user,noauto,unhide 0 0" > /mnt/etc/fstab
sed 's/^INTERFACES=.*/INTERFACES=(lo)/; s/^HOSTNAME=.*/HOSTNAME="nspire"/; s/^DAEMONS=.*/DAEMONS=(!pcmcia network)/' /mnt/etc/rc.conf > /tmp/rc; cat /tmp/rc > /mnt/etc/rc.conf
sed '/^c[3-6]:/d' /mnt/etc/inittab > /tmp/it; cat /tmp/it > /mnt/etc/inittab
mount -t devfs none /mnt/dev
mkdir -p /mnt/var/lib/hwclock; chroot /mnt /sbin/ldconfig; chroot /mnt /sbin/depmod -a -F /boot/System.map 2.4.21
echo "(hd0) /dev/discs/disc0/disc" > /mnt/boot/grub/device.map
printf 'root (hd0,0)\nsetup (hd0)\nquit\n' | chroot /mnt /sbin/grub --batch --device-map=/boot/grub/device.map
chroot /mnt /usr/bin/pacman -Q
df; umount /mnt/dev; umount /mnt/proc
dd if=/dev/zero of=/mnt/zero bs=64k; rm /mnt/zero
umount /mnt; sync
echo INSTALL-DONE
