#!/bin/sh
# Install old Microsoft SDKs and compilers under $PREFIX/<package-name>,
# unpacked straight from the installation media: no wine prefix, no installer,
# no registry entries.
#
#   usage: install-mssdk.sh [-f] [package...]
#
#     -f        replace an existing $PREFIX/<package-name>
#     package   psdk2003 psdkwin71 dotnet20sdk vc2005express vc2008express
#               (default: all of them)
#
#   PREFIX  target directory, default /opt
#   CACHE   downloaded media, default ~/Downloads/mssdk-cache
#
# Needs curl, 7z, cabextract, python3.

set -eu

PREFIX=${PREFIX:-/opt}
CACHE=${CACHE:-$HOME/Downloads/mssdk-cache}
SCRIPTDIR=$(cd "$(dirname "$0")" && pwd)
ALL="psdk2003 psdkwin71 dotnet20sdk vc2005express vc2008express"
MS=https://download.microsoft.com/download

die() { echo "install-mssdk: $*" >&2; exit 1; }

# fetch FILE SHA256 URL: download into the cache unless it is there already
fetch() {
  if [ ! -f "$CACHE/$1" ]; then
    echo "downloading $1"
    curl -fL --retry 2 -o "$CACHE/$1.part" "$3" || {
      echo "install-mssdk: cannot download $3" >&2
      echo "install-mssdk: put the file at $CACHE/$1 and run again" >&2
      return 1
    }
    mv "$CACHE/$1.part" "$CACHE/$1"
  fi
  echo "$2  $CACHE/$1" | sha256sum -c --quiet - || die "$CACHE/$1: wrong checksum"
}

# unmsi OUTDIR MSI...
unmsi() {
  out=$1
  shift
  for m; do python3 -I "$SCRIPTDIR/msi-extract.py" "$m" "$out"; done
}

# subdir TOP PATTERN: the one directory below TOP whose path matches PATTERN
subdir() {
  d=$(find "$1" -type d -ipath "$2" -print | head -n 1)
  [ -n "$d" ] || die "no directory $2 in the unpacked files"
  printf '%s\n' "$d"
}

# merge SRC DST: copy SRC into DST, the top level bin, include and lib in lower
# case; files already there are kept
merge() {
  # an empty source would be the root directory
  case ${1:-} in "$work"/?* | "$stage"/?*) ;; *) die "merge: bad source '${1:-}'" ;; esac
  [ -d "$1" ] && [ -d "$2" ] || die "merge: not a directory"
  for e in "$1"/*; do
    n=${e##*/}
    case $(printf %s "$n" | tr A-Z a-z) in
      bin | include | lib) n=$(printf %s "$n" | tr A-Z a-z) ;;
    esac
    if [ -d "$e" ]; then
      mkdir -p "$2/$n"
      cp -R --update=none "$e/." "$2/$n/"
    else
      cp --update=none "$e" "$2/$n"
    fi
  done
}

# vcroot VSDIR DST: the compiler tree, with the debug database DLLs of the IDE
# next to cl.exe
vcroot() {
  vc=$(subdir "$1" '*/VC')
  merge "$vc" "$2"
  find "$1" -ipath '*/Common7/IDE/mspdb*' -exec cp --update=none {} "$2/bin/" \;
}

do_psdk2003() {
  fetch psdk2003.img 7ef138b07a8ed2e008371d8602900eb68e86ac2a832d16b53f462a9e64f24d53 \
    "$MS/7/5/e/75ec7f04-4c8c-4f38-b582-966e76602643/5.2.3790.1830.15.PlatformSDK_Svr2003SP1_rtm.img"
  7z x -y -o"$work/media" "$CACHE/psdk2003.img" >/dev/null
  unmsi "$work/files" "$work/media/Setup/PSDK-x86.msi"
  src=$(subdir "$work/files" '*/Microsoft Platform SDK')
  merge "$src" "$stage"
}

do_psdkwin71() {
  fetch psdkwin71.iso 27cb38f76095c0acb9b558109f8693b39cbceb796856c15bd575f9e9d0b316c3 \
    "$MS/F/1/0/F10113F5-B750-4969-A255-274341AC6BCE/GRMSDK_EN_DVD.iso"
  7z x -y -o"$work/media" "$CACHE/psdkwin71.iso" >/dev/null
  for c in vc_stdx86 WinSDKBuild WinSDKWin32Tools WinSDKTools; do
    unmsi "$work/files" "$work/media/Setup/$c"/*.msi
  done
  src=$(subdir "$work/files" '*/Microsoft Visual Studio 10.0')
  vcroot "$src" "$stage"
  src=$(subdir "$work/files" '*/Microsoft SDKs/Windows/v7.1')
  merge "$src" "$stage"
}

