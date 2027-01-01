# binfmt -- one reader for ELF, PE, COFF, OMF and Mach-O

`lib/binfmt.h` reads the five object and executable formats through one set of
records, so a program does not need to know which one it was given. It sits on
top of `lib/{elf,pe,coff,omf,macho}`, which keep everything that is specific to
one format. It is a reader only.

State of 2027-01-01.

## Using it

```c
binfmt_file bf;
binfmt_section s;
size_t cursor = 0;

if(!binfmt_open(&bf, path)) {
  while(binfmt_next_section(&bf, &cursor, &s) == 1) {
    /* s.name, s.addr, s.size, s.offset, s.filesize, s.flags */
  }

  binfmt_close(&bf);
}
```

- `binfmt_open()` maps a file, `binfmt_init()` takes an image already in memory
  and `binfmt_close()` unmaps what `binfmt_open()` mapped.
- `binfmt_init_elf()`, `_pe()`, `_coff()`, `_omf()` and `_macho()` accept one
  format each, so a single-format program links none of the others.
- Every list is read with a cursor that starts at 0. The result is 1 for a
  record, 0 at the end and -1 with `ENOSYS` when the format has no such list.
- `binfmt_interp()` and `binfmt_soname()` return 1 or 0.
- Names are `strview`s into the image. They are not NUL terminated.
- Nothing is allocated. The caller owns the `binfmt_file` and every record.

## What each format provides

| Function | ELF | PE | COFF | OMF | Mach-O |
|---|---|---|---|---|---|
| `binfmt_next_section` | yes | yes | yes | `SEGDEF` | yes |
| `binfmt_next_symbol` | yes | yes | yes | `PUBDEF`, `EXTDEF` | yes |
| `binfmt_next_needed` | yes | yes | -- | -- | yes |
| `binfmt_next_import` | yes | yes | -- | -- | yes |
| `binfmt_next_export` | yes | yes | -- | -- | yes |
| `binfmt_next_field` (header members) | yes | yes | yes | -- | yes |
| `binfmt_next_directory` | -- | yes | -- | -- | -- |
| `binfmt_next_segment` | yes | -- | -- | -- | yes |
| `binfmt_next_dynamic` | yes | -- | -- | -- | -- |
| `binfmt_next_record` | symbols | COFF symbols | symbols | records | load commands |
| `binfmt_next_aux` | -- | yes | yes | names | -- |
| `binfmt_next_line` | -- | yes | yes | -- | -- |
| `binfmt_interp` | yes | -- | -- | -- | yes |
| `binfmt_soname` | yes | yes | -- | -- | yes |
| `binfmt_section_typename` | yes | -- | -- | -- | -- |
| `binfmt_section_flagname` | yes | yes | yes | -- | -- |

`binfmt_addr2offset()` and `binfmt_offset2addr()` translate between loaded
addresses and file positions through the sections.

## Per-format notes

### ELF

- Only files in the byte order of the host are accepted.
- Sections, symbols, imports and exports come from the section header table. A
  file without one still has segments, dynamic entries, the interpreter and the
  needed libraries, which come from the program headers.
- Symbols are read from `.symtab`, or from `.dynsym` when there is no
  `.symtab`. Section and file symbols are left out.
- Imports and exports come from `.dynsym`. An import has no library name,
  because ELF does not say which library provides a symbol. A version after
  `@` is cut off.
- `binfmt_next_record` lists both symbol tables completely.

### PE

- Section and symbol addresses include the image base, which is also in
  `binfmt_file.base`.
- Long section names such as `/4` are resolved from the COFF string table.
- Symbols come from the COFF symbol table, so a stripped image has none.
- Only named exports are listed. Exports by ordinal alone are missing. A
  forwarder has value 0 and the flag `BINFMT_UNDEF`.
- Imports carry the library, and the name with its hint or the ordinal.
  Delay-load imports are not read.

### COFF

- Accepted machines: i386, ARMNT, AMD64, ARM64, ARM64EC, ARM64X and the two
  Microchip types `0x1234` (old) and `0x1240`.
- Windows bigobj files (`-mbig-obj`, `/bigobj`) are read like other objects.
- Microchip program memory is addressed in words, except on the PIC18.
  Section addresses, symbol values and line entries of code are given in
  bytes, so a PIC14 address is twice the one in a `gplink` map file.
- A Microchip line entry names the source file. The list marker classes
  (`.eof`, `.list`) are left out of the symbols.
- Link-time optimisation objects (LLVM bitcode) and `.lib` archives are not
  COFF and are refused.

### OMF

- Only the first module of a file is read, also for a library.
- A section is a `SEGDEF` record. Its flags follow from the class name. The
  data is spread over `LEDATA` records, so `offset` and `filesize` are 0.
- Symbols have no size.

### Mach-O

- Only thin files in the byte order of the host. Fat files are not read.
- An object file has one unnamed segment with all permissions, so there a
  section without instructions reads as writable.
- Imports are the undefined external symbols. With two-level namespaces they
  name their dylib.
- Exports are the defined external symbols of the symbol table, without private
  externals. The export trie is not read.
- Section names come without the segment name.
- `binfmt_next_record` names older load commands only. `LC_BUILD_VERSION`, for
  example, shows without a name.

## Tools

| Tool | Purpose |
|---|---|
| `bintool` | lists, searches and cuts all five formats |
| `binlist` | the plain listing: header, sections, symbols, needed, imports, exports |
| `bincut` | writes the headers, one section or one function to stdout |

