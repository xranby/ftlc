# Plugins

A plugin adds to the language. It runs inside the compiler while your program builds: it reads a data file,
a SQL schema or a pattern and turns it into C++ that the compiler checks against your types. Its errors are
FTLC errors, at the line and column of the file they are about. It costs nothing at run time.

Use one where a program would otherwise parse, interpret or look something up at run time: the work moves into
the build, and what is left goes through the same optimizer as the rest of your code. A plugin can add a literal
(``re`[a-z]+` ``), load a file as typed constants (`__load("config.toml")`), import a file as code
(`__import("schema.sql")`) or act on an attribute (`[[soa::layout]]`).

The `ftlc` you install has no plugins. The seven directories under `plugins/` provide nine plugins
(json, csv, toml, sql, re, si, soa, layout and java). Plugins are experimental: how they are written may change between releases.

## Build a compiler with plugins

With an installed `ftlc`:

```sh
sh plugins/build.sh
```

It writes `ftlc-plugins` in the top directory of this repository and lists the plugins in it. `ftlc-plugins`
is used like `ftlc`, and is as fast. The first run builds it twice: the first build records the precompiled
runtime code that the second one carries, as in [build from source](build.md). Set `FTLC` to build with an
`ftlc` that is not on the `PATH`.

`plugins/ftlc_plugins.inc` lists the plugins to build in. The script writes it with all nine (json, csv,
toml, sql, re, si, soa, layout, java) when it is missing: leave some out, or add your own, and run the script again.

## data: JSON, CSV and TOML

`__load("file")` fills a variable from a data file while compiling. The file is found like `#include "file"`
and checked against the variable's type. The result is constant data, usable in `constexpr` code.

```cpp
struct Limits { int max_items; };
struct Config { std::string_view name; int port; Limits limits; };
constexpr Config config = __load("example.toml");
static_assert(config.port == 8080);
```

Keys fill fields of the same name; a key without a field of that name is an error. Arrays fill `T[]`,
`std::array` or `std::span`; a missing key or `null` fills a `std::optional`; `auto` takes the type from the
file. In a header, write `inline constexpr`, or each `.cpp` file gets its own copy. JSON follows RFC 8259 strictly, CSV RFC 4180 (a first row of field names is a
header; lines end with LF or CRLF; blank lines are skipped), TOML 1.0. Run the example:
`./ftlc-plugins plugins/data/example.cpp -o example && ./example`

## sql: tables as structs

`__import("schema.sql")` turns each `CREATE TABLE` into a struct with one field per column, typed by SQLite's
rules: `INTEGER` is `long long`, `TEXT` is `std::string`, `REAL` is `double`, `BLOB` is
`std::vector<unsigned char>`. Some types go by their name instead: `BOOLEAN` is `bool`; `DATE`, `DATETIME`,
`TIMESTAMP`, `JSON` and `UUID` are `std::string`; `NUMERIC` and `DECIMAL` are `double`. A column that can be NULL
is a `std::optional`; a primary key counts as NOT NULL. `sql_create` holds the statement. The structs are plain
data; the plugin does not connect to a database.

```cpp
__import("example.sql");  // CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT NOT NULL, email TEXT);
users u{1, "Ada", std::nullopt};
```

The output of `sqlite3`'s `.schema` and `.dump` can be imported as it is: views, triggers, indexes, other
statements and SQLite's own `sqlite_` tables are skipped. Run the example:
`./ftlc-plugins plugins/sql/example.cpp -o example && ./example`

## regex: patterns compiled while building

``re`pattern` `` becomes a matcher at compile time, and a bad pattern is a build error. The syntax is
ECMAScript's, on bytes, without backreferences, lookaround or `\b`. One search takes time linear in the
text. `find_all` and `count` run one search per match, so a pattern such as `a.*b|a` can take time that grows
with the square of a long line.

```cpp
bool ok = re`\d+(\.\d+)?`.match("3.14");
for (re::Found f : re`[a-z]+`.find_all(text)) n += f.text.size();  // also search, count, match_groups
```

