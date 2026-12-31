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

An executable that imports nothing is static, as before. One that imports is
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

## Making one

```sh
ftlc -shared -O3 -o libname.so a.c b.cpp      # also from .o files, with -Wl,-soname,libname.so.1 and -l
```

makes a library for x86-64 or arm64 Linux that any program can link with or load, whatever compiled it. It exports every
function with external linkage, or with `-fvisibility=hidden` those declared with
`__attribute__((visibility("default")))`; `#pragma GCC visibility` is not looked at yet. C++ functions of namespace scope go by their mangled
names, and one with a `std::string` or `std::vector` takes that of libstdc++. What cannot be called from outside is left out
with a `-Wexport` warning: a function with another type that only FTLC lays out so. Member functions and templates
are not exported, and variables only if declared `visibility("default")`. A program of gcc's that uses one needs `-fPIC`.

- With `-Wl,-z,undefs` it may call functions that nothing on the command line defines: the loader takes those of that name
  from what the program has loaded, and a call of one that is not there crashes.
- It has FTLC's own C and C++ runtime in it, with its own `stdout`. Its own calls of `malloc`, `free`, `strdup`,
  `getline`, `exit` and the like are the system's, so memory can be passed on and freed by others. A `FILE*` cannot be
  passed on.
- `errno`, `environ` and the locale are those of the process: `setlocale` and `nl_langinfo` ask the system's C library.
  FTLC's functions use of the locale only whether text is UTF-8, so numbers, dates and the texts of `strerror` are as in
  the C locale.
- `-Wl,-rpath,DIR` says where the loader is to look for the libraries this one needs, for a program too. `$ORIGIN` is the
  directory it is in itself.
- Constructors run as it is loaded, destructors as the program ends. It cannot be unloaded.
- With `-nostartfiles` it is only its functions: no startup, for a loader that does no more than map it, such as a JIT
  compiler's. Function pointers, `errno`, `malloc` and all else that needs a thread's state are errors then.
- Its function pointers are in a range of addresses that follows from its name. Should two libraries have the same,
  the second says so as it is loaded and the program ends; `-Wl,-soname` gives it another.

## C++ libraries

A C++ function of a library is found by its mangled name, so an ordinary declaration is enough. This covers functions
in namespaces and overloads, not member functions, operators or templates.

FTLC's `std::string`, `std::string_view` and `std::vector` are laid out differently from those of libstdc++. A function
that has one as a parameter or result, by value or by reference, is called through a bridge that converts it, and
converts back what the library may have changed. So is a callback with one. Each conversion copies. Another type that
differs, such as `std::map`, or a class that contains any of these, is an error.

## Callbacks

A function pointer can be given to a library in any way: as an argument, in a struct such as `SDL_AudioSpec`, or cast to
`void*`. The library can call it on any thread, also on one it started itself; thread-locals of that thread are
destroyed when it ends.

In a program that loads a library and takes the address of a function, a function pointer is the address of a small stub
that FTLC makes at startup, from `0x10000` up, and that leads to an entry with the system's calling convention. If the
system does not allow memory there (`vm.mmap_min_addr` is above 65536), the program says so and exits. Such a
program also counts as having threads from the start, so its `malloc` and `stdio` take locks.

A callback can be variadic or take a `va_list`. In a program that loads a library, a `va_list` may be one of the system's,
which `va_arg` tells apart; that makes `va_arg` slower there.

`errno` is the C library's in such a program, so it can be read after a call to a library.

The library has to be installed where the loader finds it, on the machine that runs the program — the
executable is no longer self-contained.

## Limits

- Linux on x86-64 and arm64. macOS dylibs and Windows DLLs have always worked through the same attributes.
- **Some types cannot be passed by value**, to a library or by it to a callback: a class with virtual functions or
  bases, a vector register of more than 16 bytes and, on x86-64, a struct in memory aligned to more than 16. In a call
  that is an error. Other structs, `__int128`, vector registers and classes with a copy constructor or destructor are
  passed by the system's convention.
- **A callback cannot have a type from that list.** If a library calls one that has, the program stops with an illegal
  instruction.
