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

// Set while linking, for the lowering pass to bind calls nothing else defines.
inline Vec<SharedLib> linked_shared_libs;

const SharedLib* shared_lib_defining(StringView name);

}  // namespace Ftl
