#!/bin/sh
# usage: test_bintool.sh /path/to/bintool (needs TMPDIR, cc, binutils)
T=$1
D=$TMPDIR/test_bintool.$$
fail=0
mkdir -p "$D" || exit 1
trap 'rm -rf "$D"' EXIT

check() { # name expected actual
  if [ "$2" = "$3" ]; then echo "ok $1"; else echo "FAIL $1: '$2' != '$3'"; fail=1; fi
}

cat >"$D/a.c" <<'END'
const char marker[] = "bintoolmarker";
int answer(void) { return 42; }
extern int puts(const char*);
int main(void) { puts(marker); return answer(); }
END
${CC:-cc} -O1 -no-pie -o "$D/a" "$D/a.c" || exit 1

# a function at its address, offset and back
addr=0x$(nm "$D/a" | awk '$3=="answer"{print $1}')
off=$("$T" -a "$addr" "$D/a")
check offset2addr "$addr" "$("$T" -o "$off" "$D/a")"
set -- $("$T" -N -f answer "$D/a")
check cut-function-offset "$off" "$1"
"$T" -f answer "$D/a" >"$D/f"
dd if="$D/a" bs=1 skip=$(($1)) count=$(($2)) 2>/dev/null | cmp -s - "$D/f"
check cut-function-bytes 0 $?

# a section against objcopy
"$T" -C .text "$D/a" >"$D/s1"
objcopy -O binary --only-section=.text "$D/a" "$D/s2"
cmp -s "$D/s1" "$D/s2"
check cut-section 0 $?

# search for text and for hex bytes
set -- $("$T" -S bintoolmarker "$D/a")
check search-section .rodata "$2"
check search-offset bintoolmarker "$(dd if="$D/a" bs=1 skip=$(($1)) count=13 2>/dev/null)"
check search-hex "$1 $2" "$("$T" -S 0x62696e746f6f6c6d61726b6572 "$D/a")"
"$T" -S nothing-like-this-here-$$ "$D/a" >/dev/null 2>&1
check search-none 1 $?

# symbol filters
check undefined-only 0 "$("$T" -U "$D/a" | grep -v ' U ' | wc -l)"
check defined-only 0 "$("$T" -D "$D/a" | grep -c ' U ')"
check defined-main 1 "$("$T" -D "$D/a" | grep -c ' T main$')"

