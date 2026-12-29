## Unreleased

- Shared libraries on Linux, x86-64 and arm64: `-lname` and the `import_module` / `import_name` attributes bind a call to
  a library the system loads at startup, so an ftlc program can call SDL2, GLESv2 and the like. An executable
  that imports nothing is still static. Imported functions can be called on any thread, call back
  functions of the program, on any thread and however they got the pointer, be variadic or take a `va_list`, and take and return structs by
  value. C++ functions are found too, and `std::string` and `std::vector` converted. `-pie` works. See [shared libraries](../shared-libraries.md).
- `-shared` makes a shared library for Linux, x86-64 and arm64: see [making one](../shared-libraries.md#making-one).
- x64-windows: a `bool`, `char` or `short` from an imported function, or for an exported one, is extended by FTLC, since
  the convention leaves the rest of the register undefined.
- Out-of-class member definitions are in their class's scope, so the decl-specifier-seq may name a private
  member of it.
- A concept is no longer hidden by a same-name class template in an enclosing namespace.
- `libftlcjit.so`: the optimizer and code generator as a library for programs that make code while they run, which give it
  instructions and get machine code in memory. See [the header](../../src/jit/jit.h) and [building it](../build.md#the-jit-library).
- `-fvisibility=hidden` exports only what is declared `visibility("default")`.
- `*(T**)&member = x` may write a const member, as with other compilers.
- Before `::` a class or a typedef is found though an enumerator of its name hides it.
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
- `<linux/loop.h>`, on Linux.
- `<netinet/ip.h>`, `<netinet/ip_icmp.h>`, `<netinet/icmp6.h>`, `P_tmpdir`, `__xpg_strerror_r`, `_SC_IOV_MAX` and `BLKGETSIZE64`.
