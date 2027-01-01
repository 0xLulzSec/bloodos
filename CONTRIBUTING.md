# Contributing to BloodOS

BloodOS is open to contributors. Issues, bug reports, documentation,
design, tests, drivers, GUI apps, and kernel work are welcome.

## Quick start

1. Fork https://github.com/0xLulzSec/bloodos
2. Clone your fork and create a branch.
3. Build and test:
   ```sh
   ./build.sh
   ./make-iso.sh
   ./make-efi.sh
   cd kernel && ~/.blood/toolchains/v0.0.30/blood test .
   ```
4. Boot in QEMU with `./run.sh` or the ISO.
5. Open a pull request describing what changed and how you tested it.

## Good first contributions

- GUI apps: monitor, settings, launcher, shutdown screen
- Files: keyboard navigation, /proc and /dev entries, back button
- Login: real password authentication
- Drivers: AHCI, NVMe, xHCI, physical Ethernet, USB mouse
- BloodFS: permissions, timestamps, delete, journaling
- Docs, screenshots, translations, tests

## Rules

- Keep the kernel in Blood Lang where practical.
- No fake claims: report only what you verified in QEMU or hardware.
- Keep the droplet-slash logo identical everywhere.
- Blood Lang version tracks the latest GitHub release.
- By contributing, you agree your work is licensed under GPL-3.0.
