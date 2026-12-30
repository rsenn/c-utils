#!/bin/sh
# Install free Windows C compilers, an old and a current version of each,
# under $PREFIX/<package-name>, each with a bin/ directory.
#
#   usage: install-cc.sh [-f] [package...]
#
#     -f        replace an existing $PREFIX/<package-name>
#     package   orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57
#               pellesc-4.5 pellesc-5 pellesc-6 ... pellesc-14
#               (default: the orangecc and digitalmars ones, pellesc-5 and
#               pellesc-14)
#
#   PREFIX  target directory, default /opt
#   CACHE   downloaded files, default /mnt/data/Downloads/mssdk-cache, or
#           ~/Downloads/mssdk-cache without /mnt/data/Downloads
#   DOWNLOADS  the Setup-PellesC-v<version>.exe installers, default ~/Downloads
#
# Needs curl and unzip; orangecc-6.0 and Pelles C need wine. Pelles C is
# installed unattended when xvfb-run and xdotool are there.
# To compile a Windows program with its cc.exe give /Ze and set INCLUDE to
# include;include\Win and LIB to lib;lib\Win (up to 8) or lib;lib\Win64 (from
# 9 on, which builds 64-bit programs).

set -eu

NAME=install-cc
PELLES="4.5 5 6 7 8 9 10 11 12 13 14"
ALL="orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57"
for v in $PELLES; do ALL="$ALL pellesc-$v"; done
TOOLS="curl unzip"
OCC=https://github.com/LADSoft/OrangeC/releases/download
DM=http://ftp.digitalmars.com/Digital_Mars_C++/Patch
. "$(dirname "$0")/install-lib.sh"

# winrun EXE ARG...: run it in a wine prefix that is thrown away afterwards
winrun() {
  command -v wine >/dev/null || die "wine is not installed"
  env -i HOME="$HOME" PATH="$PATH" DISPLAY="${DISPLAY:-}" XAUTHORITY="${XAUTHORITY:-}" \
    WINEPREFIX="$work/wine" WINEDEBUG=-all WINEDLLOVERRIDES='winemenubuilder.exe,mscoree,mshtml=d' \
    ANSWER="${answer:-}" ${run:-} sh -c 'wine "$@" & w=$!
      while [ -n "$ANSWER" ] && kill -0 $w 2>/dev/null; do
        xdotool search --name "$ANSWER" windowfocus key n >/dev/null 2>&1
        sleep 2
      done
      wait $w; r=$?; wineserver -w; exit $r' sh "$@"
}

# winpath PATH: the same directory as wine sees it
winpath() { printf 'Z:%s' "$1" | tr / '\\'; }

do_orangecc_6_0() {
  fetch orangec-6.0.20.1.exe 9fc868e0fd8626935cf5a49a7dfa0406ed07ceb145266ac505d586af83ca5cef "$OCC/V6.0.20.1/occ60201.exe"
  [ -n "${DISPLAY:-}" ] || die "its installer needs a display (try xvfb-run)"
  winrun "$CACHE/orangec-6.0.20.1.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- \
    "/DIR=$(winpath "$work/files")"
  [ -d "$work/files" ] || die "the installer wrote no files"
  cp -R "$work/files/." "$stage/"
}

do_orangecc_7_20() {
  fetch orangec-7.20.1.zip 52ad7e8cbf204624a21dc26fc16bfd921f777a8b9f0757eb348ee05d64771500 \
    "$OCC/Orange-C-v7.20.1/ZippedBinaries7201.zip"
  unzip -q "$CACHE/orangec-7.20.1.zip" -d "$work/files"
  src=$(subdir "$work/files" '*/orangec')
  merge "$src" "$stage"
}

# digitalmars VERSION SHA256
digitalmars() {
  fetch "$1.zip" "$2" "$DM/$1.zip"
  unzip -q "$CACHE/$1.zip" -d "$work/files"
  src=$(subdir "$work/files" '*/dm')
  merge "$src" "$stage"
}

do_digitalmars_8_28() { digitalmars dm828c 76fd75c1be815507467ab03b3f0f071de74b39a766214f44e5ee614c8d264acd; }
do_digitalmars_8_57() { digitalmars dm857c e561cc64c963b36c83e102c5dc507158fe684456c6e2b3e7aebc0e2b1a11f4ff; }

# pellesc VERSION SHA256: the installer runs silently and writes to /D=
pellesc() {
  f=Setup-PellesC-v$1.exe
  CACHE=${DOWNLOADS:-$HOME/Downloads}
  case $1 in
    *.5) n=${1%.5}50 ;;
    *) n=${1}00 ;;
  esac
  fetch "$f" "$2" "https://pellesc.se/$n/setup.exe"
  # some versions ask "run the IDE now?" even with /S: on a private display
  # xdotool answers no, on yours you do
  run= answer=
  if command -v xvfb-run >/dev/null && command -v xdotool >/dev/null; then
    run='timeout 600 xvfb-run -a' answer='^Pelles C Setup'
  fi
  [ -n "$run${DISPLAY:-}" ] || die "its installer needs a display, or xvfb-run and xdotool"
  winrun "$CACHE/$f" /S "/D=$(winpath "$work/files")"
  # 5 to 8 ignore /D= and write below Program Files
  src=$work/files
  [ -d "$src" ] || src=$(subdir "$work/wine/drive_c" '*/Program Files*/PellesC')
  merge "$src" "$stage"
  rm -f "$stage/uninst.exe"
}

do_pellesc_4_5() { pellesc 4.5 50371a3f0b7467b3b29e376055087e1f69bca2e957c6ca24c8906710eb43b3af; }
do_pellesc_5() { pellesc 5 a45556644ec75b71e88f574ad9ef76f0dab82073c8a68d990236aff1eddbec89; }
do_pellesc_6() { pellesc 6 d6def87ac5f503167b15736fa9f214a3a5c3a3a9658932def044f53b3c62ae43; }
do_pellesc_7() { pellesc 7 7338fb607f455eb6f853da1d18fb551d2e716f72b6c15f4f723a779c8a4fd1ef; }
do_pellesc_8() { pellesc 8 f2a236cfc8a62da6b6a6cfe9b8a6e5230f9e052a01574649abab51e1cef5a153; }
do_pellesc_9() { pellesc 9 31e5f43311377a819cdda7452fc9e3470f961de63777806627705b7bc2441458; }
do_pellesc_10() { pellesc 10 06fe449f3b14e808171d9b9833dc54f47a10a7543f9910f285f3c7b7f2c014e9; }
do_pellesc_11() { pellesc 11 a8ae79f0e340e4c0cec0869dd72fcd875496acc470174aed8eb377eab8bbce96; }
do_pellesc_12() { pellesc 12 163ee1c05a6dd4fcd05128ac8e6684ae05f900c886ee0ca0a46d3343bd1bd3ad; }
do_pellesc_13() { pellesc 13 84e586d1fca7b9fec55bd294a103af16a045d1df1bcb77a3f4fdf13d8f239141; }
do_pellesc_14() { pellesc 14 a012c56283bcb8983bc4ed5a57c16043bcf6e4fbcddc9708a2a1410c91d70463; }

[ $# -gt 0 ] && [ "$*" != -f ] ||
  set -- "$@" orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57 \
    pellesc-5 pellesc-14
run_packages "$@"