- **`va_arg` cannot read a struct** that a library passed among variable arguments: the program says so and stops. Numbers,
  pointers, `long double` and `__int128` work. More than 1023 words of arguments on the stack are not supported.
- **An exception cannot leave a callback:** the library's code in between would not see it. The program ends as for one
  that is not caught.
- **The address of a library's variable** cannot be in the initializer of a global one. Otherwise `extern` variables of
  libraries can be used like any other, but for thread-local ones.
- **A variadic function** of a library can be called by name or through a pointer that came from the library, with numbers
  and pointers for its variable arguments. A `va_list` can be passed to either.
- **Symbol versioning is not honoured.** A version suffix in the library's dynamic symbol table is dropped and
  the import binds to whichever version the library marks default. That is what a caller usually wants and is
  wrong for one that wants an older version of a symbol.
- **`export_name` does nothing on Linux.** An executable exports no dynamic symbols, so a library cannot call back into it
  by name. The attribute works on macOS, Windows and WASI.
- **A struct cannot be passed by value through a function pointer that came from a library**, such as from `dlsym`. That is
  not diagnosed. Calling the function by name works.
- **`dlopen` needs a program that loads a library already, or `-fdlopen`.** In the first, and in a shared library, `dlopen`,
  `dlsym`, `dladdr` and the others are the system's, and all above holds for what they open. For a program that loads none
  see [the next chapter](#opening-one-at-run-time-with--fdlopen); with both, `-fdlopen` changes nothing. In any other
  program `dlopen` returns null.
- **Thread and signal functions from `dlsym` are the system's**, and do not know FTLC's `pthread_t`, attributes or signal
  handlers. `sigaction`, `pthread_setname_np`, `pthread_getname_np`, `pthread_getcpuclockid` and
  `pthread_condattr_setclock` are FTLC's there too.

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

If the library is only sometimes needed, loading it on demand with `dlopen` moves the cost
to the first use and skips it entirely on the runs that never get there. If it is always needed, that buys
nothing — the same work happens either way.

## Opening one at run time with -fdlopen

This is another way to start than the one above, for a program that names no library when it is linked. It is experimental.

A program can open a shared library with `dlopen` and call its functions: a graphics driver, BLAS, a plugin, a library
that exists only as a binary. `<dlfcn.h>` has `dlopen`, `dlsym`, `dlclose`, `dlerror` and `dladdr` on every target.

    void* lib = dlopen("libopenblas.so.0", RTLD_NOW);
    auto ddot = (double (*)(int, const double*, int, const double*, int))dlsym(lib, "cblas_ddot");

| | Flag | How it works |
|---|---|---|
| Linux (x86-64, arm64) | `-fdlopen` | The program starts through glibc's loader and needs glibc, not musl (Alpine) |
| macOS | none | `dlopen` is the system's; a framework is opened by its path (`/System/Library/Frameworks/Accelerate.framework/Accelerate`) |
| Windows | none | `LoadLibraryExW` and `GetProcAddress`; `RTLD_DEFAULT` searches the modules that are loaded |
| WebAssembly | none | No loading: `dlopen` returns null and `dlerror` says why |

This is new and experimental. It has not been extensively tested across many machines.

Without `-fdlopen` a Linux program stays static, `dlopen` returns null and `dlerror` says why. `-ldl` alone changes
nothing. Give the flag when compiling or when linking; `-fno-dlopen` at the link turns it off. With it, `-pie` and
`-static` have no effect (the compiler warns): the program is a dynamic executable at a fixed address.

### What a call can pass

Numbers and pointers: up to 8 floating-point arguments and up to 15 others on Linux and macOS, any number on Windows.
`printf`-style functions (`curl_easy_setopt`) work too; on macOS they take up to 7 arguments after the fixed ones. On
macOS, arguments after the eighth integer must each fall on an 8-byte boundary, as they do in `cblas_dgemm`.

A call to a loaded function that takes or returns a struct or union by value (`div`, `ldiv`), `__int128`,
`long double` (except on macOS) or a reference result ends the program with a message.

### Callbacks

A library can call the program's functions, also from threads of its own. A function pointer of FTLC's holds a small
number, not an address; an argument whose type is a function pointer is converted on its way to the library:

    qsort_of_the_library(v, n, sizeof *v, compare);

Where the type does not show it, in a struct or as a `void*`, convert it with `__builtin_ftl_callback`:

    info.pfnUserCallback = __builtin_ftl_callback(on_message);
    act.sa_sigaction = __builtin_ftl_callback(on_signal);  // a struct sigaction given to the library's sigaction
    register_handler((void*)__builtin_ftl_callback(on_event));

A table of function pointers that a library fills in or reads is the same case. A program that embeds SQLite and
loads a stock extension wraps the entries the extension calls, for example
`api.create_function = __builtin_ftl_callback(my_create_function);`: without that, the extension's first call through
the table ends the program as described next.

Without it the library jumps to the small number and the program ends with SIGSEGV. On Linux it first prints

    ftlc: a library called the program through a function pointer FTLC did not convert for it (one in a struct, such as sa_sigaction): pass it through __builtin_ftl_callback

unless the program has a SIGSEGV handler of its own.

A callback takes and returns what a call can. It cannot be variadic, and an exception that leaves it ends the program.
If the library hands the pointer back, it is an address: it can be called, but does not compare equal to the
function. `thread_local` objects work in it, also on a thread that the library made: their destructors run when it
ends.

### Two C libraries in one process

The library sees the system's C library, the program FTLC's. Each keeps its own state:

- **Memory goes back to the side that gave it.** A string from the library's `strdup` is freed with the library's
  `free`, found with `dlsym`; FTLC's `free` ignores it (a leak), and glibc's `free` of FTLC's memory ends the program.

      char* (*lib_strdup)(const char*) = dlsym(RTLD_DEFAULT, "strdup");
      void (*lib_free)(void*) = dlsym(RTLD_DEFAULT, "free");
      char* s = lib_strdup("x");
      lib_free(s);

- A `FILE*` cannot cross: the program's `stdout` given to the library's `fprintf` crashes it.
- `dlsym(RTLD_DEFAULT, "printf")` (or `"malloc"`) finds the system's, not FTLC's: that `printf` writes through its own
  `stdout` buffer, so its output can come out of order with the program's.
- `errno`, the locale (`setlocale`) and the environment are separate: the program's `setenv` is not seen by the
  library's `getenv`, nor by a process that the library starts.
- Library destructors and `atexit` handlers run at exit.

### Linux

- `LD_LIBRARY_PATH`, `LD_PRELOAD` and the other loader variables act as for any glibc program: a preloaded library
  can replace the functions the program reaches through glibc, `dlopen` and `exit` included.
- A `-fdlopen` program is less hardened than a static one: it is not a PIE, has no read-only relocations (RELRO), and
  keeps glibc's addresses in memory at fixed places.
- At exit the program's `atexit` handlers and static destructors run as one block: a library's handler registered
  after start-up runs before all of them, and library destructors run after.
- A thread given its own stack (`pthread_attr_setstack`) needs room there for the program's `thread_local` data.
- `-fprofile-generate` writes no profile from a `-fdlopen` program.
- glibc only: on musl systems the program does not start.

### Windows

- Names are DLL names (`"zlib1.dll"`, `"user32.dll"`), not `libfoo.so`.
- A name without a slash or backslash is looked for in the program's directory, System32 and the directories added
  with `AddDllDirectory`; not in the current directory or `PATH`. To load from elsewhere give a path:
  `dlopen("./foo.dll", ...)` or a full path.
- `dlopen(NULL)` gives the program's own module, so `dlsym` on it finds only the program's exports. `RTLD_NEXT` acts
  as `RTLD_DEFAULT`, and `dladdr` gives the file and base but no symbol name.
- `long` is 64 bits in an FTLC program on Windows and 32 bits in a native DLL: declare a DLL's `long` parameters and
  results as `int` (or `int32_t`) on the FTLC side.
- Windows 7 or later (Windows 7 with update KB2533623, for the search order above).

### Limits

- C functions only: no C++ classes, and no exception crosses the border.
- Libraries that expect symbols from the program (`-rdynamic`: a Lua C module in a program with Lua built in) do not
  load.
- On macOS and Windows FTLC does not link shared libraries by `-lfoo`, and it writes none (`-shared`).
