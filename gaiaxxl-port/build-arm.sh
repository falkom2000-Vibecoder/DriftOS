#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${OLD_SYSROOT:?Set OLD_SYSROOT to extracted Debian wheezy armel libc6}"
CC=arm-linux-gnueabi-gcc
flags=(-march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp -std=gnu11 -O2 -fPIC -fvisibility=hidden -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -ffp-contract=off -Iinclude -Isrc)
sources=(gaia_clap.c src/{synth,osc,fx,arp,patches,random}.c src/korg/{wavetable_lut,waves-a,waves-b,waves-c}.c)
objs=()
for f in "${sources[@]}"; do o="${f//\//_}.o"; "$CC" "${flags[@]}" -c "$f" -o "$o"; objs+=("$o"); done
libc=$(find "$OLD_SYSROOT" -type f -name 'libc-2.13.so' -print -quit)
libm=$(find "$OLD_SYSROOT" -type f -name 'libm-2.13.so' -print -quit)
loader=$(find "$OLD_SYSROOT" -type f -name 'ld-2.13.so' -print -quit)
test -n "$libc" && test -n "$libm" && test -n "$loader"
"$CC" -march=armv7-a -mfpu=neon -mfloat-abi=softfp -shared -nostdlib -o GAIAXXL.clap "${objs[@]}" -Wl,--gc-sections,--version-script=exports.map,--no-undefined -Wl,--as-needed -Wl,-rpath-link,"$(dirname "$libc")" "$libm" "$libc" "$loader" -lgcc
sh check-plugin.sh GAIAXXL.clap --unit
