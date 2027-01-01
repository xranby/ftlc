// MIT License, see LICENSE
// Java: __import("Main.java") compiles a Java program ahead of time. The plugin reads the source of the program and of what
// it uses of OpenJDK's library (from the directories in FTLC_JAVA_PATH), finds what main reaches, and writes that as C++.
#include "compile.h"
#include "plugin/plugin.h"

namespace {

void provide(const Ftl::Plugin::FileIn& in, Ftl::Plugin::Out& out) {
    const char* more = getenv("FTLC_JAVA_PATH");
#if defined(FTL_ARCH_A64)
    constexpr bool arm64 = true;
#else
    constexpr bool arm64 = false;
#endif
    JavaAot::Result r = JavaAot::compile(std::string(in.path), std::string(in.bytes), more ? more : "", arm64);
    for (const std::string& f : r.read)
        if (f != in.path) out.reads.push_back(f);
    if (r.problems.empty()) return out.code(r.code, 0);
    for (const JavaAot::Problem& p : r.problems)
        if (p.file == in.path) in.error(unsigned(p.pos), p.text, unsigned(p.len));
        else in.error(0, p.file + ":" + std::to_string(p.line) + ": " + p.text);
}

}

FTLC_PLUGIN({.name = "java", .providers = {".java"}, .provide = provide,
             .support_headers = {"csetjmp", "cstdint", "cstdio", "cstdlib", "cstring", "cwctype", "cwchar", "algorithm", "charconv", "clocale", "string", "sys/mman.h", "fcntl.h", "time.h", "unistd.h"}});
