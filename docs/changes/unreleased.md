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
- `-Wl,-rpath` for programs and libraries that load others, on Linux.
- `<linux/loop.h>`, on Linux.
- `<netinet/ip.h>`, `<netinet/ip_icmp.h>`, `<netinet/icmp6.h>`, `P_tmpdir`, `__xpg_strerror_r`, `_SC_IOV_MAX` and `BLKGETSIZE64`.
