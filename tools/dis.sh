#!/bin/sh
# clos2-nx (2026-12-22): disassembles a range of a loaded image with devkitPPC's objdump.
#   tools/dis.sh START END [IMAGE]      (hex addresses without 0x; default out/renut_image.bin)
IMG=${3:-out/renut_image.bin}
/c/devkitPro/devkitPPC/bin/powerpc-eabi-objdump -D -b binary -m powerpc:620 -M power7 -EB --adjust-vma=0x82000000 \
  --start-address=0x$1 --stop-address=0x$2 "$IMG" | tail -n +8 | cut -f1,3-
