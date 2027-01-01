#include "../binfmt_internal.h"
#include "../elf.h"
#include "../str.h"

/* the image has passed elf_check(), reads DT_NEEDED entries from .dynamic */
int
binfmt_elf_needed(const binfmt_file* bf, size_t* cursor, const char** lib, size_t* len) {
  const uint8* x = bf->baseaddr;
  uint64 phoff, phentsize, phnum;
  size_t i, dyn_idx = (size_t)-1;

  if(bf->bits == B64) {
    const elf64_ehdr* h = (const elf64_ehdr*)x;
    phoff = h->e_phoff;
    phentsize = h->e_phentsize;
    phnum = h->e_phnum;
  } else {
    const elf32_ehdr* h = (const elf32_ehdr*)x;
    phoff = h->e_phoff;
    phentsize = h->e_phentsize;
    phnum = h->e_phnum;
  }

  /* Find the PT_DYNAMIC segment */
  for(i = 0; i < phnum; ++i) {
    const uint8* p = x + phoff + (uint64)i * phentsize;
    uint32 type = bf->bits == B64 ? ((const elf64_phdr*)p)->p_type : ((const elf32_phdr*)p)->p_type;
    if(type == ELF_PT_DYNAMIC) {
      dyn_idx = i;
      break;
    }
  }

  if(dyn_idx == (size_t)-1)
    return 0;  /* no dynamic section */

  {
    const uint8* p = x + phoff + (uint64)dyn_idx * phentsize;
    uint64 dyn_off, dyn_sz;

    if(bf->bits == B64) {
      const elf64_phdr* ph = (const elf64_phdr*)p;
      dyn_off = ph->p_offset;
      dyn_sz = ph->p_filesz;
    } else {
      const elf32_phdr* ph = (const elf32_phdr*)p;
      dyn_off = ph->p_offset;
      dyn_sz = ph->p_filesz;
    }

    /* Bounds check */
    if(dyn_off >= bf->filesize || dyn_sz > bf->filesize - dyn_off)
      return 0;

    /* Cursor tracks the index within the dynamic array */
    if(bf->bits == B64) {
      const elf64_dyn* dyn = (const elf64_dyn*)(x + dyn_off);
      size_t num_entries = dyn_sz / sizeof(elf64_dyn);

      while(*cursor < num_entries) {
        const elf64_dyn* e = dyn + *cursor;
        ++*cursor;

        if(e->d_tag == ELF_DT_NULL)
          return 0;

        if(e->d_tag == ELF_DT_NEEDED) {
          /* The value is an offset into the .dynstr section.
             We need to find the string table. */
          const uint8* strtab = NULL;
          size_t strsz = 0;

          /* Find DT_STRTAB and DT_STRSZ in the dynamic section */
          for(size_t j = 0; j < num_entries; ++j) {
            const elf64_dyn* e2 = dyn + j;
            if(e2->d_tag == ELF_DT_STRTAB) {
              strtab = x + e2->d_un.d_val;
            } else if(e2->d_tag == ELF_DT_STRSZ) {
              strsz = e2->d_un.d_val;
            }
          }

          if(!strtab || e->d_un.d_val >= strsz)
            return 0;  /* invalid string table or offset */

          *lib = (const char*)(strtab + e->d_un.d_val);
          *len = str_len(*lib);
          return 1;
        }
      }
    } else {
      const elf32_dyn* dyn = (const elf32_dyn*)(x + dyn_off);
      size_t num_entries = dyn_sz / sizeof(elf32_dyn);

      while(*cursor < num_entries) {
        const elf32_dyn* e = dyn + *cursor;
        ++*cursor;

        if(e->d_tag == ELF_DT_NULL)
          return 0;

        if(e->d_tag == ELF_DT_NEEDED) {
          /* The value is an offset into the .dynstr section. */
          const uint8* strtab = NULL;
          size_t strsz = 0;

          /* Find DT_STRTAB and DT_STRSZ in the dynamic section */
          for(size_t j = 0; j < num_entries; ++j) {
            const elf32_dyn* e2 = dyn + j;
            if(e2->d_tag == ELF_DT_STRTAB) {
              strtab = x + e2->d_un.d_val;
            } else if(e2->d_tag == ELF_DT_STRSZ) {
              strsz = e2->d_un.d_val;
            }
          }

          if(!strtab || e->d_un.d_val >= strsz)
            return 0;  /* invalid string table or offset */

          *lib = (const char*)(strtab + e->d_un.d_val);
          *len = str_len(*lib);
          return 1;
        }
      }
    }
  }

  return 0;
}