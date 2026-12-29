#!/bin/sh
# Builds tinyphone.bin with the system clang and lld.
set -e
cd "$(dirname "$0")"; mkdir -p obj
T="--target=armv5te-none-eabi -ffreestanding -fno-pic"
clang $T -mthumb -Oz -Wall -Wno-misleading-indentation -fno-builtin -fno-strict-aliasing -ffunction-sections -c main.c -o obj/main.o
clang --target=armv5te-none-eabi -c start.s -o obj/start.o
ld.lld -T fw.ld --gc-sections obj/start.o obj/main.o -o obj/fw.elf
llvm-objcopy -O binary -j .text obj/fw.elf tinyphone.bin; llvm-objcopy -O binary -j .art obj/fw.elf art.bin
llvm-nm obj/fw.elf | grep -E ' __(bss|end)$'; wc -c tinyphone.bin art.bin
