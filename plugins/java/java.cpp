// MIT License, see LICENSE
// Java: __import("Main.java") compiles a Java program ahead of time. The plugin reads the source of the program and of what
// it uses of OpenJDK's library (from the directories in FTLC_JAVA_PATH), finds what main reaches, and writes that as C++.
#include "compile.h"
#include "plugin/plugin.h"

namespace {

void provide(const Ftl::Plugin::FileIn& in, Ftl::Plugin::Out& out) {
    const char *more = getenv("FTLC_JAVA_PATH"), *lib = getenv("FTLC_JAVA_LIBRARY"), *natives = getenv("FTLC_JAVA_NATIVE");
#if defined(FTL_ARCH_A64)
    constexpr const char* arch = "arm64";
#elif defined(FTL_ARCH_WASM32) || defined(FTL_ARCH_WASM64)
    constexpr const char* arch = "wasm";
#else
    constexpr const char* arch = "x64";
#endif
    std::string path = more ? more : "";
    if (const char* home = getenv("JAVA_HOME"); home && !more)  // the library as a JDK has it
        if (std::string f = std::string(home) + "/jmods/java.base.jmod"; std::ifstream(f)) path = f;
    JavaAot::Result r = JavaAot::compile(std::string(in.path), std::string(in.bytes), path, lib ? lib : "", natives ? natives : "", arch);
    for (const std::string& f : r.read)
        if (f != in.path) out.reads.push_back(f);
    if (getenv("FTLC_JAVA_SKIPPED"))
        for (const std::string& s : r.skips) std::fprintf(stderr, "java: skipped %s\n", s.c_str());
    if (r.problems.empty()) {
        const size_t at = r.code.find("#RESOURCES#");
        if (at == std::string::npos) return out.code(r.code, 0);
        std::string head = r.code.substr(0, at);
        for (const auto& [name, bytes] : r.resources) {
            out.code(head + "{", 0), out.string(name, 0), out.code(",", 0), out.string(bytes, 0);
            head = "," + std::to_string(bytes.size()) + "},";
        }
        return out.code(head + r.code.substr(at + 11), 0);
    }
    for (const JavaAot::Problem& p : r.problems)
        if (p.file == in.path) in.error(unsigned(p.pos), p.text, unsigned(p.len));
        else in.error(0, p.file + ":" + std::to_string(p.line) + ": " + p.text);
}

}

FTLC_PLUGIN({.name = "java", .providers = {".java", ".class", ".jar", ".javamodule"}, .provide = provide,
             .support_headers = {"csetjmp", "cstdarg", "cstdint", "cstdio", "cstdlib", "cstring", "cwctype", "cwchar", "algorithm", "charconv", "clocale", "string", "sys/mman.h", "dirent.h", "fcntl.h", "pthread.h", "signal.h", "sys/stat.h", "sys/wait.h", "time.h", "unistd.h", "unordered_map"}});
