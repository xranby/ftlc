# MIT License, see LICENSE
# Compiles the Java programs beside this script and compares their output with what OpenJDK's JVM printed (the .txt files).
# Usage: FTLC_JAVA_PATH=.../src/java.base/share/classes sh plugins/java/test/run.sh. FTLC names the compiler, RUN what runs its programs.
ftlc=${FTLC:-$(dirname "$0")/../../../ftlc-plugins}
[ -n "$FTLC_JAVA_PATH" ] || { echo "run.sh: set FTLC_JAVA_PATH to OpenJDK's src/java.base/share/classes" >&2; exit 1; }
jni=${JNI_INCLUDE:-${JAVA_HOME:-/usr/lib/jvm/default-java}/include}
dir=$(mktemp -d) && trap 'rm -rf "$dir"' EXIT && bad=0
for f in "$(dirname "$0")"/*.java; do
    n=$(basename "$f" .java)
    natives=-w native= library=
    if [ -f "${f%.java}.c" ]; then  # native methods that are compiled with it
        [ -f "$jni/jni.h" ] || { echo "$n: skipped, set JNI_INCLUDE to where jni.h is"; continue; }
        natives="-w -I$jni -I$jni/linux -include $(dirname "$0")/../ftlc_jni.h ${f%.java}.c" native=${f%.java}.c library=${f%.java}.library
    fi
    FTLC_JAVA_LIBRARY=$library FTLC_JAVA_NATIVE=$native "$ftlc" -O2 $natives "$f" -o "$dir/$n" || { echo "$n: does not compile"; bad=1; continue; }
    $RUN "$dir/$n" > "$dir/$n.txt" 2>&1
    echo "rc=$?" >> "$dir/$n.txt"
    if cmp -s "$dir/$n.txt" "${f%.java}.txt"; then echo "$n: ok"; else echo "$n: differs"; diff "$dir/$n.txt" "${f%.java}.txt" | head -5; bad=1; fi
done
exit $bad
