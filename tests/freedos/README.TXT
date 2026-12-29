FreeDOS 1.4 for QEMU on the TI-Nspire CX II
===========================================

A small hard disk with FreeDOS, made from the official packages for
https://github.com/radiant803/qemu-nspire

COMMANDS TO TRY
  DIR            list files              EDIT NAME.TXT  write a text file
  CD GAMES       go to a folder          MD GAMES       make a folder
  MEM            show memory             TREE           show all folders
  CHKDSK C:      check the disk          DIR /?         help for a command

KEYS
  doc            QEMU's menu             var            Alt
  del            Backspace               esc            Esc
  menu + 1..0    F1 to F10               scratchpad     arrows or mouse
  In EDIT: Alt opens the menu. Save and exit are in the File menu.

CHKDSK can take a minute or more, and shows nothing while it works.

BEFORE YOU QUIT
  Save your work and go back to the C:\> prompt. Then type HALT and wait
  about 10 seconds, or press doc and choose Quit. What you save stays on
  this disk.

LICENCES
  C:\FREEDOS\DOC\PACKAGES.TXT lists every program with its licence.
  Most are under the GNU GPL version 2, in COPYING.TXT there. The source
  code is in freedos-packages-and-sources.zip, next to this image on the
  download page. All of it comes with NO WARRANTY.

FreeDOS is a trademark of Jim Hall. See https://www.freedos.org
