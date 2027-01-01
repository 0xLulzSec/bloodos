#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p ../build/user
for prog in init bad forktest pipetest httpd echoargs sigtest sh ls cat echo wget memtest systest tcptest sleep devtest threadtest; do
    clang -ffreestanding -fno-stack-protector -fno-pic -mno-red-zone -O2 \
        -nostdlib -static -Wl,--build-id=none -Wl,-Ttext=0x400000 -Wl,--oformat=elf64-x86-64 \
        -o ../build/user/$prog $prog.c
    echo "built build/user/$prog ($(stat -c%s ../build/user/$prog) bytes)"
done
