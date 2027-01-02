# MIT License, see LICENSE
# Compiles the Java programs beside this script and compares their output with what OpenJDK's JVM printed (the .txt files).
# Each is compiled from its source, and with a javac in JAVA_HOME from its class files and a jar of them as well.
# Usage: FTLC_JAVA_PATH=.../src/java.base/share/classes sh plugins/java/test/run.sh. FTLC names the compiler, RUN what runs its programs.
ftlc=${FTLC:-$(dirname "$0")/../../../ftlc-plugins}
[ -n "$FTLC_JAVA_PATH" ] || { echo "run.sh: set FTLC_JAVA_PATH to OpenJDK's src/java.base/share/classes, or a JDK's jmods/java.base.jmod" >&2; exit 1; }
javac=${JAVAC:-${JAVA_HOME:+$JAVA_HOME/bin/javac}}
jni=${JNI_INCLUDE:-${JAVA_HOME:-/usr/lib/jvm/default-java}/include}
dir=$(mktemp -d) && trap 'rm -rf "$dir"' EXIT && bad=0
for f in "$(dirname "$0")"/*.java; do
    n=$(basename "$f" .java)
    natives=-w native= library=
    if [ -f "${f%.java}.c" ]; then  # native methods that are compiled with it
        [ -f "$jni/jni.h" ] || { echo "$n: skipped, set JNI_INCLUDE to where jni.h is"; continue; }
        natives="-w -I$jni -I$jni/linux -include $(dirname "$0")/../ftlc_jni.h ${f%.java}.c" native=${f%.java}.c library=${f%.java}.library
    fi
    forms=$f
    # The same from class files and from a jar, if there is a javac to make them
    if [ "$javac" ] && [ -z "$native" ] && "$javac" -nowarn -d "$dir/$n.d" "$f" 2>/dev/null; then
        main=$n && [ -f "$dir/$n.d/$n.class" ] || main=$(basename "$(ls "$dir/$n.d"/*.class | head -1)" .class)
        (cd "$dir/$n.d" && "${javac%javac}jar" cfe "../$n.jar" "$main" .)
        forms="$f $dir/$n.d/$main.class $dir/$n.jar"
    fi
    for from in $forms; do
        what="$n.${from##*.}"
        FTLC_JAVA_LIBRARY=$library FTLC_JAVA_NATIVE=$native "$ftlc" -O2 $natives "$from" -o "$dir/$n" || { echo "$what: does not compile"; bad=1; continue; }
        $RUN "$dir/$n" > "$dir/$n.txt" 2>&1
        echo "rc=$?" >> "$dir/$n.txt"
        if cmp -s "$dir/$n.txt" "${f%.java}.txt"; then echo "$what: ok"; else echo "$what: differs"; diff "$dir/$n.txt" "${f%.java}.txt" | head -5; bad=1; fi
    done
done
# Modules: from source, where one that is wrong is refused, and as modular jars
here=$(cd "$(dirname "$0")" && pwd) path=$FTLC_JAVA_PATH
modular() {  # NAME FILE PATH
    FTLC_JAVA_PATH=$3:$path "$ftlc" -O2 -w "$2" -o "$dir/modular" && { $RUN "$dir/modular"; echo "rc=$?"; } > "$dir/modular.txt" 2>&1
    if cmp -s "$dir/modular.txt" "$here/modules/app.txt"; then echo "$1: ok"; else echo "$1: differs"; diff "$dir/modular.txt" "$here/modules/app.txt" | head -5; bad=1; fi
}
modular modules.java "$here/modules/app/app/Main.java" "$here/modules"
if [ "$javac" ] && "$javac" -d "$dir/mods" --module-source-path "$here/modules" $(find "$here/modules" -name '*.java'); then
    for m in app greet.api greet.impl; do "${javac%javac}jar" --create --file "$dir/$m.jar" $([ $m = app ] && echo --main-class app.Main) -C "$dir/mods/$m" .; done
    modular modules.class "$dir/mods/app/app/Main.class" "$dir/mods"
    modular modules.jar "$dir/app.jar" "$dir/greet.api.jar:$dir/greet.impl.jar"
fi
if FTLC_JAVA_PATH=$here/modules/greet.api:$here/modules/greet.impl:$path "$ftlc" -w "$here/modules-wrong/app/app/Main.java" -o "$dir/wrong" 2>&1 | grep -q 'greet.hidden is not visible'; then echo "modules refused: ok"
else echo "modules refused: not"; bad=1; fi
# A program that stays open: classes come while it runs, from source in a directory and, with a javac, from a jar
case $ftlc in /*) ;; *) ftlc=$(cd "$(dirname "$ftlc")" && pwd)/$(basename "$ftlc") ;; esac
if [ -z "$RUN" ] && [ "$(uname -m)" = x86_64 ]; then
    here=$(cd "$(dirname "$0")/open" && pwd) more=$here/jar
    if [ "$javac" ]; then "$javac" -d "$dir/jar.d" "$here"/jar/j/*.java && "${javac%javac}jar" cf "$dir/in.jar" -C "$dir/jar.d" . && more=$dir/in.jar; fi
    if FTLC_JAVA_OPEN=1 "$ftlc" -O2 -w -fdlopen "$here/h/Hub.java" -o "$dir/hub"; then
        CLASSPATH=$here/later FTLC_JAVA_COMPILER=$ftlc "$dir/hub" "$more" > "$dir/hub.txt" 2>&1
        echo "rc=$?" >> "$dir/hub.txt"
        if cmp -s "$dir/hub.txt" "$here/Hub.txt"; then echo "open: ok"; else echo "open: differs"; diff "$dir/hub.txt" "$here/Hub.txt" | head -8; bad=1; fi
    else echo "open: does not compile"; bad=1; fi
fi
# In the place of a JVM: the JDK's own java with our libjvm.so, at the first start, which compiles, and at the next, which has it
java=${JAVA_HOME:+$JAVA_HOME/bin/java}
if [ -z "$RUN" ] && [ "$javac" ] && [ -x "$java" ] && [ "$(uname -m)" = x86_64 ]; then
    here=$(cd "$(dirname "$0")" && pwd)
    if FTLC_PLUGINS=$ftlc sh "$here/../jvm/build.sh" "$dir/jvm" > "$dir/jvm.log" 2>&1; then
        for f in "$here"/*.java; do
            n=$(basename "$f" .java)
            [ -f "${f%.java}.c" ] && continue
            main=$n && [ -f "$dir/$n.d/$n.class" ] || main=$(basename "$(ls "$dir/$n.d"/*.class | head -1)" .class)
            for start in first next; do
                (unset FTLC_JAVA_PATH; FTLC_JVM_CACHE=$dir/cache "$java" -XXaltjvm="$dir/jvm" -cp "$dir/$n.d" "$main" > "$dir/$n.said" 2>&1; echo "rc=$?" >> "$dir/$n.said")
                grep -v '^ftlc-jvm: compiling' "$dir/$n.said" > "$dir/$n.jvm"
                if cmp -s "$dir/$n.jvm" "$here/$n.txt"; then echo "$n in the place of a JVM, $start start: ok"; else echo "$n in the place of a JVM, $start start: differs"; diff "$dir/$n.jvm" "$here/$n.txt" | head -8; bad=1; fi
            done
        done
    else echo "the libjvm.so does not compile"; cat "$dir/jvm.log"; bad=1; fi
fi
exit $bad