Run the example: `./ftlc-plugins plugins/regex/example.cpp -o example && ./example`

## si: units in the type

``si`9.81 m/s^2` `` is a quantity: a `double` in SI base units whose type holds the unit, so adding meters to
seconds or passing a speed where a length is expected is a build error. `*` and `/` combine units
(`si::Length / si::Time` is `si::Velocity`); a quantity without units, such as meters over meters, is a plain
`double`. ``${x}`` puts a value in: ``si`${grams} g` ``. A literal without a number is one of its unit, which
`in` converts to.

```cpp
si::Velocity v = si`${km} km` / si`2 h`;
double kmh = v.in(si`km/h`);
auto bad = si`3 km` + si`2 s`;  // error: units do not match: length (m) and time (s)
```

Units: m, g, s, A, K, mol, Hz, N, Pa, J, W, C, V, F, ohm, H, T, Wh, eV, L, bar, t, and with SI prefixes from
`p` to `T` (`u` or `µ` for micro); min, h, day, in, ft, mi, nmi, kn, lb, psi, atm and rad take no prefix. A unit is
written as in `kg*m/s^2`, `kg m s^-2`, `J/(mol K)` or `m2`. `si::Length`, `si::Mass`, `si::Energy` and other aliases
name common units. Run the example: `./ftlc-plugins plugins/si/example.cpp -o example && ./example`

## soa: a struct stored as one array per field

`[[soa::layout]]` on a struct gives it `soa::Vector<T>`, a vector that keeps each field in an array of its own,
each starting a cache line. A loop that reads two fields of a million rows then reads only those two arrays,
and the compiler can vectorize it.

```cpp
struct [[soa::layout]] Particle { float x, y, vx, vy; int id; };
soa::Vector<Particle> ps;
ps.push_back({0, 0, 1, 2, 7});
for (float& x : ps.x()) x += 1;  // ps.x() is a std::span<float>
ps[0].id = 8;                    // a row reads and writes like the struct
```

`soa::Vector` has `push_back`, `pop_back`, `resize`, `reserve`, `clear`, `size`, `capacity`, `empty`,
`swap_remove` (removes a row in constant time, the last row taking its place) and a `std::span` per field; a
`const` vector gives spans of `const` and rows by value. Fields must be trivially copyable: not a
`std::string` (store an index or a view), a reference, a const field, a bit-field or a C array (use
`std::array`); the struct has no base classes. Run the example:
`./ftlc-plugins plugins/soa/example.cpp -o example && ./example`

## layout: rules for how a struct lies in memory

The attributes state what a struct's layout must be, and the build fails when it is not, with the order of
fields that would meet the rule.

```cpp
struct [[layout::tight]] Order { double price; long id; int quantity; char side; };  // error: 3 bytes of padding
struct [[layout::fits(64)]] Node { Node* children[5]; unsigned keys[4]; };          // at most 64 bytes
struct alignas(64) Ring {
    alignas(64) [[layout::alone]] std::atomic<long> head;  // no other field on its cache line
    alignas(64) [[layout::alone]] std::atomic<long> tail;
};
struct [[layout::show]] Trade { char side; double price; bool open; };              // only drawn
```

The rules are checked over the whole program, when it links (with `-c`, at the final link). Every struct
with one of these is drawn in `layout.svg`: one row per cache line, a box per field, padding
hatched. Like every file a plugin writes, it goes in `<output>.out/` (`example.out/layout.svg` for
`-o example`), or in the directory `--plugin-out` names. Run the example:
`./ftlc-plugins plugins/layout/example.cpp -o example && ./example`

## java: Java programs, compiled ahead of time

This plugin is FTLC AOT for OpenJDK. `ftlc-plugins Main.java -o main` makes a program of a Java one: a static executable that needs no JVM, and no `javac` to
build. `__import("Main.java");` in a C++ file does the same. The plugin reads Java 25 source, finds what `main` reaches,
and writes that, and only that, as C++; FTLC compiles and optimizes the whole of it. "Hello" is an executable of 53 KB.

