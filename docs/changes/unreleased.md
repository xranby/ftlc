## Unreleased

- Shared libraries on Linux, x86-64 and arm64: `-lname` and the `import_module` / `import_name` attributes bind a call to
  a library the system loads at startup, so an ftlc program can call SDL2, GLESv2 and the like. An executable
  that imports nothing is unchanged. See [shared libraries](../shared-libraries.md).
- Out-of-class member definitions are in their class's scope, so the decl-specifier-seq may name a private
  member of it.
- A concept is no longer hidden by a same-name class template in an enclosing namespace.
- `struct stat64` and glibc's large-file names on Linux: `lseek64`, `openat64`, `fstatat64`,
  `sendfile64` and the rest, `mount` and `umount2`, plus `<linux/loop.h>` and `TIMER_ABSTIME`.