do_dotnet20sdk() {
  fetch dotnet20sdk.exe 1d7337bfbb2c65f43c82d188688ce152af403bcb67a2cc2a3cc68a580ecd8200 \
    "https://web.archive.org/web/20111102051348id_/$MS/c/4/b/c4b15d7d-6f37-4d5a-b9c6-8f07e7d46635/setup.exe"
  cabextract -q -d "$work/media" "$CACHE/dotnet20sdk.exe"
  unmsi "$work/files" "$work/media"/*.msi
  src=$(subdir "$work/files" '*/SDK/v2.0')
  merge "$src" "$stage"
}

do_vc2005express() {
  fetch vc2005express.iso 5ae700d0285d94ec6df23828c7dc9f5634cd250363bed72e486916af22ff9545 \
    "$MS/A/9/1/A91D6B2B-A798-47DF-9C7E-A97854B7DD18/VC.iso"
  7z x -y -o"$work/media" "$CACHE/vc2005express.iso" Ixpvc.exe >/dev/null
  cabextract -q -d "$work/setup" "$work/media/Ixpvc.exe"
  unmsi "$work/files" "$work/setup/vcsetup.msi"
  src=$(subdir "$work/files" '*/Microsoft Visual Studio 8')
  vcroot "$src" "$stage"
}

do_vc2008express() {
  fetch vc2008express.iso 632318ef0df5bad58fcb99852bd251243610e7a4d84213c45b4f693605a13ead \
    "$MS/8/B/5/8B5804AD-4990-40D0-A6AA-CE894CBBB3DC/VS2008ExpressENUX1397868.iso"
  7z x -y -o"$work/media" "$CACHE/vc2008express.iso" VCExpress/Ixpvc.exe \
    'VCExpress/WCU/WinSDK/*' >/dev/null
  cabextract -q -d "$work/setup" "$work/media/VCExpress/Ixpvc.exe"
  unmsi "$work/files" "$work/setup/vs_setup.msi"
  src=$(subdir "$work/files" '*/Microsoft Visual Studio 9.0')
  vcroot "$src" "$stage"
  # Windows SDK 6.0A: Win32 headers, import libraries and tools
  for e in Build Exp32Tools ExpTools; do
    cabextract -q -d "$work/$e" "$work/media/VCExpress/WCU/WinSDK/WinSDK_$e.exe"
  done
  unmsi "$work/sdk" "$work/Build/VistaClientHeadersLibs-x86.msi" \
    "$work/Exp32Tools/VistaClientExpressTools-x86.msi" \
    "$work/ExpTools/WinSDK_Exptoolsm_x86.msi"
  src=$(subdir "$work/sdk" '*/Microsoft SDKs/Windows/v6.0A')
  merge "$src" "$stage"
}

force=
while getopts fh opt; do
  case $opt in
    f) force=1 ;;
    *) sed -n '2,/^$/s/^# \{0,1\}//p' "$0"; exit 0 ;;
  esac
done
shift $((OPTIND - 1))
[ $# -gt 0 ] || set -- $ALL

for tool in curl 7z cabextract python3; do
  command -v $tool >/dev/null || die "$tool is not installed"
done
for p; do
  case " $ALL " in *" $p "*) ;; *) die "unknown package $p" ;; esac
done

mkdir -p "$CACHE" "$PREFIX"
work= stage=
trap 'rm -rf ${work:+"$work"} ${stage:+"$stage"}' EXIT
trap 'exit 1' INT TERM

failed=
for p; do
  dest=$PREFIX/$p
  if [ -e "$dest" ] && [ -z "$force" ]; then
    echo "$dest exists, skipped (-f replaces it)"
    continue
  fi
  echo "== $p"
  work=$(mktemp -d "$CACHE/work.XXXXXX")
  stage=$(mktemp -d "$PREFIX/.$p.XXXXXX")
  # A package that fails does not stop the others. The subshell must not be part
  # of a && or || list or an if, where the shell ignores set -e.
  set +e
  (
    set -e
    do_$p
    [ -d "$stage/bin" ] || die "$p: no bin/ directory"
  )
  rc=$?
  set -e
  if [ $rc -eq 0 ]; then
    chmod 755 "$stage"
    rm -rf "$dest"
    mv "$stage" "$dest"
    echo "installed $dest"
  else
    failed="$failed $p"
    rm -rf "$stage"
  fi
  rm -rf "$work"
  work= stage=
done
[ -z "$failed" ] || die "failed:$failed"
