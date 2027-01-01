// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
#pragma once

#include "support/common.h"

namespace Ftl {

struct SharedLib {
    String soname;
    StringSet symbols;
};

// Parses an ET_DYN ELF image: its DT_SONAME and the symbols it defines. False if it is not one.
bool read_shared_library(const char* path, StringView image, SharedLib& out);

// Set when writing a shared library, and what it is called to the loader.
inline bool shared_output = false;
// Set for one without anything of its own to start: just functions, for a loader that only maps it.
inline bool shared_bare = false;
// Set to export only what is declared visibility("default").
inline bool hidden_visibility = false;
inline bool export_stack_pointer = false;  // WebAssembly: a host may run several stacks
// Set by -z undefs: a function of a shared library that nothing defines is whatever is loaded by that name, or null.
inline bool allow_undefined = false;
inline String shared_soname;
// Where the loader is to look for the libraries: before LD_LIBRARY_PATH, or after.
inline String library_run_path;
inline bool run_path_first = false;
// Where function pointers' stubs go, see Program::first_fn_id. Each library has a range of its own, as they are fixed when
// it is made: 1 MiB below 256 GiB, by the name, which any address space has room for.
inline i64 first_fn_stub = 0x10000;
inline void set_shared_output(StringView soname) {
    shared_output = true, shared_soname = String(soname);
    first_fn_stub = (i64{1} << 33) + i64(fnv1a(soname) % 245760) * (i64{1} << 20);
}

// Set while linking, for the lowering pass to bind calls nothing else defines.
inline Vec<SharedLib> linked_shared_libs;

const SharedLib* shared_lib_defining(StringView name);

}  // namespace Ftl
