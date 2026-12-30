#!/bin/sh
# Test scripts/install-cc.sh. With fake tools nothing is downloaded or
# unpacked: a failed download or an empty package must leave PREFIX empty.
# With --real, install into a scratch directory and compile with each.
#
#   usage: tests/install-cc.sh [--real]

set -u
here=$(cd "$(dirname "$0")" && pwd)
script=$here/../scripts/install-cc.sh
t=$(mktemp -d "${TMPDIR:-/tmp}/cc.XXXXXX") || exit 1
trap 'rm -rf "$t"' EXIT
fail=0
check() { if [ "$1" -eq 0 ]; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }

mkdir "$t/fake" "$t/cache" "$t/prefix"
for tool in unzip sha256sum wine; do
  printf '#!/bin/sh\nexit 0\n' >"$t/fake/$tool"
done
printf '#!/bin/sh\nexit 22\n' >"$t/fake/curl"
chmod +x "$t/fake/"*
run() { PATH="$t/fake:$PATH" CACHE="$t/cache" DOWNLOADS="$t/cache" PREFIX="$t/prefix" timeout 30 "$script" "$1" >"$t/log" 2>&1; }
empty() { [ -z "$(ls -A "$t/prefix")" ]; }

for p in orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57 pellesc-5 pellesc-14; do
  run $p
  [ $? -eq 1 ] && grep -qE 'cannot download' "$t/log" && empty
  check $? "$p: missing file installs nothing"
done

for f in orangec-6.0.20.1.exe orangec-7.20.1.zip dm828c.zip dm857c.zip Setup-PellesC-v5.exe Setup-PellesC-v14.exe; do
  : >"$t/cache/$f"
done
for p in orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57 pellesc-5 pellesc-14; do
  DISPLAY=${DISPLAY:-:0} run $p
  [ $? -eq 1 ] && grep -qE 'no directory|no files' "$t/log" && empty
  check $? "$p: empty package installs nothing"
done

if [ "${1:-}" = --real ]; then
  set -- orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57
  for v in 4.5 5 6 7 8 9 10 11 12 13 14; do set -- "$@" pellesc-$v; done
  PREFIX="$t/opt" "$script" "$@" >"$t/log" 2>&1
  check $? "real installation"
  printf '#include <windows.h>\n#include <stdio.h>\nint main(void) { puts("built"); return 0; }\n' >"$t/hello.c"
  for p in orangecc-6.0:occ.exe orangecc-7.20:occ.exe digitalmars-8.28:dmc.exe digitalmars-8.57:dmc.exe; do
    d="$t/opt/${p%:*}"
    w="Z:$(printf %s "$d" | tr / '\\')"
    (cd "$t" && rm -f hello.exe &&
      env -i HOME="$HOME" PATH=/usr/bin:/bin WINEPREFIX="$t/wine" WINEDEBUG=-all \
        WINEDLLOVERRIDES='winemenubuilder.exe,mscoree,mshtml=d' ORANGEC="$w" WINEPATH="$w\\bin" \
        timeout 200 sh -c "wine '$d/bin/${p#*:}' hello.c && wine ./hello.exe" >"$t/cc.log" 2>&1
      grep -q '^built' "$t/cc.log")
    r=$?
    check $r "${p%:*}: compiles and runs"
    [ $r -eq 0 ] || tail -n 5 "$t/cc.log"
  done
  for v in 4.5 5 6 7 8 9 10 11 12 13 14; do
    d="$t/opt/pellesc-$v"
    w="Z:$(printf %s "$d" | tr / '\\')"
    # from 9 on cc.exe builds 64-bit programs
    case $v in 4.5 | [5-8]) arch=Win ;; *) arch=Win64 ;; esac
    (cd "$t" && rm -f hello.exe &&
      env -i HOME="$HOME" PATH=/usr/bin:/bin WINEPREFIX="$t/wine" WINEDEBUG=-all \
        WINEDLLOVERRIDES='winemenubuilder.exe,mscoree,mshtml=d' WINEPATH="$w\\bin" \
        INCLUDE="$w\\include;$w\\include\\Win" LIB="$w\\lib;$w\\lib\\$arch" \
        timeout 200 sh -c "wine '$d/bin/cc.exe' /Ze hello.c && wine ./hello.exe" >"$t/cc.log" 2>&1
      grep -q '^built' "$t/cc.log")
    r=$?
    check $r "pellesc-$v: compiles and runs"
    [ $r -eq 0 ] || tail -n 4 "$t/cc.log"
  done
fi

exit $fail
