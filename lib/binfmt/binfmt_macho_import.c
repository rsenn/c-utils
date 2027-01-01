#include "../binfmt_internal.h"
#include "../macho.h"
#include "../str.h"

/* import reader of Mach-O: the undefined external symbols. With two level
   namespaces the high byte of n_desc names the dylib, else it is unknown */
int
binfmt_macho_import(const binfmt_file* bf, size_t* cursor, binfmt_import* imp) {
  const macho_mach_header* h = (const macho_mach_header*)bf->baseaddr;
  macho_symbol_rec rec;

  while(macho_get_symbol(bf->baseaddr, *cursor, &rec)) {
    unsigned ordinal = rec.desc >> 8;
    const char* lib = 0;

    ++*cursor;

    /* a value makes it a common symbol, which the image defines itself */
    if((rec.type & MACHO_N_STAB) || !(rec.type & MACHO_N_EXT) || (rec.type & MACHO_N_TYPE) != MACHO_N_UNDF ||
       rec.value)
      continue;

    /* 0 is the image itself, 0xfe and 0xff are lookups without a library */
    if((h->flags & MACHO_MH_TWOLEVEL) && ordinal && ordinal < 0xfe)
      lib = macho_dylib_name(bf->baseaddr, ordinal);

    imp->lib.str = lib ? lib : "";
    imp->lib.len = lib ? str_len(lib) : 0;
    imp->name = rec.name;
    imp->ordinal = 0;
    return 1;
  }

  return 0;
}
