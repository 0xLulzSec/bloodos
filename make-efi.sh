#!/usr/bin/env bash
# Native UEFI: BOOTX64.EFI with embedded kernel, ESP FAT image, no GRUB.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build/efi
ENTRY=$(nm build/bloodos.elf | awk '$3=="efi_entry"{print "0x"$1}')
echo "efi_entry at $ENTRY"
clang --target=x86_64-unknown-windows -ffreestanding -fno-stack-protector \
    -fshort-wchar -mno-red-zone -O2 -DEFI_ENTRY_ADDR=$ENTRY \
    -c boot/efi.c -o build/efi/efi.o
lld-link-23 /subsystem:efi_application /entry:efi_main /nodefaultlib \
    /out:build/efi/BOOTX64.EFI build/efi/efi.o
# ESP FAT image with EFI/BOOT/BOOTX64.EFI
rm -f build/esp.img
dd if=/dev/zero of=build/esp.img bs=1M count=64 status=none
mformat -i build/esp.img -F ::
mmd -i build/esp.img ::/EFI ::/EFI/BOOT
mcopy -i build/esp.img build/efi/BOOTX64.EFI ::/EFI/BOOT/BOOTX64.EFI
echo "built build/efi/BOOTX64.EFI ($(stat -c%s build/efi/BOOTX64.EFI) bytes) + build/esp.img"
