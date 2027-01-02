#!/bin/sh
# build.sh [DIR]: makes DIR/libjvm.so (default: build/jvm), a virtual machine for the java of any JDK 25 that is made by ftlc, and has
# ftlc beside it. To use it: java -XXaltjvm=DIR -cp app.jar Main
#
#   FTLC_PLUGINS   ftlc with its plugins (default: build/bin/ftlc-plugins, by plugins/build.sh)
set -eu
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../../.." && pwd)
ftlc=${FTLC_PLUGINS:-$root/build/bin/ftlc-plugins}; out=${1:-$root/build/jvm}
[ -x "$ftlc" ] || { echo "build.sh: there is no $ftlc: plugins/build.sh makes it"; exit 1; }
mkdir -p "$out"
"$ftlc" -std=c++23 -O2 -Wall -Wextra -shared -fvisibility=hidden -Wl,-soname,libjvm.so "$here/jvm.cpp" -o "$out/libjvm.so"
ln -sf "$(cd "$(dirname "$ftlc")" && pwd)/$(basename "$ftlc")" "$out/ftlc-plugins"
echo "$out/libjvm.so"
