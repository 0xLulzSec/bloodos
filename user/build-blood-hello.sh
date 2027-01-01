#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
BLOOD="${BLOOD:-$HOME/.blood/toolchains/v0.0.30/blood}"
mkdir -p build/user
(cd user/blood-hello && BLOOD_CPU=generic "$BLOOD" build hello.main \
    --emit staticlib -o ../../build/libhello.a)
CFLAGS="-ffreestanding -fno-stack-protector -fno-pic -mno-red-zone -O2"
clang $CFLAGS -c user/blood_shim.c -o build/blood_shim.o
clang $CFLAGS -c boot/alloc.c -o build/user_alloc.o
clang $CFLAGS -c boot/setjmp.S -o build/user_setjmp.o
echo "" > build/user_traps.S
for attempt in 1 2 3 4 5 6; do
    clang $CFLAGS -c build/user_traps.S -o build/user_traps.o
    if ld.lld -T user/blood-user.ld --gc-sections -o build/user/blood-hello \
        build/blood_shim.o build/user_alloc.o build/user_setjmp.o \
        build/user_traps.o build/libhello.a 2>build/user_link.log; then
        break
    fi
    added=0
    while read -r sym; do
        case "$sym" in
            __blood_trap_*)
                echo ".globl $sym" >> build/user_traps.S
                echo "$sym: jmp user_trap_halt" >> build/user_traps.S
                added=1 ;;
            .fn_*|.site_*|.blame_*)
                echo ".section .rodata" >> build/user_traps.S
                echo ".globl $sym" >> build/user_traps.S
                echo "$sym: .byte 0" >> build/user_traps.S
                echo ".section .text" >> build/user_traps.S
                added=1 ;;
        esac
    done < <(grep -oE 'undefined symbol: [^ ]+' build/user_link.log | awk '{print $3}' | sort -u)
    if [ "$added" = 0 ]; then
        cat build/user_link.log >&2
        exit 1
    fi
done
echo "built build/user/blood-hello ($(stat -c%s build/user/blood-hello) bytes)"