# the listing agrees with binlist where both exist
B=${T%/*}/binlist
if [ -x "$B" ]; then
  check binlist-symbols "$("$B" -y "$D/a")" "$("$T" -y "$D/a")"
  check binlist-imports "$("$B" -ide "$D/a")" "$("$T" -ide "$D/a")"
fi

# PE: headers are loaded at the image base, -R drops it
if command -v x86_64-w64-mingw32-gcc >/dev/null; then
  x86_64-w64-mingw32-gcc -O1 -o "$D/a.exe" "$D/a.c" || exit 1
  base=0x$(x86_64-w64-mingw32-objdump -p "$D/a.exe" | awk '$1=="ImageBase"{print $2}')
  check pe-header-addr "$(printf '0x%016x' $((base)))" "$("$T" -o 0 "$D/a.exe")"
  check pe-header-offset 0x0000000000000000 "$("$T" -a "$base" "$D/a.exe")"
  check pe-rva 0x0000000000000000 "$("$T" -R -o 0 "$D/a.exe")"
  set -- $("$T" -R -S bintoolmarker "$D/a.exe")
  off=$("$T" -R -a "$1" "$D/a.exe")
  check pe-search-rva bintoolmarker "$(dd if="$D/a.exe" bs=1 skip=$(($off)) count=13 2>/dev/null)"
fi

# header members against readelf
entry=$(readelf -h "$D/a" | awk '/Entry point/{print $NF}')
check elf-entry "$(printf '%016x' $((entry)))" "$("$T" -F "$D/a" | awk '$3=="e_entry"{print $4}')"

# segments, dynamic entries, interpreter and section info against readelf
check elf-segments "$(readelf -h "$D/a" | awk '/Number of program headers/{print $NF}')" "$("$T" -l "$D/a" | wc -l)"
check elf-interp "$(readelf -l "$D/a" | sed -n 's/.*interpreter: \(.*\)]/\1/p')" "$("$T" -I "$D/a" | cut -c3-)"
check elf-needed "$(readelf -d "$D/a" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')" "$("$T" -Y "$D/a" | awk '$3=="NEEDED"{print $4}')"
check elf-text-info PROGBITS "$("$T" -V "$D/a" | awk '$2==".text"{print $3}')"
check elf-text-flags 'ALLOC EXECINSTR' "$("$T" -V "$D/a" | awk '$2==".text"{print $6, $7}')"
printf 'int f(void) { return 0; }\n' >"$D/so.c"
gcc -shared -fPIC -Wl,-soname,libx.so.7 -o "$D/libx.so" "$D/so.c" || exit 1
check elf-soname libx.so.7 "$("$T" -L "$D/libx.so" | cut -c3-)"

text=$("$T" -s -r 10 "$D/a" | awk '$NF==".text"')
end=$("$T" -s -w -r 10 "$D/a" | awk '$NF==".text"{print $3}')
check section-range "$(echo "$text" | awk '{print $2 + $3}')" "$end"

# records against readelf, and COFF aux entries and line numbers of an object
check elf-records "$(readelf -sW "$D/a" | grep -c '^ *[0-9]*:')" "$("$T" -k "$D/a" | grep -c '^K')"
if command -v i686-w64-mingw32-gcc >/dev/null; then
  i686-w64-mingw32-gcc -c -o "$D/c.obj" "$D/so.c" || exit 1
  check coff-file-aux so.c "$("$T" -k "$D/c.obj" | awk '$2=="file_name"{print $4}')"
  check coff-section-aux yes "$("$T" -k "$D/c.obj" | awk '$2=="number_of_relocations"{f=1} END{print f?"yes":"no"}')"
  check coff-sclass STATIC "$("$T" -k "$D/c.obj" | awk '$NF==".text"{print $8; exit}')"
fi

# line numbers: a COFF object with one section of four bytes and two entries
python3 - "$D/ln.obj" <<'EOT'
import struct, sys
head = struct.pack("<HHIIIHH", 0x14c, 1, 0, 76, 1, 0, 0)
sect = struct.pack("<8sIIIIIIHHI", b".text", 0, 0, 4, 60, 0, 64, 0, 2, 0x60000020)
lines = struct.pack("<IHIH", 0, 0, 2, 7)
sym = struct.pack("<8sIhHBB", b"main", 0, 1, 0x20, 2, 0)
open(sys.argv[1], "wb").write(head + sect + b"\x90" * 4 + lines + sym + struct.pack("<I", 4))
EOT
check coff-line-function main "$("$T" -j "$D/ln.obj" | awk '$3==0{print $6}')"
check coff-line-offset '7 0000000000000002 000000000000003e' "$("$T" -j "$D/ln.obj" | awk '$3==7{print $3, $4, $5}')"
if command -v nasm >/dev/null; then
  printf 'section .text\nglobal f\nextern g\nf: call g\nret\n' >"$D/o.asm"
  nasm -f obj -o "$D/o.obj" "$D/o.asm" || exit 1
  check omf-names 'f g' "$(echo $("$T" -k "$D/o.obj" | awk '$1=="A" && ($4=="f" || $4=="g"){print $4}'))"
  check omf-number 1 "$("$T" -k -r 10 "$D/o.obj" | awk '$8=="COMENT"{print $2; exit}')"
fi

# PE: optional header, data directories, export directory and ordinals
if command -v x86_64-w64-mingw32-gcc >/dev/null; then
  echo '__declspec(dllexport) int exported(void) { return 1; }' >"$D/l.c"
  x86_64-w64-mingw32-gcc -shared -O1 -o "$D/l.dll" "$D/l.c" || exit 1
  base=0x$(x86_64-w64-mingw32-objdump -p "$D/l.dll" | awk '$1=="ImageBase"{print $2}')
  check pe-image-base "$(printf '%016x' $((base)))" "$("$T" -O "$D/l.dll" | awk '$3=="image_base"{print $4}')"
  check pe-optional-only 0 "$("$T" -O "$D/l.dll" | grep -vc '^F optional ')"
  check pe-dll-name l.dll "$("$T" -E "$D/l.dll" | awk '$3=="name"{print $5}')"
  check pe-soname l.dll "$("$T" -L "$D/l.dll" | cut -c3-)"
  check pe-directories 16 "$("$T" -T "$D/l.dll" | wc -l)"
  check pe-export-ordinal @1 "$("$T" -e "$D/l.dll" | awk '$3=="exported"{print $4}')"
  want=$(x86_64-w64-mingw32-objdump -p "$D/a.exe" | awk '$NF=="puts" && NF>=3 {print $(NF-1); exit}')
  got=$("$T" -i "$D/a.exe" | awk '$3=="puts"{print $4}')
  check pe-import-hint "${want:-none}" "$got"
fi

# Windows COFF: a bigobj lists the same symbols, ARM64EC is accepted
if command -v x86_64-w64-mingw32-gcc >/dev/null; then
  echo 'int g = 1; static int s(void) { return g; } int f(void) { return s(); }' >"$D/w.c"
  x86_64-w64-mingw32-gcc -c -o "$D/n.obj" "$D/w.c" || exit 1
  x86_64-w64-mingw32-gcc -Wa,-mbig-obj -c -o "$D/big.obj" "$D/w.c" || exit 1
  check coff-bigobj-symbols "$("$T" -y "$D/n.obj")" "$("$T" -y "$D/big.obj")"
  check coff-bigobj-sections "$("$T" -s "$D/n.obj" | wc -l)" "$("$T" -s "$D/big.obj" | wc -l)"
  if command -v clang >/dev/null && clang --target=arm64ec-pc-windows-msvc -c -o "$D/ec.obj" "$D/w.c" 2>/dev/null; then
    check coff-arm64ec 'H COFF 64' "$("$T" -H "$D/ec.obj")"
  fi
fi

# Microchip COFF of both versions, and a linked file; addresses are in bytes
if command -v gpasm >/dev/null && command -v gplink >/dev/null; then
  printf '\tlist p=16f877a\n\tglobal start, myfunc\nprog\tcode\nstart\n\tmovlw 1\n\tnop\n\tcall myfunc\n\tgoto start\nmyfunc\n\tretlw 0\n\tend\n' >"$D/m.asm"
  (cd "$D" && gpasm -c -o m.o m.asm && gpasm -C -c -o m1.o m.asm && gplink -c -o m.cof m.o) >/dev/null 2>&1 || exit 1
  for f in m.o m1.o m.cof; do
    check "microchip-$f-symbols" 'T start T myfunc' "$(echo $("$T" -y "$D/$f" | awk '$4=="start" || $4=="myfunc"{print $3, $4}'))"
    check "microchip-$f-address" 0000000000000008 "$("$T" -y "$D/$f" | awk '$4=="myfunc"{print $2}')"
    check "microchip-$f-lines" '0000000000000000 0000000000000002 0000000000000004 0000000000000006 0000000000000008' "$(echo $("$T" -j "$D/$f" | awk '{print $4}'))"
    check "microchip-$f-function" ' 00 34' "$("$T" -f myfunc "$D/$f" | od -An -tx1)"
  done
fi

exit $fail
