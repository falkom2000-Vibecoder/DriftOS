#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${OLD_SYSROOT:?Set OLD_SYSROOT to extracted Debian wheezy armel libc6}"
CXX=arm-linux-gnueabi-g++
flags=(-march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp -std=c++14 -O2 -fPIC -fvisibility=hidden -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -ffp-contract=off -Iinclude)
"$CXX" "${flags[@]}" -c nusaw_clap.cpp -o nusaw_clap.o
"$CXX" "${flags[@]}" -c nusaw_engine.cpp -o nusaw_engine.o
libc=$(find "$OLD_SYSROOT" -type f -name 'libc-2.13.so' -print -quit)
libm=$(find "$OLD_SYSROOT" -type f -name 'libm-2.13.so' -print -quit)
loader=$(find "$OLD_SYSROOT" -type f -name 'ld-2.13.so' -print -quit)
test -n "$libc" && test -n "$libm" && test -n "$loader"
"$CXX" -march=armv7-a -mfpu=neon -mfloat-abi=softfp -shared -nostdlib -o NuSaw.clap nusaw_clap.o nusaw_engine.o -Wl,--gc-sections,--version-script=exports.map,--no-undefined -Wl,--as-needed -Wl,-rpath-link,"$(dirname "$libc")" "$libm" "$libc" "$loader" -lgcc
sh check-plugin.sh NuSaw.clap --unit
