<div align="center">

<img src="docs/assets/logo.png" alt="BloodOS logo" width="180">

# BloodOS

### Operating system kernel written in Blood Lang

Blood-droplet boot animation · blood-red GUI · real terminal · Files

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-c41e24.svg)](LICENSE)
[![Blood Lang](https://img.shields.io/badge/Blood%20Lang-0.0.30-c41e24.svg)](#build--run)
[![Arch](https://img.shields.io/badge/arch-x86__64-111111.svg)](#)
[![UEFI](https://img.shields.io/badge/boot-UEFI%20%2B%20BIOS-111111.svg)](#)

<img src="docs/assets/clean-desktop.jpg" alt="BloodOS desktop" width="100%">

</div>

## About

BloodOS is a new x86_64 operating system whose kernel is written almost
entirely in **Blood Lang**: scheduler, paging, filesystem, networking,
syscalls, GUI, and shell. Ring-3 userland, Blood programs, threads,
SMP, and native UEFI without GRUB already run and are verified in QEMU.

License: **GPL-3.0** (see [`LICENSE`](LICENSE)).

## Screenshot

| Login | Desktop |
|---|---|
| <img src="docs/assets/login.jpg" alt="BloodOS login"> | <img src="docs/assets/clean-desktop.jpg" alt="BloodOS desktop"> |

## GUI mockup

Boot, login, desktop + terminal, Files, system monitor, settings,
app launcher, and shutdown — matching the implemented pixel-perfect
GUI style: blood-red veins, same droplet-slash logo everywhere,
no URL text.

> Boot, login, desktop, terminal, and Files are implemented.
> Monitor, settings, launcher, and shutdown are design targets.

<div align="center">
<img src="docs/assets/mockup.jpg" alt="Complete BloodOS GUI mockup" width="100%">
</div>

## Highlights

- **Blood Lang kernel** — W^X paging, COW fork, preemptive scheduler,
  4-CPU SMP, IOAPIC, LAPIC timer, IPI, per-CPU workqueues.
- **Linux-like userland** — ELF64 ring 3, fork/execve/waitpid, signals,
  pipes, dup, job control, threads/pthread/futex, Blood Tasks.
- **Filesystem + devices** — persistent BloodFS on virtio-blk, VFS,
  `/proc`, `/dev`, stat/clock/uname.
- **Network** — virtio-net, ARP/IPv4/ICMP/UDP, DHCP, DNS query,
  multiple TCP connections + retransmit, ring-3 HTTP server.
- **Real GUI** — blood-droplet boot animation, login screen,
  pixel-perfect desktop, GUI terminal running real commands, Files
  click-to-open/run, blood splash on
  wallpaper click, PS/2 mouse.
- **Four boot paths** — QEMU direct, GRUB ISO BIOS, GRUB ISO UEFI,
  native UEFI `BOOTX64.EFI` without GRUB.
- **Blood stays current** — tracks the latest Blood Lang release on
  GitHub (0.0.30 at the time of writing).

## Verified in QEMU

- Four boot paths: QEMU direct, GRUB ISO BIOS, GRUB ISO UEFI, native UEFI without GRUB.
- Blood kernel: W^X paging, COW fork, preemptive scheduler, 4-CPU SMP, IOAPIC, LAPIC timers, IPI, per-CPU workqueues, user processes on APs.
- Linux-like userland: ELF64 ring 3, fork/execve/waitpid, signals, pipes, dup, job control, threads/pthread/futex, Blood Tasks (`par_map` result 338392).
- BloodFS + VFS + `/proc` + `/dev`, stat/clock/uname, persistent disk.
- Networking: virtio-net, ARP/IPv4/ICMP/UDP, DHCP, DNS queries, multiple TCP + retransmit, ring-3 HTTP server.
- GUI: droplet boot animation, login, pixel-perfect desktop, real GUI terminal, Files click-to-open/run, PS/2 mouse.
- USB UHCI HID keyboard, brk/mmap, per-process address spaces.

## How it works

Blood 0.0.30 has no bare-metal target yet. `kernel/kernel.blood` is a pure Blood kernel (`caps: []`) built as a linux-x64 staticlib with `BLOOD_CPU=generic`, linked freestanding with `--gc-sections`. Hardware goes through `extern service` Hw/Serial implemented by `boot/shim.c`; the hosted runtime end is provided by `boot/alloc.c`. `boot/boot.S` handles Multiboot1+2, identity-mapped 4 GiB, long mode, and TLS FS base. Note: `.tbss` must not be zeroed, it carries `.tdata` initial values.

## Build & run

```sh
./build.sh        # build/bloodos.elf + bloodos32.elf
./run.sh          # QEMU direct boot, serial to stdout
./make-iso.sh     # hybrid BIOS+UEFI ISO (GRUB)
./make-efi.sh     # native UEFI BOOTX64.EFI + build/esp.img
./user/build-user.sh && ./user/build-blood-hello.sh
qemu-system-x86_64 -cdrom build/bloodos.iso -boot d -m 512 \
    -drive file=build/bloodfs.img,format=raw,if=none,id=hd0 \
    -device virtio-blk-pci,drive=hd0,disable-modern=on
```

Host kernel tests: `cd kernel && ~/.blood/toolchains/v0.0.30/blood test .` (5 tests).

## Honest limitations

- Login screen is visual only; no real password authentication yet.
- Identity-mapped 4 GiB paging, no higher-half; framebuffers above 4 GiB unhandled.
- TCP: max 8 connections, 2 KiB RX each, no congestion control.
- BloodFS: contiguous files, max 32 entries, no permissions/timestamps/delete/journaling.
- Drivers: virtio legacy + UHCI only; no AHCI/NVMe/xHCI/physical Ethernet yet.

## Contributing

**Open to contributors.** Issues, PRs, GUI apps, drivers, docs, and
tests welcome. See [`CONTRIBUTING.md`](CONTRIBUTING.md).

## Roadmap

1. Real hardware boot.
2. Real login authentication.
3. BloodFS permissions/timestamps/delete/journaling.
4. Higher-half kernel.
5. More drivers.
