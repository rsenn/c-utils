#!/bin/sh
# Borland MAKE output: path rules, {$< } batches and !if blocks for both compilers
# usage: bmake-rules.sh /path/to/genmakefile
# The last part runs MAKE itself under wine, when Borland C++ 5.5 is in $BCC55.
G=$(command -v "${1:-genmakefile}") || exit 1
G=$(cd "$(dirname "$G")" && pwd)/$(basename "$G")
BCC55=${BCC55:-/opt/bcc55}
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
printf 'int g(void){return 2;}\n' >lib/foo/foo_g.c
printf '#include "../lib/foo.h"\nint main(void){return f()+g()-3;}\n' >src/prog.c

"$G" -m bmake -t bcc55 -d out -o M55 lib src >/dev/null 2>&1 || fail genmakefile
tr -d '\r' <M55 >T

grep -qx '.SUFFIXES:' T || fail "no empty .SUFFIXES"
grep -qxF '{lib\foo}.c{out\lib\foo}.obj:' T || fail "no path rule for lib"
grep -qxF '{src}.c{out\src}.obj:' T || fail "no path rule for src"
grep -qF -- '-c -nout\lib\foo {$< }' T || fail "no batched compile"
grep -q -- '-o"' T && fail "an object still has its own compile command"
grep -qxF 'BCC = bcc55' T || fail "no default for BCC"
grep -qxF '!if "$(BCC)" == "bcc102"' T || fail "no compiler branch"
grep -qxF 'CC = bcc32' T || fail "no classic CC"
grep -qxF 'CC = bcc32c' T || fail "no clang CC"
grep -q 'ILINK) -Tpe' T || fail "no clang link command"
grep -q -- '-e"out.prog.exe"' T || fail "no classic link command"

# options given by the user hold for both compilers
"$G" -m bmake -t bcc102 -d out -L xlib -D X=1 -o M102 lib src >/dev/null 2>&1 || fail "genmakefile bcc102"
tr -d '\r' <M102 >T
grep -qxF 'BCC = bcc102' T || fail "bcc102 is not the default"
grep -qxF '!if "$(BCC)" == "bcc55"' T || fail "no branch to bcc55"
[ "$(grep -c '^LDFLAGS = .*-Lxlib' T)" = 2 ] || fail "-L not in both branches"
grep -q '^DEFS = .*-DX=1' T || fail "-D lost"

# other make tools stay as they were
"$G" -m gmake -t gcc -d out -o MG lib src >/dev/null 2>&1 || fail "genmakefile gmake"
grep -q 'BCC\|\.SUFFIXES\|{\$< }' MG && fail "Borland syntax in a gmake makefile"

[ -f "$BCC55/bin/make.exe" ] && command -v wine >/dev/null || {
  echo "bmake-rules: ok (MAKE not run)"
  exit 0
}

w="Z:$(echo "$BCC55" | tr / '\\')"

mk() {
  env -i HOME="$HOME" PATH=/usr/bin:/bin WINEDEBUG=-all WINEPATH="$w\\bin" \
    timeout 300 wine "$BCC55/bin/make.exe" "$@" 2>&1 | tr -d '\r'
}

"$G" -m bmake -t bcc55 -d out -L "$w\\lib" -o M55 lib src >/dev/null 2>&1 || fail genmakefile
mk -f M55 >log
[ -f out/prog.exe ] || { cat log; fail "MAKE did not build prog.exe"; }
grep -q -- '-c -nout.lib.foo lib.foo.foo_[fg]\.c lib.foo.foo_[fg]\.c' log || { cat log; fail "lib sources not batched"; }

sleep 2
touch lib/foo.h
mk -f M55 >log
grep -q 'foo_f\.c' log || { cat log; fail "header change not seen"; }
grep -q 'foo_g\.c' log && { cat log; fail "rebuilt more than needed"; }

echo "bmake-rules: ok"
