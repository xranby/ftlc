# Targets

| Target | Status | Page |
|---|---|---|
| x86-64 Linux | stable; the released binary | [x64-linux](targets/x64-linux.md) |
| arm64 Linux | experimental; a released binary | [a64-linux](targets/a64-linux.md) |
| macOS (Apple silicon) | experimental; a released binary | [a64-macos](targets/a64-macos.md) |
| Windows (x64) | experimental; a released binary | [x64-windows](targets/x64-windows.md) |
| WebAssembly (WASI) | experimental; built from `src/` | [wasm](targets/wasm.md) |

Each target is its own compiler binary; there is no `-target` option. "Experimental" means it passes FTLC's tests
but has had little real use: please [report bugs](https://rysana.com/ftlc/issues). WebAssembly:
[build from source](build.md).

## arm64 without LSE (Raspberry Pi 3 and 4)

The arm64 target uses ARMv8.1's LSE atomics, which Cortex-A53 and A72 do not have -- a Raspberry Pi 3 or 4,
among others. `-DFTL_A64_NO_LSE` builds the load-exclusive/store-exclusive loops every ARMv8 can run instead,
and drops the startup check that refuses such a CPU:

```sh
defines="-DFTL_ARCH_A64 -DFTL_OS_LINUX -DFTL_A64_NO_LSE"; gen=build/gen/a64-linux
build/mkembed src $gen a64-linux
build/stage2 -std=c++23 -O3 $defines -Isrc -I$gen src/tools/mkimage.cpp -o build/mkimage-a64-nolse
build/mkimage-a64-nolse $gen/libimage.bin $gen/libimage_embed.cpp
build/stage2 $flags $defines -Isrc -I$gen src/unity.cpp -static -o build/cross-a64-nolse
build/cross-a64-nolse $flags $defines -fsigned-char -Isrc -I$gen src/unity.cpp -o build/a64-nolse/ftlc
```

The compiler and the programs it builds are both free of LSE, so neither needs ARMv8.1. A 16-byte atomic
compare-exchange is the one thing it cannot compile -- there is no `CASP` to fall back from -- and asking for
one is an error rather than wrong code. Atomics cost a retry loop instead of one instruction, which is why
this is not the default.
