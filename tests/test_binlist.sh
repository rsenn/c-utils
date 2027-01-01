#!/bin/sh
# Tests binlist on a small object file.
# Usage: test_binlist.sh /path/to/binlist

BIN=$1
[ -x "$BIN" ] || { echo "binlist not found: $BIN" >&2; exit 2; }
CC=${CC:-gcc}

T=$(mktemp -d "${TMPDIR:?set TMPDIR}/binlist.XXXXXX") || exit 2
trap 'rm -rf "$T"' EXIT

cat > "$T/t.c" <<'EOF'
int gvar = 1; static int svar;
extern void ext(void);
int fn(void) { return gvar + svar; }
void g(void) { ext(); }
int main(void) { return fn(); }
EOF

cat > "$T/e.c" <<'EOF'
void ext(void) {}
EOF

$CC -c -o "$T/t.o" "$T/t.c" || exit 2

MCC=${MCC:-x86_64-w64-mingw32-gcc}

failures=0

check() {
  exp=$1; shift
  args=
  while [ $# -gt 1 ]; do args="$args $1"; shift; done
  file=$1
  if "$BIN" $args "$file" 2>/dev/null | grep -Eq "$exp"; then
    echo "ok: grep $exp in binlist $args $file"
  else
    echo "FAIL: no line matching $exp in binlist $args $file" >&2
    failures=$((failures + 1))
  fi
}

check '^H ELF 64$' -h "$T/t.o"
check '^S [0-9a-f]{16} [0-9a-f]{16} [0-9a-f]{16} r-x- \.text$' -s "$T/t.o"
check '^Y [0-9a-f]{16} T fn$' -y "$T/t.o"
check ' U ext$' -y "$T/t.o"
check ' b svar$' -y "$T/t.o"
check ' D gvar$' -y "$T/t.o"

if [ "$($BIN -h "$T/t.o" 2>/dev/null | wc -l | tr -d ' ')" = 1 ]; then
  echo "ok: binlist -h prints one line"
else
  echo "FAIL: binlist -h did not print exactly one line" >&2
  failures=$((failures + 1))
fi

err=$("$BIN" "$T/no-such" 2>&1 >/dev/null)
status=$?
if [ $status = 1 ] && ! printf '%s\n' "$err" | grep -q ': : '; then
  echo "ok: missing file gives status 1 without a doubled colon"
else
  echo "FAIL: missing file: status $status, stderr $err" >&2
  failures=$((failures + 1))
fi

if command -v $MCC >/dev/null; then
  $MCC -c "$T/t.c" -o "$T/m.o" || exit 2
  head -c 30 "$T/m.o" > "$T/cut.o"

  check '^H COFF 64$' -h "$T/m.o"
  check '^S [0-9a-f]{16} [0-9a-f]{16} [0-9a-f]{16} r-x- \.text$' -s "$T/m.o"
  check '^S [0-9a-f]{16} [0-9a-f]{16} [0-9a-f]{16} rw-b \.bss$' -s "$T/m.o"

  check '^Y [0-9a-f]{16} T fn$' -y "$T/m.o"
  check ' U ext$' -y "$T/m.o"
  check '^Y [0-9a-f]{16} T main$' -y "$T/m.o"

  $MCC -g "$T/t.c" "$T/e.c" -o "$T/t.exe" || exit 2
  check ' \.debug_info$' -s "$T/t.exe"

  # PE needed libraries and imports (task BF5c)
  if "$BIN" -d "$T/t.exe" 2>/dev/null | grep -Eqi '^D kernel32\.dll$'; then
    echo "ok: binlist -d lists the PE needed libraries"
  else
    echo "FAIL: binlist -d missed KERNEL32.dll in $T/t.exe" >&2
    failures=$((failures + 1))
  fi
  # the cursor of the import reader must advance, also with a 32 bit size_t
  if "$BIN" -i "$T/t.exe" 2>/dev/null | head -n 5000 | sort | uniq -d | grep -q .; then
    echo "not ok: binlist -i repeats imports of a PE"
    failures=$((failures + 1))
  fi

  if "$BIN" -i "$T/t.exe" 2>/dev/null | grep -Eqi '^I kernel32\.dll '; then
    echo "ok: binlist -i lists the PE imports with their library"
  else
    echo "FAIL: binlist -i missed the KERNEL32.dll imports in $T/t.exe" >&2
    failures=$((failures + 1))
  fi

  # PE symbol checks from task BF4b2
  if "$BIN" -y "$T/t.exe" 2>/dev/null | grep -Eq '^Y 000000014000[0-9a-f]{4} T fn$'; then
    echo "ok: PE symbol with image base + section VA"
  else
    echo "FAIL: PE symbol with image base + section VA not found" >&2
    failures=$((failures + 1))
  fi

  x86_64-w64-mingw32-strip "$T/t.exe" -o "$T/s.exe" 2>/dev/null
  if "$BIN" -y "$T/s.exe" >/dev/null 2>&1; then
    echo "ok: stripped PE still parses"
  else
    echo "FAIL: stripped PE not parsed" >&2
    failures=$((failures + 1))
  fi

  # PE exports (task BF6b)
  echo 'int exported(void) { return 1; }' > "$T/d.c"
  $MCC -shared "$T/d.c" -o "$T/d.dll" || exit 2
  check '^E [0-9a-f]{16} exported$' -e "$T/d.dll"

  if "$BIN" "$T/cut.o" 2>/dev/null; then
    echo "FAIL: binlist accepted a 30-byte COFF image" >&2
    failures=$((failures + 1))
  else
    echo "ok: truncated COFF image is rejected"
  fi
fi

# -d/--needed option (task BF5a)
$CC -o "$T/t" "$T/t.c" "$T/e.c" || exit 2
check '^D libc\.so' -d "$T/t"
if "$BIN" -d "$T/t.o" 2>/dev/null | grep -q '^D '; then
  echo "FAIL: binlist -d on an object file should output nothing" >&2
  failures=$((failures + 1))
else
  echo "ok: binlist -d on object file outputs nothing"
fi

# -i/--imports option (task BF5b)
cat > "$T/i.c" <<'EOF'
#include <stdlib.h>
int main(void) { void *p = malloc(16); if (p) free(p); return 0; }
EOF
$CC -o "$T/ti" "$T/i.c" || exit 2
if "$BIN" -i "$T/ti" 2>/dev/null | grep -Eq '^I - (free|malloc)$'; then
  echo "ok: binlist -i lists imported symbols of a PIE executable"
else
  echo "FAIL: binlist -i missed the imported libc symbols in $T/ti" >&2
  failures=$((failures + 1))
fi
if "$BIN" -i "$T/t.o" 2>/dev/null | grep -q '^I '; then
  echo "FAIL: binlist -i on an object file should output nothing" >&2
  failures=$((failures + 1))
else
  echo "ok: binlist -i on object file outputs nothing"
fi

# gcc -no-pie produces an executable with DT_STRTAB as virtual address
# (not file offset like PIE). Test that we handle this correctly.
$CC -no-pie -o "$T/t_nopie" "$T/t.c" "$T/e.c" 2>/dev/null || {
  echo "ok: -no-pie not supported, skipping"
}
if [ -x "$T/t_nopie" ]; then
  check '^D libc\.so' -d "$T/t_nopie"
  echo "ok: binlist -d works on -no-pie executable"
fi

# -e/--exports option (task BF6a)
echo 'int exported(void) { return 1; }' > "$T/l.c"
$CC -shared -fPIC "$T/l.c" -o "$T/l.so" || exit 2
check '^E [0-9a-f]{16} exported$' -e "$T/l.so"

# OMF sections (task BF7b)
if command -v nasm >/dev/null; then
  cat > "$T/o.asm" <<'EOS'
global fn
extern ext
segment CODE class=CODE
fn: call far ext
 retf
EOS
  nasm -f obj "$T/o.asm" -o "$T/o.obj" || exit 2
  check '^H OMF 32$' -h "$T/o.obj"
  check '^S .* r-x- CODE$' -s "$T/o.obj"

  # OMF symbols (task BF7c)
  check ' T fn$' -y "$T/o.obj"
  check ' U ext$' -y "$T/o.obj"
fi

# Mach-O recognition (task BF8a)
if command -v clang >/dev/null; then
  cat > "$T/t.c" <<'EOS'
int gvar = 1;
static int svar;
extern void ext(void);
int fn(void) { return gvar + svar; }
void g(void) { ext(); }
int main(void) { return fn(); }
EOS
  clang -target x86_64-apple-darwin -c "$T/t.c" -o "$T/x.o" || exit 2
  check '^H MACHO 64$' -h "$T/x.o"

  # Mach-O sections (task BF8b)
  check '^S .* r-x- __text$' -s "$T/x.o"
  check '^S .* rw-b __(bss|common)$' -s "$T/x.o"

  # Mach-O symbols (task BF9a)
  check ' T _fn$' -y "$T/x.o"
  check ' U _ext$' -y "$T/x.o"

  # Mach-O imports, exports, needed (task BF9b)
  check '^I - _ext$' -i "$T/x.o"
  check '^E [0-9a-f]{16} _fn$' -e "$T/x.o"

  if ! "$BIN" -d "$T/x.o" >/dev/null 2>&1; then
    echo "not ok: binlist -d fails on a Mach-O object"
    failures=$((failures + 1))
  fi
  head -c 64 "$T/x.o" > "$T/cut.o"

  if "$BIN" -h "$T/cut.o" >/dev/null 2>&1; then
    echo "not ok: truncated Mach-O accepted"
    failures=$((failures + 1))
  fi
fi

[ $failures = 0 ] || exit 1
exit 0
