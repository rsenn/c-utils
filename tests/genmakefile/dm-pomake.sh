#!/bin/sh
# Digital Mars make and Pelles C pomake output (doc/make-compat.md)
# usage: dm-pomake.sh /path/to/genmakefile
# The last part runs both makes under wine, when they are installed in $DM and
# $PELLESC.
G=$(command -v "${1:-genmakefile}") || exit 1
G=$(cd "$(dirname "$G")" && pwd)/$(basename "$G")
DM=${DM:-/opt/digitalmars-8.28}
PELLES=${PELLES:-/opt/pellesc-9}
d=$(mktemp -d) || exit 1
trap 'rm -rf "$d"' EXIT
cd "$d" || exit 1

fail() {
  echo "FAIL: $1"
  exit 1
}

mkdir -p lib/foo src
printf 'int f(void);\nint g(void);\n' >lib/foo.h
printf '#include "../foo.h"\nint f(void){return 1;}\n' >lib/foo/foo_f.c
printf '#include "../foo.h"\nint g(void){return 2;}\n' >lib/foo/foo_g.c
printf '#include <stdio.h>\n#include "../lib/foo.h"\nint main(void){printf("sum %%d\\n",f()+g()+X);return 0;}\n' >src/prog.c

gen() { "$G" -s windows -D X=1 -d out "$@" lib src >/dev/null 2>&1 || fail "genmakefile $*"; }

# every backslash make type makes the output directory, before anything else
for t in "-t dmc" "-t pocc" "-t msvc" "-t msvc -m nmake"; do
  gen $t -o MK
  rm -rf out
  tr -d '\r' <MK >T
  grep -qx 'out:' T || fail "$t: no rule for out"
  grep -qi 'if not exist .* mkdir ' T || fail "$t: no mkdir"
  grep -q '^all: out ' T || fail "$t: out is not made first"
done

# a main() in a string does not make a program
mkdir -p str
printf 'const char* s = " main() ";\n' >str/quoted.c
printf "int main(void) { return '\\\\'' != 0; }\n" >str/prog.c
"$G" -t gcc -o MK str/quoted.c str/prog.c >/dev/null 2>&1
grep -q 'quoted:' MK && fail "string: quoted.c is taken for a program"
grep -q 'prog:' MK || fail "string: prog.c is no program"
rm -rf str

# the other sources of a program's directory are compiled next to libraries
mkdir -p app
printf 'int part(void) { return 0; }\n' >app/part.c
printf 'int part(void);\nint main(void) { return part(); }\n' >app/app.c
"$G" -s windows -t occ -m omake -o MK lib app >/dev/null 2>&1
tr -d '\r' <MK >T
grep -q 'part\.o:' T || fail "occ: no rule for part.o"
grep -q 'app\.exe:' T || fail "occ: program without .exe"
grep -q '[: ]app/' T && fail "occ: '/' in a prerequisite"
rm -rf app

# Digital Mars make would take "includes.obj:" for an include directive
mkdir -p app
printf 'int includes(void) { return 0; }\n' >app/includes.c
printf 'int includes(void);\nint main(void) { return includes(); }\n' >app/app.c
"$G" -s windows -t dmc -m make -o MK lib app >/dev/null 2>&1
grep -q '^include.*\.obj:' MK && fail "dm: a rule starts with include"
grep -q 'ncludes\.obj:' MK || fail "dm: no rule for includes.obj"
rm -rf app

# a nested output directory in a Windows makefile with forward slashes
gen -t gcc -s windows -d out/sub -o MK
grep -q 'IF NOT EXIST out\\sub MKDIR out\\sub' MK || fail "gcc: nested mkdir"

# only a member with a "-" in its name is quoted for the librarian
mkdir -p lib/bar
printf 'int h(void);\n' >lib/bar.h
printf '#include "../bar.h"\nint h(void){return 3;}\n' >lib/bar/bar-h.c
"$G" -s windows -t dmc -o MK lib >/dev/null 2>&1
grep -qF -- '-+\"' MK || fail "dm: a name with - is not quoted"
rm -rf lib/bar lib/bar.h

# the "other make" of dmc is Digital Mars make
gen -t dmc -o MD
tr -d '\r' <MD >T
grep -q '^\.PHONY' T && fail "dm: .PHONY"
grep -q 'ifneq\|?=\|^!' T && fail "dm: conditionals"
grep -qF -- '*$(LIB) foo.lib -+out\foo_' T || fail "dm: librarian command"
grep -q -- '-O2' T && fail "dm: -O2"
grep -q 'lib\.lib' T && fail "dm: empty library"
gen -t dmc -m make -o MD2
cmp -s MD2 MD || { grep -v '^#' MD >a; grep -v '^#' MD2 >b; cmp -s a b || fail "dm: -m make differs"; }

gen -t pocc -o MP
tr -d '\r' <MP >T
grep -qx '<<' T || fail "pomake: end of inline file not in column 1"
grep -q "^$(printf '\t') out.foo_[fg]\\.obj" T || fail "pomake: no objects in the inline file"
grep -q '%PELLESC%' T && fail "pomake: %PELLESC%"
grep -q 'polink\|LINK)' T || fail "pomake: no polink"
grep -q '^MACHINE = X86' T || fail "pomake: no machine"

command -v wine >/dev/null && [ -f "$DM/bin/MAKE.EXE" ] && [ -f "$PELLES/bin/pomake.exe" ] || {
  echo "dm-pomake: ok (makes not run)"
  exit 0
}

export WINEPREFIX="$d/wine" WINEDEBUG=-all
unset DISPLAY WAYLAND_DISPLAY SHELL MAKEFLAGS MFLAGS MAKELEVEL
trap 'wineserver -k 2>/dev/null; rm -rf "$d"' EXIT
win() { echo "Z:$(echo "$1" | tr / '\\')"; }

mk() {
  WINEPATH="$(win "$DM")\\bin" timeout 300 wine "$DM/bin/MAKE.EXE" "$@" 2>&1 | tr -d '\r'
}
pm() {
  w=$(win "$PELLES")
  PELLESC="$w" INCLUDE="$w\\include;$w\\include\\Win" LIB="$w\\lib;$w\\lib\\Win" WINEPATH="$w\\bin" \
    timeout 300 wine "$PELLES/bin/pomake.exe" "$@" 2>&1 | tr -d '\r'
}

for m in mk pm; do
  case $m in mk) f=-fMD ;; pm) f="/f MP" ;; esac
  rm -rf out ./*.lib
  $m $f >log
  [ -f out/prog.exe ] || { cat log; fail "$m did not build prog.exe"; }
  wine out/prog.exe 2>/dev/null | grep -q 'sum 4' || { cat log; fail "$m: wrong program"; }
  sleep 3
  touch lib/foo/foo_f.c
  $m $f >log
  grep -q 'prog\.exe' log || { cat log; fail "$m: change not linked"; }
  $m $f clean >log
  [ -f out/prog.exe ] && { cat log; fail "$m: clean left prog.exe"; }
done

echo "dm-pomake: ok"
