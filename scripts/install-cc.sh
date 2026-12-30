#!/bin/sh
# Install free Windows C compilers, an old and a current version of each,
# under $PREFIX/<package-name>, each with a bin/ directory.
#
#   usage: install-cc.sh [-f] [package...]
#
#     -f        replace an existing $PREFIX/<package-name>
#     package   orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57
#               pellesc-old pellesc-new
#               (default: all but Pelles C)
#
#   PREFIX  target directory, default /opt
#   CACHE   downloaded files, default ~/Downloads/mssdk-cache
#
# Needs curl and unzip; orangecc-6.0 and Pelles C need wine.
#
# Pelles C is not downloaded: put an installer at $CACHE/pellesc-old.exe or
# $CACHE/pellesc-new.exe. Its window opens in a temporary wine prefix; keep
# the suggested directory.

set -eu

NAME=install-cc
ALL="orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57 pellesc-old pellesc-new"
TOOLS="curl unzip"
OCC=https://github.com/LADSoft/OrangeC/releases/download
DM=http://ftp.digitalmars.com/Digital_Mars_C++/Patch
. "$(dirname "$0")/install-lib.sh"

# winrun EXE ARG...: run it in a wine prefix that is thrown away afterwards
winrun() {
  command -v wine >/dev/null || die "wine is not installed"
  env -i HOME="$HOME" PATH="$PATH" DISPLAY="${DISPLAY:-}" XAUTHORITY="${XAUTHORITY:-}" \
    WINEPREFIX="$work/wine" WINEDEBUG=-all WINEDLLOVERRIDES='winemenubuilder.exe,mscoree,mshtml=d' \
    wine "$@"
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

# pellesc FILE: there is no checksum to compare with, so it is only shown
pellesc() {
  [ -f "$CACHE/$1" ] || die "no installer at $CACHE/$1"
  sha256sum "$CACHE/$1"
  [ -n "${DISPLAY:-}" ] || die "its installer needs a display"
  winrun "$CACHE/$1"
  src=$(subdir "$work/wine/drive_c" '*/Program Files*/PellesC')
  merge "$src" "$stage"
}

do_pellesc_old() { pellesc pellesc-old.exe; }
do_pellesc_new() { pellesc pellesc-new.exe; }

[ $# -gt 0 ] && [ "$*" != -f ] ||
  set -- "$@" orangecc-6.0 orangecc-7.20 digitalmars-8.28 digitalmars-8.57
run_packages "$@"