`bintool -h` lists the options. The default is `-Hsy`.

| Options | Output |
|---|---|
| `-H -s -y -D -U` | header, sections, symbols, defined only, undefined only |
| `-n -i -e` | needed libraries, imports, exports |
| `-F -O -E -T` | file header, optional header, PE export directory, PE data directories |
| `-l -Y -I -L` | segments, dynamic entries, interpreter, library name |
| `-V -k -j` | section type and flags, all records, line numbers |
| `-o OFF`, `-a ADDR` | address of a file offset, file offset of an address |
| `-S BYTES` | offsets of a text or of `0xHEX` bytes |
| `-R -r -w` | relative to the image base, radix, section ends |
| `-P`, `-C NAME`, `-f SYMBOL`, `-N` | cut headers, section or function, or print where it is |

To disassemble one function:

```sh
bintool -f main a.out | ndisasm -b 64 -
```

The older listers `elflist`, `elf64list`, `pelist`, `cofflist`, `omflist` and
`macho32list` are still there. `bintool` was checked against their lists of
features, not against their output, which has a different layout.

Tests: `tests/test_binfmt.c` (part of `all_tests`), `tests/test_bintool.sh`,
`tests/test_binlist.sh` and `tests/test_bincut.sh`. The Mach-O listings of
`bintool` are not covered by a script.

## What it cannot do

- **Relocations:** no API in any format. This is the largest gap for
  disassembly, because the call and data targets of an object file are only
  known from its relocations.
- **String tables:** used to resolve names, not listed. In ELF they are
  ordinary sections, in COFF and Mach-O they cannot be reached.
- **Debug information:** debug sections appear as sections and `bincut` can
  write their raw bytes. Nothing decodes DWARF or CodeView. OMF debug data is
  not reachable.
- **Containers:** no archives (`.a`, `.lib`) and no fat Mach-O files.
- **Foreign byte order:** not read.

## Design decisions

- **A layer on top of the format modules.** Relocations, resources, debug data
  and other things that exist in one format only stay in that module.
- **Cursors instead of a `range`.** OMF records and COFF auxiliary entries are
  not arrays of items of one size, and a cursor needs no allocation.
- **One check per image.** `elf_check()`, `pe_check()` and the others validate
  the file once, before a reader walks it. This is a stopgap. `TODO`
  (`bounded-binary-views`) describes checked views instead.
- **Two sizes per section.** `size` is memory and `filesize` is the file,
  because they differ for BSS and for some PE sections.

## Lessons from objconv

Agner Fog's `objconv` (C++, GPL) was studied for comparison. It dumps ELF,
COFF/PE, OMF and Mach-O, converts object files between them, disassembles,
edits symbols and handles libraries.

- Its best idea is the disassembler's interface: every reader calls
  `AddSection`, `AddSymbol` and `AddRelocation`, and the disassembler knows no
  file format. `binfmt` goes the same way, but lacks the relocations.
- Its converters are written pair by pair, some going through two or three
  formats. A common model avoids that.
- A library should not have its global error and option objects.
- Its checks are spread through the parsers. One check per image is easier to
  review, although it handled the truncated ELF files tried with clean errors.
- Conversion has limits: code using the GOT or PLT, which is normal `gcc`
  output, was refused.
- It is a useful second reader and generator of test files, for example for
  32-bit OMF records. Take ideas from it, not code.

## Writing object files (postponed)

Not needed at the moment. The plan is kept in `TODO` as
`binfmt-object-writer`.

The goal would be to emit code from an own compiler or assembler, as
relocatable objects only. Converting existing objects is not the goal, and
executables and shared libraries need a linker.

The readers cannot be turned around: they point into a file that exists, while
a writer needs an object that is filled first. A sketch, none of which exists:

```c
binfmt_object_init(&obj, ELF, BINFMT_X86_64);
text = binfmt_add_section(&obj, ".text", BINFMT_R | BINFMT_X, 16);
binfmt_append(&obj, text, code, len);
main_ = binfmt_add_symbol(&obj, "main", text, 0, len, BINFMT_GLOBAL | BINFMT_FUNC);
puts_ = binfmt_add_symbol(&obj, "puts", BINFMT_UNDEFINED, 0, 0, BINFMT_GLOBAL);
binfmt_add_reloc(&obj, text, at, puts_, BINFMT_REL_PLT32, -4);
binfmt_object_write(&obj, &out); /* out is a stralloc */
```

- **Relocations are the main work.** They need kinds that do not depend on the
  format (absolute, PC-relative, PLT, GOT, later section and image relative)
  and one rule for addends. ELF x86-64 keeps the addend in the relocation
  entry and COFF in the section bytes, and they measure PC-relative distances
  from different points.
- **The writer handles the ELF rules:** local symbols first, string tables,
  `.rela.*` sections and `.note.GNU-stack`.
- **Order:** ELF64 x86-64 first, checked by linking and running with `gcc`,
  then COFF. Reading relocations is not needed for this.
- **Left out:** debug information, unwind tables, thread-local storage and
  COMDAT.

Should conversion become a goal, a reader filling the same model gives it with
one reader and one writer per format. COMDAT and section groups, COFF weak
symbols, symbol sizes, debug and unwind information, leading underscores and
calling conventions would not carry over cleanly.
