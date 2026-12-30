# Building c-utils with OrangeC, Digital Mars and Pelles C

What it took so far to build genmakefile itself with OrangeCC 6.0 (`occ`,
`omake`), Digital Mars C++ 8.28 (`dmc`, `MAKE`) and Pelles C 9 (`cc`,
`pomake`) under wine, with makefiles written by genmakefile. The make programs
are described in [make-compat.md](make-compat.md). The compilers are installed
by `scripts/install-cc.sh`.

State on 2026-12-30: **none of the three has linked `genmakefile.exe` yet**.
See the TODO entry `genmakefile-old-compilers-build`.

## Generating the makefiles

Run genmakefile inside the build directory and give `-o Makefile`, without
`-d` or `-O`:

    cd build/orangecc-6.0
    genmakefile -s windows -t occ -m omake -o Makefile $MODULES ../../src/genmakefile

`-t dmc -m make` is used in `build/digitalmars-8.28` and
`-t pocc -m pomake` in `build/pellesc-9`. `$MODULES` is:

    cpp ini debug set env sig case errmsg strarray dlist slist walk dirlist
    arena path strlist hashmap hmap stralloc buffer mmap unix open scan fmt
    byte str array safemult alloc json charbuf io ndelay socket iarray uint16
    utf8 seek uint64 uint32 taia tai

each as `../../lib/<name>`.

## Running them under wine

`WINEPATH` holds the `bin` directory of the toolchain. OrangeC needs
`ORANGEC`, Pelles C needs `PELLESC` and
`INCLUDE=Z:\opt\pellesc-9\include;Z:\opt\pellesc-9\include\Win`.

- `omake` finds `Makefile` by itself. `omake -f Makefile`, with a space, does
  nothing and exits 0; write `/fMakefile`.
- `MAKE` and `pomake` take `-f Makefile`.
- A build takes several minutes. Pelles C is the slowest, a first build of
  genmakefile does not finish within 500 seconds.

## The make programs

- `omake`: a prerequisite with `/` in its path is not found, so the
  makefile uses `\` everywhere.
- DM `MAKE`: a line starting with `include` is an include directive, also
  `includes.obj:`. File names are not case sensitive, so genmakefile writes
  `Includes.obj:`.
- DM `MAKE`: a command line with more than 127 characters of arguments fails
  with `command line too long`, unless the recipe starts with `*`. The
  arguments then go through the variable `_CMDLINE` and the program is called
  as `lib @_CMDLINE`.
- DM `LIB`: it reads a `-` in a bare member name as an operator. Such a name
  is quoted: `\"a-b.obj\"` on a normal command line, `"a-b.obj"` through
  `_CMDLINE`, where nothing removes the backslash.
- DM `LIB`: `-+` on a new library warns `not found, can't delete or extract
  it`. This is harmless.

## OrangeC 6.0

- No `FindFirstFileExW`, `FILE_ATTRIBUTE_REPARSE_POINT`, `FILE_GENERIC_*`,
  `shlwapi.h`, `sys/socket.h`, `sys/uio.h` or `winsock2.h`.
- `fd_set`, `struct timeval` and `FIONBIO` need `<winsock.h>`.
- `__alignof__(type)` and the statement expression macros of
  `lib/rangecheck.h` give `Invalid use of type`.
- `<sys/types.h>` has `ssize_t`.

## Digital Mars 8.28

- No `inline`, only `__inline`: the makefile passes `-Dinline=__inline`.
- C89 declaration order only, also in a `for` statement. `-A99` does not
  change this.
- `Internal error: cgcod 1402` in `lib/fmt/fmt_double.c` with `-o` or
  `-o+space`: caused by conversions between `double` and `uint64`. Going
  through `int64` avoids it.
- `<sys/types.h>` has neither the types of `<stdint.h>` nor `ssize_t`.
- No `FINDEX_INFO_LEVELS` or `INVALID_FILE_ATTRIBUTES`.

## Pelles C 9

- `<sys/time.h>` must be included before `<winsock.h>`, which `<windows.h>`
  pulls in.
- No `intsafe.h`, although `-Ze` defines `_MSC_VER`.
- Returning or assigning a pointer as a `bool` is an error (`#2060`,
  `#2168`).

## Source rules that follow

For code that these compilers build:

- declarations before the first statement of a block, none in `for`
- compare a pointer with `NULL` to make a `bool` of it
- no GNU statement expressions, `__alignof__` or `\e`
- `add_of()` and `sub_of()` of `lib/rangecheck.h` work with unsigned operands
  only on these three
