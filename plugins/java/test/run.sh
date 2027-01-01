# MIT License, see LICENSE
# Compiles the Java programs beside this script and compares their output with what OpenJDK's JVM printed (the .txt files).
# Usage: FTLC_JAVA_PATH=.../src/java.base/share/classes sh plugins/java/test/run.sh. FTLC names the compiler, RUN what runs its programs.
ftlc=${FTLC:-$(dirname "$0")/../../../ftlc-plugins}
[ -n "$FTLC_JAVA_PATH" ] || { echo "run.sh: set FTLC_JAVA_PATH to OpenJDK's src/java.base/share/classes" >&2; exit 1; }
dir=$(mktemp -d) && trap 'rm -rf "$dir"' EXIT && bad=0
for f in "$(dirname "$0")"/*.java; do
    n=$(basename "$f" .java)
    "$ftlc" -O2 "$f" -o "$dir/$n" || { echo "$n: does not compile"; bad=1; continue; }
    $RUN "$dir/$n" > "$dir/$n.txt" 2>&1
    echo "rc=$?" >> "$dir/$n.txt"
    if cmp -s "$dir/$n.txt" "${f%.java}.txt"; then echo "$n: ok"; else echo "$n: differs"; diff "$dir/$n.txt" "${f%.java}.txt" | head -5; bad=1; fi
done
exit $bad