```sh
export FTLC_JAVA_PATH=~/jdk/src/java.base/share/classes   # OpenJDK's source, for java.util and the rest
./ftlc-plugins -O3 plugins/java/example.java -o example && ./example
```

`FTLC_JAVA_PATH` has directories with Java source or class files, and jar, zip and jmod files with either, separated by `:`. Without it
and with `JAVA_HOME`, OpenJDK's library is taken from that JDK's `jmods/java.base.jmod`. The program's own other classes are found from its
package. `java.lang` and what else OpenJDK does inside its JVM is in `plugins/java/library.java`; collections, streams,
regular expressions, `java.time`, `BigInteger` and the like are compiled from OpenJDK's own source. Errors are FTLC's, at
the line and column of the Java file.

What works: the language, with generics, lambdas, records, sealed types, pattern matching, inner classes, `try` with
resources, and compact source files; exceptions for null, array bounds, casts and division; a garbage collector; threads,
locks and `java.util.concurrent`; files, processes, time zones; native methods of libraries loaded with `System.load`, by
the JNI; `java.lang.foreign` for calls of C functions. It is enough for OpenJFX and its applications.

What does not: stack traces (an exception prints its name, message and causes), serialization, sockets,
text from right to left, and `assert` (as with `java` by itself). Endless recursion ends with a crash, not a
`StackOverflowError`. Threads take turns: one runs Java at a time. A method of OpenJDK's library that asks for something
that is not here throws an `UnsupportedOperationException` that says what, if the program gets there;
`FTLC_JAVA_SKIPPED=1` lists them while compiling. Linux on x86-64 and arm64, and web pages.

What a program only finds by its name as it runs is not seen by the compiler. `FTLC_JAVA_LIBRARY` names files, separated by
`:`, that say so, and can have classes that take the place of others, as `plugins/java/library.java` does:

```
//// reflect app.Plugin <init> start      // Class.forName, getMethod, and what native code asks for
//// resource app/images                  // files for getResource, from the directories with source
//// blocking app.Native waitForInput     // a native method during which other threads run
//// patch java/util/SomeClass            // members that replace those of the class, in the lines after this one
```

`JAVA_OPTIONS` has Java's `-D` options when the program runs. The heap may grow to half of the computer's memory; `JAVA_MAX_HEAP_MB` sets another limit.

Native methods can be compiled together with the program instead of loaded: `FTLC_JAVA_NATIVE` names their C and C++ files,
separated by `:`, whose `Java_...` functions are then called directly. `System.loadLibrary` is content with that.

```sh
FTLC_JAVA_NATIVE=natives.c ./ftlc-plugins -I$JAVA_HOME/include -I$JAVA_HOME/include/linux \
    -include plugins/java/ftlc_jni.h natives.c Main.java -o main
```

### Class files and jars

A program need not be source: `ftlc-plugins app.jar -o app` and `ftlc-plugins Main.class -o app` compile what `javac`, or another compiler for
the JVM, has made of it. The class with `main` is what the jar says, or what `FTLC_JAVA_MAIN` names; other files in the jar are there for
`getResource`, and jars of its `Class-Path` are found beside it. Source and class files mix: a program in source can use a library that there
is only as a jar.

```sh
FTLC_JAVA_PATH=guava.jar:$JAVA_HOME/jmods/java.base.jmod ./ftlc-plugins -O2 Main.java -o main
```

Lambdas, strings joined by `invokedynamic`, records and switches over patterns are known. What other languages for the JVM have their own
bootstrap methods for is not: it throws when the program gets there, as do method handles as constants. `jsr`, from before Java 6, is refused.

### Modules

