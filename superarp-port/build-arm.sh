#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${OLD_SYSROOT:?Set OLD_SYSROOT to extracted Debian wheezy armel libc6}"
CXX=arm-linux-gnueabi-g++
flags=(-march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp -std=c++17 -O3 -fPIC -fvisibility=hidden -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -ffp-contract=off -Iinclude -Impc -fno-threadsafe-statics)
arm-linux-gnueabi-gcc -march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp -std=gnu11 -O3 -fPIC -fvisibility=hidden -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -Impc -c src/dsp/superarp.c -o superarp.o
"$CXX" "${flags[@]}" -c SuperArp_clap.cpp -o adapter.o
libc=$(find "$OLD_SYSROOT" -type f -name 'libc-2.13.so' -print -quit)
libm=$(find "$OLD_SYSROOT" -type f -name 'libm-2.13.so' -print -quit)
loader=$(find "$OLD_SYSROOT" -type f -name 'ld-2.13.so' -print -quit)
test -n "$libc" && test -n "$libm" && test -n "$loader"
"$CXX" -march=armv7-a -mfpu=neon -mfloat-abi=softfp -shared -nostdlib -o SuperArp.clap adapter.o superarp.o -Wl,--gc-sections,--version-script=exports.map,--no-undefined -Wl,--as-needed -Wl,-rpath-link,"$(dirname "$libc")" "$libm" "$libc" "$loader" -lgcc
sh check-plugin.sh SuperArp.clap --unit
