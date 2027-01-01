#include "../binfmt_internal.h"
#include "../byte.h"
#include "../elf.h"

/* the file position of the address vaddr in a loaded segment */
static int
vaddr_offset(const binfmt_file* bf, uint64 vaddr, uint64* off) {
  size_t cursor = 0;
  binfmt_segment g;

  while(binfmt_elf_segment(bf, &cursor, &g) == 1)
    if(g.name.len == 4 && byte_equal(g.name.str, 4, "LOAD") && vaddr >= g.addr && vaddr - g.addr < g.filesize) {
      *off = g.offset + (vaddr - g.addr);
      return 1;
    }

  return 0;
}

/* entry i of the table at p */
static void
entry(const binfmt_file* bf, const uint8* p, size_t i, uint64* tag, uint64* value) {
  if(bf->bits == B64) {
    const elf64_dyn* d = (const elf64_dyn*)p + i;

    *tag = (uint64)d->d_tag;
    *value = d->d_un.d_val;
  } else {
    const elf32_dyn* d = (const elf32_dyn*)p + i;

    *tag = (uint32)d->d_tag;
    *value = (uint32)d->d_un.d_val;
  }
}

static const char*
tagname(uint64 tag) {
  static const char* const names[] = {
      "NULL", "NEEDED", "PLTRELSZ", "PLTGOT", "HASH", "STRTAB", "SYMTAB",
      "RELA", "RELASZ", "RELAENT", "STRSZ", "SYMENT", "INIT", "FINI",
      "SONAME", "RPATH", "SYMBOLIC", "REL", "RELSZ", "RELENT", "PLTREL",
      "DEBUG", "TEXTREL", "JMPREL", "BIND_NOW", "INIT_ARRAY", "FINI_ARRAY",
      "INIT_ARRAYSZ", "FINI_ARRAYSZ", "RUNPATH", "FLAGS", "<31>",
      "PREINIT_ARRAY", "PREINIT_ARRAYSZ"};

  if(tag < sizeof(names) / sizeof(*names))
    return names[tag];

  switch(tag) {
    case 0x6ffffef5: return "GNU_HASH";
    case 0x6ffffff0: return "VERSYM";
    case 0x6ffffff9: return "RELACOUNT";
    case 0x6ffffffa: return "RELCOUNT";
    case 0x6ffffffb: return "FLAGS_1";
    case 0x6ffffffc: return "VERDEF";
    case 0x6ffffffd: return "VERDEFNUM";
    case 0x6ffffffe: return "VERNEED";
    case 0x6fffffff: return "VERNEEDNUM";
  }

  return "";
}

int
binfmt_elf_dynamic(const binfmt_file* bf, size_t* cursor, binfmt_dynamic* d) {
  size_t gcur = 0, n, i, size = bf->bits == B64 ? sizeof(elf64_dyn) : sizeof(elf32_dyn);
  uint64 strtab = 0, strsz = 0, off, tag, value;
  binfmt_segment g;
  const uint8* p;

  for(;;) {
    if(binfmt_elf_segment(bf, &gcur, &g) != 1)
      return 0;

    if(g.name.len == 7 && byte_equal(g.name.str, 7, "DYNAMIC"))
      break;
  }

  if(g.offset > bf->filesize || g.filesize > bf->filesize - g.offset)
    return 0;

  p = bf->baseaddr + g.offset;
  n = g.filesize / size;

  if(*cursor >= n)
    return 0;

  entry(bf, p, *cursor, &tag, &value);

  if(tag == ELF_DT_NULL)
    return 0;

  d->tag = tag;
  d->value = value;
  d->name = tagname(tag);
  d->str.str = "";
  d->str.len = 0;
  ++*cursor;

  /* NEEDED, SONAME, RPATH and RUNPATH are offsets into the string table */
  if(tag != ELF_DT_NEEDED && tag != ELF_DT_SONAME && tag != 15 && tag != 29)
    return 1;

  for(i = 0; i < n; i++) {
    uint64 t, v;

    entry(bf, p, i, &t, &v);

    if(t == ELF_DT_STRTAB)
      strtab = v;
    else if(t == ELF_DT_STRSZ)
      strsz = v;
  }

  if(vaddr_offset(bf, strtab, &off) && off <= bf->filesize && strsz <= bf->filesize - off && value < strsz) {
    const char* s = (const char*)bf->baseaddr + off + value;
    size_t len = byte_chr(s, (size_t)(strsz - value), '\0');

    if(len < strsz - value) {
      d->str.str = s;
      d->str.len = len;
    }
  }

  return 1;
}
