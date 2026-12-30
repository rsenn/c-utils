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
#   CACHE   downloaded media, default /mnt/data/Downloads/mssdk-cache, or
#           ~/Downloads/mssdk-cache without /mnt/data/Downloads
#
# Needs curl, 7z, cabextract, python3.

set -eu

NAME=install-mssdk
ALL="psdk2003 psdkwin71 dotnet20sdk vc2005express vc2008express"
TOOLS="curl 7z cabextract python3"
MS=https://download.microsoft.com/download
. "$(dirname "$0")/install-lib.sh"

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

run_packages "$@"
