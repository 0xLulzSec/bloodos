#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
[ -f build/bloodos32.elf ] || ./build.sh
[ -f build/bloodfs.img ] || dd if=/dev/zero of=build/bloodfs.img bs=1M count=16 status=none
exec qemu-system-x86_64 -kernel build/bloodos32.elf -m 512 \
    -drive file=build/bloodfs.img,format=raw,if=none,id=hd0 \
    -device virtio-blk-pci,drive=hd0,disable-modern=on \
    -netdev user,id=net0,dns=10.0.2.3,hostfwd=tcp::18080-:8080,hostfwd=udp::18081-:7,hostfwd=udp::18053-:12345 \
    -device virtio-net-pci,netdev=net0,disable-modern=on \
  -device piix3-usb-uhci,id=usb0 -device usb-kbd,bus=usb0.0 -smp 4 \
    -display none -serial stdio -monitor none -no-reboot
