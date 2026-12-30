#!/bin/sh
# Test scripts/install-mssdk.sh. With fake tools nothing is downloaded or
# unpacked: a package that yields no files, or a download that fails, must
# leave PREFIX empty. With the media in the cache and --real, install all
# downloaded packages into a scratch directory and compile with each.
#
#   usage: tests/install-mssdk.sh [--real]

set -u
here=$(cd "$(dirname "$0")" && pwd)
script=$here/../scripts/install-mssdk.sh
t=$(mktemp -d "${TMPDIR:-/tmp}/mssdk.XXXXXX") || exit 1
trap 'rm -rf "$t"' EXIT
fail=0
check() { if [ "$1" -eq 0 ]; then echo "ok   $2"; else echo "FAIL $2"; fail=1; fi; }

mkdir "$t/fake" "$t/cache" "$t/prefix"
for tool in 7z cabextract python3 sha256sum; do
  printf '#!/bin/sh\nexit 0\n' >"$t/fake/$tool"
done
printf '#!/bin/sh\nexit 22\n' >"$t/fake/curl"
chmod +x "$t/fake/"*
empty() { [ -z "$(ls -A "$t/prefix")" ]; }

for p in psdk2003 psdkwin71 dotnet20sdk vc2005express vc2008express; do
  PATH="$t/fake:$PATH" CACHE="$t/cache" PREFIX="$t/prefix" timeout 30 "$script" $p >"$t/log" 2>&1
  [ $? -eq 1 ] && grep -q 'cannot download' "$t/log" && empty
  check $? "$p: failed download installs nothing"

  : >"$t/cache/$p.img"; : >"$t/cache/$p.iso"; : >"$t/cache/$p.exe"
  PATH="$t/fake:$PATH" CACHE="$t/cache" PREFIX="$t/prefix" timeout 30 "$script" $p >"$t/log" 2>&1
  [ $? -eq 1 ] && grep -q 'no directory' "$t/log" && empty
  check $? "$p: empty package installs nothing"
done

if [ "${1:-}" = --real ]; then
  cache=${CACHE:-$HOME/Downloads/mssdk-cache}
  PREFIX="$t/opt" CACHE="$cache" "$script" psdk2003 psdkwin71 vc2005express vc2008express >"$t/log" 2>&1
  check $? "real installation"
  printf 'int main(void) { return 0; }\n' >"$t/hello.c"
  for p in psdkwin71 vc2005express vc2008express; do
    w="Z:$(printf %s "$t/opt/$p" | tr / '\\')"
    (cd "$t" && rm -f hello.exe &&
      env -i HOME="$HOME" PATH=/usr/bin:/bin WINEPREFIX="$t/wine" WINEDEBUG=-all \
        WINEDLLOVERRIDES='winemenubuilder.exe,mscoree,mshtml=d' INCLUDE="$w\\include" LIB="$w\\lib" \
        timeout 120 wine "$t/opt/$p/bin/cl.exe" /nologo hello.c >"$t/cl.log" 2>&1 && [ -f hello.exe ])
    check $? "$p: cl compiles and links"
    [ -f "$t/hello.exe" ] || head -n 5 "$t/cl.log"
  done
  [ -n "$(find "$t/opt/psdk2003/bin" -iname nmake.exe)" ]
  check $? "psdk2003: bin/nmake.exe"
fi

exit $fail
