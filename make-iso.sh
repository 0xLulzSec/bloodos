#!/usr/bin/env bash
# Build a hybrid BIOS+UEFI bootable ISO (GRUB multiboot2).
# Needs: grub-pc-bin, grub-efi-amd64-bin, xorriso, mtools.
set -euo pipefail
cd "$(dirname "$0")"
[ -f build/bloodos.elf ] || ./build.sh

rm -rf build/iso
mkdir -p build/iso/boot/grub
cp build/bloodos.elf build/iso/boot/bloodos.elf
cat > build/iso/boot/grub/grub.cfg <<'EOF'
set timeout=2
set default=0
insmod all_video
set gfxmode=1024x768x32
set gfxpayload=keep
menuentry "BloodOS (kernel Blood Lang)" {
    multiboot2 /boot/bloodos.elf
    boot
}
EOF

grub-mkrescue -o build/bloodos.iso build/iso 2>&1 | tail -n 3
echo "built build/bloodos.iso ($(stat -c%s build/bloodos.iso) bytes)"
