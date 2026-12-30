# Changes

## Unreleased

- Shared libraries on Linux, x86-64 and arm64: `-lname` and the `import_module` / `import_name` attributes bind a call to
  a library the system loads at startup, so an ftlc program can call SDL2, GLESv2 and the like. An executable
  that imports nothing is still static. Imported functions can be called on any thread, call back
  functions of the program, on any thread and however they got the pointer, be variadic or take a `va_list`, and take and return structs by
  value. C++ functions are found too, and `std::string` and `std::vector` converted. `-pie` works. See [shared libraries](shared-libraries.md).
- `-shared` makes a shared library for Linux, x86-64 and arm64: see [making one](shared-libraries.md#making-one).
- x64-windows: a `bool`, `char` or `short` from an imported function, or for an exported one, is extended by FTLC, since
  the convention leaves the rest of the register undefined.
- Out-of-class member definitions are in their class's scope, so the decl-specifier-seq may name a private
  member of it.
- A concept is no longer hidden by a same-name class template in an enclosing namespace.
- `libftlcjit.so`: the optimizer and code generator as a library for programs that make code while they run, which give it
  instructions and get machine code in memory. See [the header](../src/jit/jit.h) and [building it](build.md#the-jit-library).
- `-fvisibility=hidden` exports only what is declared `visibility("default")`.
- `*(T**)&member = x` may write a const member, as with other compilers.
- Before `::` a class or a typedef is found though an enumerator of its name hides it.
- `-idirafter` directories are only for headers FTLC has none of its own for, so `-idirafter /usr/include` finds other
  libraries' headers.
- Programs can use the variables of shared libraries, and libraries export those declared `visibility("default")`.
- `-shared -Wl,-z,undefs` leaves undefined functions to be found when the library is loaded.
- A header read again by a second file, as its macros differ: its static functions can be template arguments, its unnamed
  classes that declare an object are one class, and what it includes counts as included.
- On x86-64, a variadic function of a library may return a struct.
- A `-pie` program that uses a shared library could crash when it exited.
- Objects keep the `-std` they were compiled with, and linking them uses the newest.
- `-E` of a file that is not C by its name, such as a template of another language, has system constants as numbers.
- A file may name a type like one of a header that only other files of the program include.
- C++ and C files together: a header's static function no longer hides the inline ones it overloads in the second file on.
- The C++ overloads of `<math.h>` and the like are there also if a header is included by a macro's name.
- A shared library with a pointer at an unaligned address, or a thread-local one that starts as an address, loads.
- `-shared -nostartfiles`: code without any startup, a few kilobytes, for JIT compilers.
- `-Wl,-rpath` for programs and libraries that load others, on Linux, and the system's `dlopen` and `dlsym` in them.
- Templates: a non-type parameter's type is looked up in the class it is in; `T* volatile*` in one; overloads told apart
  only by an `enable_if` in the result; an explicit instantiation of a member template deduces the arguments left out, and
  picks the overload; a member class template of a nested class can be defined outside; and a parameter named like a
  variable outside is still a parameter.
- A class's own types hide a value of the same name from a base.
- Before C++20, `==` does not try its operands the other way around.
- Several files at once: a header included within a class, and C++ files together with C files whose templates are
  defined in another file.
- `<utmpx.h>`, the `Elf32_` types, `struct _libc_fpstate`, `TRAP_BRKPT`, `MIN` and `MAX` of `<sys/param.h>`.
- `mount`, `umount` and `umount2`, and `<linux/loop.h>`, on Linux.
- `<netinet/ip.h>`, `<netinet/ip_icmp.h>`, `<netinet/icmp6.h>`, the source-specific multicast structs and options,
  `P_tmpdir`, `__xpg_strerror_r`, `_SC_IOV_MAX` and `BLKGETSIZE64`.

## 0.5.6 (2026-12-30)

- `std::string` (every character type) and `std::vector` members are ordinary overloaded member functions: a derived class's own overloads, `using` declarations, conversions and constraints choose as in GCC and Clang.
- Their iterators are class types, no longer pointers: `char* p = s.begin();` becomes `char* p = s.data();`, and `v.erase(v.data() + i)` becomes `v.erase(v.begin() + i)`. Rebuild objects and libraries that exchange iterators.
- `rbegin()` returns `std::reverse_iterator<iterator>` for every container (#32).
- A false or ill-formed `static_assert` condition outside a template is an error (some were skipped) (#410). A condition FTLC cannot evaluate is still only a warning, `-Wstatic-assert-unchecked`; `-Werror=static-assert-unchecked` makes it an error.
- Fewer copies when containers grow, insert and move; `std::cbrt` of the largest `long double` (#853); `wcwidth` and `wcswidth` give glibc 2.39's widths in UTF-8 locales.
- A deleted member of a class derived from `std::vector` or `std::string` is an error when called; a string built from a range of class elements converts each one.
- `-MF -` works with the build cache.
- Various bug fixes and performance improvements.

## 0.5.5 (2026-12-29)

- Many more Linux library names: the `<linux/input.h>`, netlink, capability and `<linux/hidraw.h>` definitions, the extended-attribute calls, `dup3`, `waitid`, `copy_file_range`, `setns`, `unshare`, the `*64` file functions and others. `__has_include` finds the Linux headers the library provides.
- `__builtin_clear_padding`, `__cxa_demangle`.
- `std::print` and `std::println` are declared only with `<print>`.
- A `switch` on a floating-point or pointer value is an error, as in GCC and Clang (it was a warning).
- The release has FTLC itself as a WebAssembly module (experimental): `ftlc-wasm64-wasi.wasm` and `ftlc-wasm32-wasi.wasm`.
- Various bug fixes and performance improvements.

## 0.5.4 (2026-12-29)

- `musttail` (`__attribute__((musttail))`, `[[gnu::musttail]]`, `[[clang::musttail]]`): the call is a jump when all its arguments are passed in registers, at `-O0` too on x86-64 and WebAssembly; any other `musttail` call gets a `-Wmusttail` warning that says why.
- An explicit `-O` on a command that links object files is the level of that link.
- Various bug fixes and performance improvements.

## 0.5.3 (2026-12-28)

- More Linux library names: `close_range`, `mkdirat`, `fchmodat`, `preadv`, `pwritev`, `splice`, `sendfile`, `<linux/openat2.h>` and others.
- Various bug fixes and performance improvements.

## 0.5.2 (2026-12-28)

- Various bug fixes and performance improvements.

## 0.5.1 (2026-12-28)

- Various bug fixes and performance improvements.

## 0.5.0 (2026-12-28)

- Static position-independent executables with `-pie`.
- The C++17 Bessel functions (`std::cyl_bessel_j` and the others).
- `[[likely]]` and `[[unlikely]]` on `case` labels, and `__builtin_expect` on a `switch` value, are honored.
- arm64 Linux: `ftlc` and the programs it builds run on ARMv8.0 CPUs (Raspberry Pi 3 and 4); inline assembly for hints, barriers and system registers.
- Various bug fixes and performance improvements.

## 0.4.28 (2026-12-27)

- Various bug fixes and performance improvements.

## 0.4.27 (2026-12-27)

- An executable for x64-windows.
- Various bug fixes and performance improvements.

## 0.4.26 (2026-12-26)

- Various bug fixes and performance improvements.

## 0.4.25 (2026-12-26)

- Various bug fixes and performance improvements.

## 0.4.24 (2026-12-26)

- Various bug fixes and performance improvements.

## 0.4.23 (2026-12-26)

- Executables for a64-linux and a64-macos.
- Various bug fixes and performance improvements.

## 0.4.22 (2026-12-25)

The first release.

- A C23 and C++23 compiler with its own C and C++ libraries, in one static binary.
- C23 with GNU extensions by default; C99, C11 and C17 with `-std=`. C++23; older `-std=c++` values compile as
  C++23.
- x86-64 Linux; arm64 Linux, macOS, Windows and WebAssembly (WASI) are experimental and built from source.

News and later releases: https://rysana.com/ftlc/news
