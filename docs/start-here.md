# Start here

## Install

```sh
curl -fsSL https://ftlc.sh | bash
```

If the script prints an `export PATH=...` line, add it to `~/.bashrc` or `~/.zshrc`.

## First compile

```
$ cat hello.c
#include <stdio.h>
int main(void) { printf("hello\n"); }
$ ftlc hello.c
$ ./a.out
hello
```

C++ is the same: `ftlc -o app main.cpp util.cpp`.

## Run a file directly

```sh
ftlc run prog.c arg1 arg2
```

This compiles and runs it; an unchanged file is not compiled again. A file whose first line is
`#!/usr/bin/env -S ftlc run` runs as a script.

## Four things to know

- `ftlc` optimizes by default (as `-O3`). Use `-O0` (or `-g` alone) for a debug build.
- The output has FTLC's C and C++ libraries built in, and is a static executable unless it loads a shared
  library (`-lm` and `-lpthread` need nothing; `-lSDL2` loads one, see [shared libraries](shared-libraries.md)).
  Compiling a dependency from its sources on the same command line is the other way, and the faster one.
- On x86-64 the programs it builds target Haswell (2013) by default: add `-march=x86-64` to run them on any
  x86-64 CPU.
- FTLC can be extended: a [plugin](plugins.md) turns a data file, a query or a small language into C++ while
  your program builds. Worth knowing before you pick libraries.

## Next

- [Command line](command-line.md)
- [How FTLC differs from GCC and Clang](differences.md): read before porting a project.
- [Shared libraries](shared-libraries.md): loading one instead of compiling it
- [Diagnostics, warnings and fixes](diagnostics.md)
- [Library additions](library.md): FTLC's own headers and names, beyond the standard.
- [Targets](targets.md), [plugins](plugins.md), [install, upgrade, remove](install.md), [build from source](build.md)
- [For coding agents](agents.md), [changes](changes.md)