If the program's directory or jar has a `module-info`, as source or as a class file, it is a module, and others are found in `FTLC_JAVA_PATH`: modular
jars, a module's directory, or a directory of them, as `javac` takes and makes it. What is required has to be there, and source may only
use packages that are exported to it by modules that it reads. Modules that provide a service which another one uses are part of the program,
too. `import module`, `Class.getModule`, `ModuleDescriptor` and `ModuleLayer.boot` know them. Modules of the JDK are taken to be there, and
reflection is not kept from packages that are not open.

`ServiceLoader` finds what modules provide, and what `META-INF/services` of the directories and jars lists. The providers of a service that the program
loads are compiled into it.

### Classes that come while it runs

With `FTLC_JAVA_OPEN=1` a program stays open for classes that it was not compiled with. `Class.forName`, `URLClassLoader` and
reflection then look for a class on the class path of the running program, `CLASSPATH` or `-Djava.class.path=` in `JAVA_OPTIONS`, as jars, class
files or source. The program starts ftlc, which compiles the class, and all that it needs and the program does not have, to a shared
library, and loads that. It can implement the program's interfaces, extend its classes, and be used by other classes that come later.

```sh
FTLC_JAVA_OPEN=1 ./ftlc-plugins -O2 -fdlopen Main.java -o main
CLASSPATH=plugins.jar FTLC_JAVA_COMPILER=$PWD/ftlc-plugins ./main       # without the variable: ftlc-plugins on the PATH
```

`FTLC_JAVA_OPEN=all` puts the compiler into the program, and the archives of `FTLC_JAVA_PATH`: it needs neither at run time then, and is some
50 MB larger. The classes the program was made of have to be where they were, unless they are in such an archive.

A first class takes some tenths of a second, as it is compiled then and there; `FTLC_JAVA_LEVEL` has another level than `-O2`, and `FTLC_JAVA_KEEP=1` keeps
what was made, and says where. All members of the program's own classes stay in it. Classes are not unloaded, and have one name space: two class loaders
cannot have different classes of one name. Linux only.

### In the place of a JVM

`plugins/java/jvm` is a `libjvm.so` for the `java` command of any JDK 25, in the place of HotSpot's. It is made by ftlc, and has nothing
of HotSpot in it:

```sh
sh plugins/build.sh java && mv ftlc-plugins build/bin/ && sh plugins/java/jvm/build.sh      # build/jvm/libjvm.so, with the compiler beside it
java -XXaltjvm=$PWD/build/jvm -cp app.jar:classes Main                                       # also: -jar app.jar, or Main.java
```

It does not interpret. At the first start it compiles the application, with all that it uses of the JDK's `java.base`, to a library in
`~/.cache/ftlc-jvm` (`FTLC_JVM_CACHE` names another directory), and says so. The next start has nothing to compile: a small program is there
in some milliseconds. Should a class, a jar, the JDK or the compiler change, that is another library; the old ones can be deleted at any time.

Classes that a program only finds by name as it runs are compiled then, as described above, and are in its library from the next start on.
An application with more than 8000 methods, such as one with OpenJFX, is not kept open, which would take ftlc minutes: what it asks for in vain
is noted, and is there when it is started again. A jar may say in `META-INF/ftlc/library.java` what it finds by name, or a file that
`FTLC_JAVA_LIBRARY` names.

`-D`, `-Xmx`, `-cp`, `-p`, `-m` and `-jar` are for it; other options of HotSpot are ignored. It has no debugger, no agents, no list of
callers and no class data of other JVMs, its threads run Java one at a time, and only the `java` command can create it, not another program by the JNI.

### In a web page

An ftlc for wasm32-wasi that was built with the plugin makes a WebAssembly module of a Java program, its garbage collector
and threads included. A page has one thread, so each of Java's is a stack that the browser puts aside while another has its
turn, by JavaScript Promise Integration (Chrome and Edge from 137). Compile with `-Wl,--export=__stack_pointer`; the page's half is
`plugins/java/ftlc_java.js`:

```js
const java = javaThreads();                 // javaThreads.trace = true shows where exceptions are thrown
const { instance } = await WebAssembly.instantiate(bytes, { java: java.imports, wasi_snapshot_preview1: wasi });
await java.run(instance.exports);           // until main has ended
```

