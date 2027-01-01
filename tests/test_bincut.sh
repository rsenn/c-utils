#!/bin/sh
# Tests bincut against the bytes objcopy extracts.
# Usage: test_bincut.sh /path/to/bincut

BIN=$1
[ -x "$BIN" ] || { echo "bincut not found: $BIN" >&2; exit 2; }
CC=${CC:-gcc}

T=$(mktemp -d "${TMPDIR:?set TMPDIR}/bincut.XXXXXX") || exit 2
trap 'rm -rf "$T"' EXIT

cat > "$T/t.c" <<'EOC'
int gvar = 1;
int bss[64];
int first(int a) { return a * 3 + gvar; }
int second(int a) { return a - bss[a & 63]; }
int main(void) { return first(1) + second(2); }
EOC

failures=0

ok() { echo "ok: $1"; }
bad() { echo "not ok: $1" >&2; failures=$((failures + 1)); }

# same FILE OBJCOPY SECTION: -s writes what objcopy dumps
same() {
  "$2" -O binary --only-section="$3" --set-section-flags "$3=alloc,load,contents" "$1" "$T/want" &&
    "$BIN" -s "$3" "$1" > "$T/got" && cmp -s "$T/want" "$T/got" && ok "-s $3 ${1##*/}" || bad "-s $3 ${1##*/}"
}

# func FILE NAME SIZE_OF_NAME: -f is the slice of .text that -n announces
func() {
  set -- "$1" "$2" $("$BIN" -n -f "$2" "$1")
  [ $# -eq 6 ] || { bad "-n -f $2 ${1##*/}"; return; }
  dd if="$1" of="$T/want" bs=1 skip=$(($3)) count=$(($4)) 2>/dev/null
  "$BIN" -f "$2" "$1" > "$T/got"
  [ -s "$T/got" ] && cmp -s "$T/want" "$T/got" && ok "-f $2 ${1##*/}" || bad "-f $2 ${1##*/}"
}

$CC -O1 -c -o "$T/t.o" "$T/t.c" || exit 2
$CC -O1 -o "$T/t" "$T/t.c" || exit 2

same "$T/t.o" objcopy .text
same "$T/t" objcopy .text
func "$T/t.o" second
func "$T/t" second

# the size of an ELF function is the one nm reports
want=$(nm -S "$T/t" | awk '$4 == "second" { print $2 }')
got=$("$BIN" -f second "$T/t" | wc -c)
[ "$((0x$want))" -eq "$got" ] && ok "size of second" || bad "size of second: $got, nm says 0x$want"

[ "$("$BIN" -H "$T/t" | head -c 4 | od -An -c | tr -d ' ')" = '177ELF' ] && ok "-H ELF" || bad "-H ELF"
"$BIN" -s .bss "$T/t" > "$T/got" 2>/dev/null && bad "-s .bss fails" || ok "-s .bss fails"
"$BIN" -f nosuch "$T/t" > "$T/got" 2>/dev/null && bad "unknown symbol fails" || ok "unknown symbol fails"

MCC=${MCC:-x86_64-w64-mingw32-gcc}
if command -v "$MCC" >/dev/null 2>&1; then
  "$MCC" -O1 -c -o "$T/w.obj" "$T/t.c" && "$MCC" -O1 -o "$T/w.exe" "$T/t.c" || exit 2
  for f in "$T/w.obj" "$T/w.exe"; do
    func "$f" first
    # first ends where second begins, padding included
    set -- $("$BIN" -n -f first "$f") $("$BIN" -n -f second "$f")
    [ $(($1 + $2)) -eq $(($5)) ] && ok "first ends at second ${f##*/}" || bad "first ends at second ${f##*/}"
  done
  same "$T/w.exe" x86_64-w64-mingw32-objcopy .text
  # a stripped DLL has only its export table
  "$MCC" -O1 -shared -s -o "$T/w.dll" "$T/t.c" -Wl,--export-all-symbols || exit 2
  func "$T/w.dll" second
else
  echo "skip: $MCC not found"
fi

if command -v clang >/dev/null 2>&1 && clang --target=x86_64-apple-darwin -O1 -c -o "$T/m.o" "$T/t.c"; then
  func "$T/m.o" _first
  func "$T/m.o" _second
else
  echo "skip: no Mach-O compiler"
fi

[ $failures -eq 0 ]
