# Shared libraries

FTLC compiles a program and its dependencies from source, together, which is where its speed and its
whole-program optimization come from. A shared library is the exception: its code is already built, so FTLC
loads it instead of compiling it, and the system's loader binds the calls at startup.

Reach for it when a library's sources are not an option — a system library like SDL2, or a driver interface
like `libGLESv2` that *is* the system. When sources are an option, prefer them: nothing in a loaded library is
inlined, `-flto` does not reach across the call, and startup gets slower (see [cost](#cost) below).

## Naming one

Either name the library on the command line and let a call that nothing else defines bind to it:

```sh
ftlc -o app app.c -lSDL2 -lGLESv2
```

```c
extern const char* SDL_GetPlatform(void);   // an ordinary declaration is enough
```

Or say so on the declaration, which needs no `-l` and names the library as the loader will see it:

```c
__attribute__((import_module("libSDL2-2.0.so.0"), import_name("SDL_Init")))
int SDL_Init(unsigned flags);
```

`[[clang::import_module("...")]]` spells the same thing. In C++ the declaration needs `extern "C"`, as it
would with any other compiler. The attributes are the only way to bind a name that differs from the one in
the source, and the same two work for a macOS dylib and a Windows DLL.

`-lm`, `-lpthread`, `-lstdc++`, `-latomic` and the rest of FTLC's own library are ignored rather than loaded:
FTLC has them built in. Any other `-lname` is looked for as `libname.a` of FTLC's own objects first, and then
as `libname.so` to load, in the `-L` directories before `/usr/lib/<triple>`, `/lib/<triple>`,
`/usr/local/lib`, `/usr/lib64`, `/usr/lib` and `/lib`. An archive that holds someone else's objects is passed
over for a shared library of the same name further along, and so is a library built for another architecture,
which is what cross-compiling against a sysroot turns up. Finding neither is an error that says so, and
compiling the library's sources is the answer to it.

Only a call left undefined is bound this way, so a definition in the program always wins over the library's,
and FTLC does not say that it did.

## What changes in the output

An executable that imports nothing is static, as before, laid out byte for byte the same. One that imports is
dynamic: an interpreter, a `DT_NEEDED` per library, and a procedure linkage table whose entries the loader
fills before `main`, since FTLC asks for `BIND_NOW` rather than lazy binding.

```sh
$ readelf -dW app | grep NEEDED
 0x0000000000000001 (NEEDED)  Shared library: [libSDL2-2.0.so.0]
 0x0000000000000001 (NEEDED)  Shared library: [libGLESv2.so.2]
```

Threads, whether from `std::thread`, `pthread_create` or `thrd_create`, are started by the system's C library in
such a program, so that imported functions work on them too. This needs its `pthread_create`: with a glibc older
than 2.34 that is in `libpthread.so.0`, and unless a library of the program loads that, starting a thread fails.

The library has to be installed where the loader finds it, on the machine that runs the program — the
executable is no longer self-contained.

## Limits

- Linux on x86-64 and arm64. macOS dylibs and Windows DLLs have always worked through the same attributes.
- **A callback has to be named in the call**, as in `glDebugMessageCallback(on_message, nullptr)`, and take and
  return only numbers and pointers. A function pointer of FTLC's is otherwise a number, not an address, so a library
  crashes when it calls one that came out of a variable, was put in a struct or was cast to `void*` first; that is not
  diagnosed. A null pointer, or an address that came from the library itself, is fine.
- **A callback on a thread the library started** must not use thread-locals, allocate or print: FTLC's library does not
  know about that thread. On a thread the program started, anything goes.
- **Structs by value work on arm64 only.** There a call that passes or returns one goes through an adapter to the
  system's convention. On x86-64 it is an error, except for a result of more than 16 bytes. On both, a C++ class
  with a copy constructor or destructor of its own, `__int128` and vector types are errors.
- **No variadic calls**, such as `SDL_Log`.
- **Not with `-pie`.** A program that imports is linked at a fixed address; asking for both is an error.
- **Symbol versioning is not honoured.** A version suffix in the library's dynamic symbol table is dropped and
  the import binds to whichever version the library marks default. That is what a caller usually wants and is
  wrong for one that wants an older version of a symbol.
- **`export_name` does nothing on Linux.** A Linux executable exports no dynamic symbols, so a library cannot
  call back into it by name. The attribute works on macOS, Windows and WASI.
- **FTLC's own `dlopen` returns null.** A dynamic executable can import the host's and use that:

  ```c
  __attribute__((import_module("libc.so.6"), import_name("dlopen"))) void* host_dlopen(const char*, int);
  ```

## Cost

Loading is what dynamic linking charges for, and it is not small. Startup of a program that does nothing,
measured over 200 runs:

| what it loads | startup | objects | syscalls |
| --- | --- | --- | --- |
| nothing — static, no interpreter | 0.5 ms | 0 | 2 |
| `libc.so.6` | 1.5 ms | 2 | 29 |
| `libSDL2` and its dependencies | 6.0 ms | 43 | 418 |

Most of that is opening and mapping the dependency chain and running its initializers, not resolving symbols,
so it grows with the number of libraries rather than the number of calls. Importing from one library you need
is cheap; pulling in a chain of 40 is not.

If the library is only sometimes needed, importing the host's `dlopen` and loading it on demand moves the cost
to the first use and skips it entirely on the runs that never get there. If it is always needed, that buys
nothing — the same work happens either way.