There are no processes, no `java.lang.foreign` and no native libraries there but those compiled with the program. They may sleep by
`ftlc_java_sleep(double milliseconds)`, and wait until the page has shown a picture by `ftlc_java_frame()`.

`sh plugins/java/test/run.sh` compiles the test programs beside it and compares what they print with what OpenJDK's JVM
printed.

## Write a plugin

A plugin is one C++ file that includes `plugin/plugin.h` and registers with `FTLC_PLUGIN`. This one turns
``upper`hi` `` into the string `"HI"`:

```cpp
#include "plugin/plugin.h"
void upper(const Ftl::Plugin::LiteralIn& in, Ftl::Plugin::Out& out) {
    std::string s(in.text);
    for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
    out.string(s, 0);
}
FTLC_PLUGIN({.name = "upper", .literals = {"upper"}, .literal = upper});
```

Save it as `plugins/upper.cpp`, add `#include "upper.cpp"` to `plugins/ftlc_plugins.inc` and run
`sh plugins/build.sh` again. `--plugins` now lists `upper`, and ``std::puts(upper`hi`);`` prints `HI`.
`./ftlc-plugins --plugin-trace file.cpp` shows the C++ that plugins write.

A literal's function gets the text between the backticks and writes C++: `out.code(text, at)` adds code,
`out.string(value, at)` a string literal, `out.error(at, "message")` an error. `at` is a byte offset in the
input, so the error shows at that place in the user's file. Instead of `.literals`, `.providers = {".sql"}`
with `.provide` (a `FileIn` with the file's `bytes`, the same `Out`) declares things for `__import` (files it
reads besides go in `out.reads`; an input file with such a name is a program that imports it), and
`.loaders = {".json"}` with `.load` (from `plugin/load.h`) reads a format for `__load`, filling a `Doc`: a
tree of values that the compiler fits to the variable's type.

Attributes reach a plugin in two ways. `.derives = {"layout"}` with `.derive` runs on each declaration marked
`[[soa::layout]]`: it gets a `DeriveIn`, the declaration as the compiler sees it (its fields with their names,
types, sizes and offsets), and writes C++ that goes right after it; `out.code_at(text, field.pos)` puts code,
and so its errors, at a field. `.attributes = {"tight", "fits"}` declares marks for the whole-program hooks:
`.check` gets the `Program` (every declaration of every file, after parsing) and reports errors and warnings
with `out.error(pos, "message")` and `out.note(pos, ...)`, and `.emit` gets the same and writes files with
`files.write("layout.svg", bytes)`. `.support` is C++ added once to each file that uses the plugin (`si::Q`,
`soa::Vector`); `.named_use = true` counts `si::...` as a use. `.explain` rewrites the compiler's errors about the
plugin's types in its own words. Plugins that share a function tell themselves apart by
`out.plugin` or `in.plugin`, and `.userdata` holds anything of their own. A function must not throw and may run on
several threads at once.

Full examples: `plugins/regex/re.cpp` (a literal), `plugins/sql/sql.cpp` (an import), `plugins/data/json.cpp` (a
loader), `plugins/si/si.cpp` (a literal with support code and an explainer), `plugins/soa/soa.cpp` (a derive)
and `plugins/layout/layout.cpp` (a check and an emitter).

## Highlighting in VS Code

`./ftlc-plugins --emit-vscode=<dir>` writes a small VS Code extension to `<dir>` (`package.json` and grammars in
`<dir>/syntaxes`) and exits. In C++ files it shows tagged literals such as ``re`[a-z]+` `` as strings and
`__load` and `__import` as built-ins; a plugin that sets `.grammar` (a TextMate scope such as `"source.sql"`) and
`.language` (a VS Code language id such as `"sql"`) has its literals highlighted as that language. Copy `<dir>`
into `~/.vscode/extensions/` and restart VS Code. Run it again after you change the plugins you build in.
