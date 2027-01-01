#!/bin/sh
set -eu
: "${JAVA_HOME:?Set JAVA_HOME to JDK 8}"
here=$(cd "$(dirname "$0")" && pwd)
stock=${1:?Supply the matching MIBHMI.jar}
out=${2:?Supply the output overlay jar path}
[ ! -e "$out" ] || { echo "Output already exists" >&2; exit 1; }
work=$(mktemp -d "${TMPDIR:-/tmp}/zoom.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
"$JAVA_HOME/bin/javac" -XDignore.symbol.file -d "$work" "$here/Instrument.java"
"$JAVA_HOME/bin/java" -cp "$work" Instrument "$stock" "$work/classes"
"$JAVA_HOME/bin/javac" -source 1.3 -target 1.3 -nowarn -d "$work/classes" "$here/Wheel.java"
"$JAVA_HOME/bin/jar" cf "$out" -C "$work/classes" .
