# Shared by install-mssdk.sh and install-cc.sh, which source this file.
# They set NAME (for messages) and ALL (their packages) and define
# do_<package>, which fills "$stage" using "$work" for temporary files.

PREFIX=${PREFIX:-/opt}
# the media are large: prefer a download directory on the data disk
if [ -z "${CACHE:-}" ]; then
  CACHE=$HOME/Downloads/mssdk-cache
  [ -d /mnt/data/Downloads ] && CACHE=/mnt/data/Downloads/mssdk-cache
fi
SCRIPTDIR=$(cd "$(dirname "$0")" && pwd)

die() { echo "$NAME: $*" >&2; exit 1; }

# fetch FILE SHA256 URL: download into the cache unless it is there already
fetch() {
  if [ ! -f "$CACHE/$1" ]; then
    echo "downloading $1"
    curl -fL --retry 2 -o "$CACHE/$1.part" "$3" || {
      echo "$NAME: cannot download $3" >&2
      echo "$NAME: put the file at $CACHE/$1 and run again" >&2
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

# run_packages [-f] [package...]
run_packages() {
  force=
  while getopts fh opt; do
    case $opt in
      f) force=1 ;;
      *) sed -n '2,/^$/s/^# \{0,1\}//p' "$0"; exit 0 ;;
    esac
  done
  shift $((OPTIND - 1))
  [ $# -gt 0 ] || set -- $ALL

  for tool in $TOOLS; do
    command -v $tool >/dev/null || die "$tool is not installed"
  done
  for p in "$@"; do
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
      "do_$(printf %s "$p" | tr .- __)"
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
}
