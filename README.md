<div align="center">

<img src="docs/assets/logo.png" alt="BloodOS logo" width="180">

# BloodOS

### Operating system kernel written in Blood Lang

Boot animation tetesan darah · GUI merah darah · terminal asli · Files · animasi interaktif

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-c41e24.svg)](LICENSE)
[![Blood Lang](https://img.shields.io/badge/Blood%20Lang-0.0.30-c41e24.svg)](#build--run)
[![Arch](https://img.shields.io/badge/arch-x86__64-111111.svg)](#)
[![UEFI](https://img.shields.io/badge/boot-UEFI%20%2B%20BIOS-111111.svg)](#)

<img src="docs/assets/desktop.jpg" alt="BloodOS desktop" width="100%">

</div>

## Tentang

BloodOS adalah OS x86_64 baru dengan kernel hampir seluruhnya ditulis
pakai **Blood Lang**: scheduler, paging, filesystem, network, syscall,
GUI, sampai shell. Userland ring 3, program Blood, threads, SMP, dan
native UEFI tanpa GRUB sudah jalan dan terbukti di QEMU.

Lisensi: **GPL-3.0** (lihat [`LICENSE`](LICENSE)).

## Screenshot

| Login | Desktop + animasi interaktif |
|---|---|
| <img src="docs/assets/login.jpg" alt="BloodOS login"> | <img src="docs/assets/desktop.jpg" alt="BloodOS desktop"> |

## Mockup GUI lengkap

Boot, login, desktop, launcher, terminal, files, code editor, drum
machine, monitor, settings, web, music, calendar, notifications,
shutdown, dan design tokens — full dither, logo tetes slash yang sama
di semua tempat, tanpa tulisan URL.

<div align="center">
<img src="docs/assets/mockup.jpg" alt="BloodOS GUI mockup lengkap" width="100%">
</div>

## Fitur utama

- **Kernel Blood Lang** — paging W^X, COW fork, scheduler preemptive,
  SMP 4 CPU, IOAPIC, LAPIC timer, IPI, workqueue per-CPU.
- **Userland ala Linux** — ELF64 ring 3, fork/execve/waitpid, signal,
  pipe, dup, job control, threads/pthread/futex, Blood Tasks.
- **Filesystem + device** — BloodFS persisten di virtio-blk, VFS,
  `/proc`, `/dev`, stat/clock/uname.
- **Network** — virtio-net, ARP/IPv4/ICMP/UDP, DHCP, DNS query,
  multiple TCP + retransmit, HTTP server ring 3.
- **GUI asli** — boot animation tetesan darah, login screen, desktop
  pixel-perfect, terminal GUI bisa ketik perintah beneran, Files klik
  folder/file jalankan program, sequencer beat interaktif, splash
  darah klik wallpaper, mouse PS/2.
- **Boot empat jalur** — QEMU direct, ISO GRUB BIOS, ISO GRUB UEFI,
  native UEFI `BOOTX64.EFI` tanpa GRUB.
- **Blood selalu update** — mengikuti rilis Blood Lang terbaru di
  GitHub (0.0.30 saat README ini ditulis).

## Status terbukti di QEMU


- **Boot empat jalur**: QEMU `-kernel` (Multiboot1), ISO GRUB BIOS
  (Multiboot2), ISO GRUB UEFI/OVMF (Multiboot2 + GOP framebuffer), dan
  **native UEFI tanpa GRUB** (`make-efi.sh` -> `BOOTX64.EFI` +
  `build/esp.img`, stub `boot/efi.c` memuat kernel ELF tertanam,
  membangun info Multiboot2 dari GOP/ACPI/memory map EFI,
  ExitBootServices, lompat ke `efi_entry` long mode).
- **Allocator**: `Vec`/`str`/`Map`/sort hidup di kernel (self-test sum
  500528, diverifikasi tiap boot dan bisa diulang dari shell `heap`).
- **Keyboard + timer + shell**: IRQ1 PS/2 dan PIT 100 Hz masuk ke handler
  Blood (`blood_irq_handler`), shell Blood dengan perintah
  `help clear echo about uptime mem heap reboot halt`.
- **Console dua backend**: VGA text 80x25, atau framebuffer GOP
  (font 8x16 di `kernel/font.blood`, 24/32 bpp, urutan channel dari
  `red_field_position` tag Multiboot2).
- **Memory + paging**: parse memory map Multiboot1/2, frame allocator
  bitmap di Blood, page table dibangun Blood (identity 4 GiB, 4 KiB
  granularity di 64 MiB pertama, W^X, null page unmapped, MMIO uncached).
- **Scheduler preemptive**: kebijakan round-robin di Blood
  (`blood_schedule`), quantum 10 tick, sleep/yield, `ps`/`spawn`.
- **Storage + filesystem**: driver virtio-blk legacy PCI di Blood,
  BloodFS persisten di disk image (`format ls cat write disk`).
- **Userland ala Linux**: GDT user segment + TSS, syscall `int 0x80`
  nomor Linux (read/write/open/close, pipe=22, sleep=35, getpid=39,
  socket/bind/listen/accept=41/49/50/43, fork=57, exit=60, waitpid=61),
  ELF64 loader dari BloodFS ke ring 3 (`exec bin/init`), proses nakal
  yang menyentuh memori kernel di-segfault dan dimatikan tanpa
  menjatuhkan shell (`exec bin/bad`). Shell punya `uname free dmesg ps`.
- **Per-process address space + fork**: tiap proses page table sendiri
  (clone kernel mapping, user page privat), fork copy user page,
  zombie + waitpid. Terbukti: child counter=42, parent tetap 41.
- **VFS + fd + pipe**: direktori `bin/` `etc/`, `cd/pwd/ls/mkdir`,
  fd table per proses, open/read/write/close file, pipe antar proses
  hasil fork (`exec bin/pipetest`).
- **Network**: driver virtio-net di Blood, ARP/IPv4/ICMP/UDP/TCP.
  `ping` gateway OK, UDP echo port 7 (frame reply terverifikasi pcap),
  HTTP server ring 3 (`exec bin/httpd`) dijawab curl dari host lewat
  hostfwd: "Halo dari BloodOS ring 3!".
- **Execve + argv/envp + signal + redirect**: `exec bin/echoargs satu dua`
  menerima argc/argv/envp di stack; `execve=59` mengganti image proses
  (terbukti parent sigtest exec ke echoargs), `rt_sigaction=13` +
  `kill=62` + sigreturn trampoline (handler SIGUSR1 terbukti), redirect
  shell `echo halo > out.txt` lalu `cat out.txt`.
- **Program Blood userland**: `exec bin/blood-hello` — program ditulis
  Blood Lang (`user/blood-hello/hello.blood`, Vec 1..100 + string
  interpolation) jalan di ring 3 BloodOS, output
  `blood-hello: halo dari Blood userland sum 1..100 = 5050`, exit 0.
  Syscall `arch_prctl=158` memasang FS base TLS per proses.
- **SMP + LAPIC + IPI + per-CPU workqueue**: ACPI MADT (RSDP legacy
  area atau tag ACPI Multiboot2 + XSDT di UEFI), AP trampoline SIPI,
  4 CPU online di QEMU direct/BIOS/UEFI, `ipi` delivered=3, LAPIC
  timer periodik vector 0xF1 di tiap AP (`nproc` menampilkan counter +
  lapic-timer per CPU). `work` mengirim 12 job (sum/fib/prime) ke
  workqueue yang di-claim loop scheduler per-CPU di AP1/AP2/AP3 dengan
  hasil benar. **Proses user jalan di AP**: `execap bin/memtest`
  memberi affinity CPU, AP dengan GDT/TSS sendiri men-dispatch frame
  ring 3, syscall diserialkan spinlock kernel, LAPIC timer mempreempt
  ke scheduler AP. Terbukti memtest+fork COW dan blood-hello di AP.
  `ioapic` meroute IRQ0/IRQ1 lewat IOAPIC (MADT) ke vector 32/33 dan
  memask PIC; keyboard+timer tetap jalan sesudah switch.
- **USB HID keyboard**: driver UHCI + HID boot protocol di Blood
  (SET_ADDRESS/descriptor/configuration, interrupt endpoint polling),
  ketikan masuk ring keyboard yang sama dengan PS/2 (`usb` menampilkan
  report count). Terbukti mengetik login + perintah lewat USB keyboard.
- **Memori proses**: `brk=12` heap 0x600000, `mmap=9`/`munmap=11`/
  `mprotect=10` anonymous, **COW fork** (frame sharing refcount,
  write fault menyalin page, parent/child terisolasi terbukti di
  `exec bin/memtest`), frame proses + page table dibebaskan saat
  exit/waitpid/execve/segfault.
- **Shell userland + /proc**: `sh` menjalankan `/bin/sh` ring 3
  (stdin keyboard syscall, builtin cd/pwd/exit/help, fork+execve
  program, pipe `ls bin | cat`, redirect `echo halo > out.txt` dan
  `cat < out.txt`, dup2=33, chdir/getcwd=80/79, getdents64=217).
  Program userland: `ls cat echo wget` + demo lama. `/proc/cpuinfo`,
  `meminfo`, `uptime`, `version`, `mounts` digenerate kernel
  (`cat /proc/cpuinfo` dari sh).
- **Syscall stat/clock/getppid**: `stat=4`/`lstat=6`/`fstat=5`
  (mode file/dir, size, ino; ENOENT untuk path hilang), `getppid=110`,
  `clock_gettime=228`, `gettimeofday=96`, `time=201`, `uname=63`.
  Terbukti di `exec bin/systest`: stat /etc/hello.txt + /bin, fstat,
  uname BloodOS x86_64, clock diff ~570ms untuk sleep 50 tick,
  child ppid = pid parent.
- **TCP client + DHCP + DNS**: `connect=42` client TCP (terbukti
  `exec bin/wget` mengambil HTTP dari host 10.0.2.2), `dhcp`
  discover/offer/request/ack mengganti IP/gateway/DNS statis (lease
  10.0.2.15 gw 10.0.2.2 dns 10.0.2.3 dari slirp), `dns <nama>`
  resolver A record + `dnsserver <ip>`. Query DNS terverifikasi pcap;
  jawaban live belum terverifikasi di VM ini karena slirp DNS
  mengembalikan ICMP unreachable dan sandbox memblokir UDP keluar.
- **Multiple TCP + retransmit**: tabel 8 koneksi per-fd (RX buffer
  2 KiB + TX unacked 1 KiB per koneksi), listener accept banyak
  koneksi (httpd menjawab 3 curl berurutan), dua socket client hidup
  bersamaan terbukti di `exec bin/tcptest` (PONG-A/PONG-B tidak
  tertukar). Retransmit timer 500ms maks 10x untuk SYN/data/FIN
  belum di-ACK; simulasi loss `dropsyn`/`dropnext` membuktikan SYN
  dan data yang di-drop dikirim ulang sampai terkirim.
- **/dev + dup + job control**: `/dev/null zero full console tty
  urandom` (ls /dev, stat char device, write /dev/full = ENOSPC),
  `dup=32`, `fcntl=72` F_DUPFD, `lseek=8`, `ioctl=16` TIOCSPGRP.
  Terbukti di `exec bin/devtest`. Shell userland job control:
  `sleep 30 &`, `jobs`, `fg %1`, `bg %1`, `kill [-STOP/-CONT] %1`,
  Ctrl-Z menghentikan foreground (SIGTSTP, sisa sleep dibekukan),
  Ctrl-C membunuh foreground (SIGINT), kernel SIGSTOP/SIGCONT +
  waitpid WNOHANG/WUNTRACED. Program baru `bin/sleep`.
- **Threads + futex + pthread**: `clone=56` thread berbagi address
  space (tgid, gettid=186, CLONE_PARENT_SETTID/CHILD_CLEARTID,
  thread auto-reap, join via futex), `futex=202` WAIT/WAKE,
  `sched_yield=24`, `exit_group=231`. Shim `user/pthread.h`:
  pthread_create/join/detach/self, mutex futex, cond wait/signal/
  broadcast. Terbukti di `exec bin/threadtest`: 4 thread x 10000
  increment mutex = counter 40000, join ret 42, cond waiter bangun.
  pthread_create di runtime Blood userland (boot/alloc.c) juga nyata
  sekarang, bukan EAGAIN.
- **Blood Tasks di thread**: `bin/blood-hello` menjalankan
  `provide { std.tasks.PoolTasks }` + `std.tasks.par_map` 1..100
  kuadrat di worker thread BloodOS (pthread_create clone+futex,
  TLS per-thread + blood_thread_enter, caps .Scheduler), hasil
  338392 OK, exit 0. ELF loader mendukung image sampai 2 MiB.
- **GUI desktop BloodOS merah darah, logo tetes Blood, ikon flat, boot animation tetesan darah**:
  login screen GUI Arch (logo A filled, bloodos, password, tombol Login) lalu desktop
  (perintah `gui` juga bisa dari terminal), terminal GUI bisa ketik
  perintah beneran (uname/ls/ps/free/help, output tampil di window),
  wallpaper hitam-biru + segitiga cyan Arch + logo BloodOS, ikon
  Computer/Home/Terminal/Files, waybar atas (logo BloodOS, workspace 1-4, jam, CPU/RAM, user),
  dock bawah tengah ikon keren, rofi launcher tengah.
  Files GUI navigasi folder/file BloodFS beneran (sidebar Home/bin/etc, klik folder, ukuran file). Window bisa drag titlebar, minimize/maximize/close, mouse PS/2
  IRQ12, klik ikon/menu/panel, Tab ganti app, M menu, ESC keluar.
- **Tampilan ala Linux**: boot log `[    0.000000] BloodOS kernel ...`
  + baris `[  OK  ]` hijau per subsistem, `bloodos login:` (ketik
  `root`), homescreen top-bar merah + logo ASCII + status, prompt
  `root@bloodos:~#` (berubah mengikuti cwd, mis. `root@bloodos:/bin#`).

## Cara kerja

Blood 0.0.30 belum punya target bare-metal (`x86_64-unknown-none` ditolak;
target yang ada: linux/macos/windows/wasm/ios/android). Jadi jalurnya:

1. `kernel/kernel.blood` — kernel murni Blood, `caps: []`, tanpa std OS.
   Entry `@export`: `blood_kernel_main` (banner + heap self-test),
   `blood_shell`, `blood_irq_handler`. Hardware lewat `extern service`
   Hw/Serial yang diimplementasikan shim.
2. Build staticlib linux-x64 `BLOOD_CPU=generic` (tanpa AVX), link
   freestanding `--gc-sections`: hanya fungsi runtime yang dipakai kernel
   yang ikut (termasuk `std.rt.buf_*` untuk heap types dan trap recovery
   asli lewat `longjmp`). Ujung hosted-nya (malloc/mmap/futex/pthread/
   printf/dll) disediakan `boot/alloc.c`: free-list allocator di heap
   32 MiB, sisanya fail-clean atau no-op single-thread.
3. `boot/boot.S` — satu-satunya assembly besar: header Multiboot1+2,
   identity-map 4 GiB (2 MiB pages, menjangkau framebuffer BAR), long
   mode, stack, SSE, FS base untuk TLS local-exec.
   `boot/irq.S` stub exception/IRQ ke handler Blood.
4. Detail yang pernah menggigit: `.tbss` **tidak boleh di-zero** — isinya
   nilai awal `.tdata` (deadline budget runtime mulai dari MAX; di-zero
   bikin `heap_budget_exceeded` di alokasi pertama). TP harus 64-aligned
   karena runtime pakai `movaps` di sel TLS.

## Build & run

```sh
./build.sh        # build/bloodos.elf + bloodos32.elf (container ELF32 utk QEMU -kernel)
./run.sh          # QEMU direct boot, serial ke stdout
./make-iso.sh     # build/bloodos.iso hybrid BIOS+UEFI (GRUB)
./user/build-user.sh && ./user/build-blood-hello.sh && python3 mkfs.py build/bloodfs.img bin/ etc/ bin/init=build/user/init bin/bad=build/user/bad bin/forktest=build/user/forktest bin/pipetest=build/user/pipetest bin/httpd=build/user/httpd bin/echoargs=build/user/echoargs bin/sigtest=build/user/sigtest bin/blood-hello=build/user/blood-hello etc/hello.txt=build/hello.txt
qemu-system-x86_64 -cdrom build/bloodos.iso -boot d -m 512 \
    -drive file=build/bloodfs.img,format=raw,if=none,id=hd0 \
    -device virtio-blk-pci,drive=hd0,disable-modern=on
```

UEFI di QEMU butuh OVMF via pflash (lihat `build/drive_iso.py` untuk
contoh persisnya, sekalian harness tes kirim keystroke + screendump).
Test kernel di host: `cd kernel && ~/.blood/bin/blood test .` (5 test).

## Batasan jujur saat ini

- Belum ada TCP client connect, DHCP (IP statis 10.0.2.15), DNS
  resolver userland, pipe shell `|`, append `>>`, dup2, /proc, /dev.
  Signal satu handler per proses, tanpa mask/queue/job control.
  BloodFS file contiguous, maks 32 entri, nama path maks 31 char,
  tanpa permission/timestamp/delete. Login tanpa password.
- Paging identity-map 4 GiB untuk kernel; belum higher-half.
  Framebuffer di atas 4 GiB belum tertangani. TCP maks 8 koneksi,
  RX 2 KiB/koneksi, tanpa congestion control/window scaling.
- Keyboard PS/2 + USB UHCI HID (polling, endpoint interrupt diasumsikan
  ep1, satu port). Timer PIT + PIC untuk IRQ; LAPIC untuk SMP/IPI,
  IOAPIC belum. Disk/network virtio legacy saja. AP belum menjalankan
  scheduler (idle + counter + IPI), belum per-CPU runqueue/TSS.
- Allocator free-list sederhana; `mmap` = heap, `munmap` = free.
  Thread Blood (`Tasks`) belum bisa jalan (pthread_create = EAGAIN).
  Task kernel tidak boleh alokasi heap bersamaan (runtime single-thread).
- Shim bergantung detail ABI runtime Blood 0.0.30; upgrade Blood harus
  re-verifikasi (ukuran sel TLS, simbol trap, budget deadline).
- Login screen masih visual, belum auth password sungguhan.

## Roadmap ala Linux

1. **Shell userland terpisah** + job control, pipe `|`, dup2, /proc, /dev.
2. **Syscall lebih banyak**: brk/mmap, clock, stat, getppid, COW fork,
   pembebasan frame proses saat exit.
3. **TCP client + DHCP + DNS** resolver, banyak koneksi, retransmit.
4. **Per-CPU scheduler** di AP + LAPIC timer + IOAPIC.
5. **Native UEFI stub**: aplikasi EFI sendiri tanpa GRUB, GOP langsung.
6. **Nama final + repo publik** (keputusan owner).
