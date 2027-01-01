#include "../binfmt_internal.h"
#include "../elf.h"
#include "../str.h"

/* Translate a virtual address to a file offset using PT_LOAD segments.
   Returns 1 on success (offset written to *out), 0 if not found or invalid. */
static int
elf_vaddr_to_offset(const binfmt_file* bf, uint64 vaddr, uint64* out) {
  const uint8* x = bf->baseaddr;
  uint64 phoff, phentsize, phnum;
  size_t i;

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

  for(i = 0; i < phnum; ++i) {
    const uint8* p = x + phoff + (uint64)i * phentsize;
    uint64 p_vaddr, p_offset, p_filesz;

    if(bf->bits == B64) {
      const elf64_phdr* ph = (const elf64_phdr*)p;
      if(ph->p_type != ELF_PT_LOAD)
        continue;
      p_vaddr = ph->p_vaddr;
      p_offset = ph->p_offset;
      p_filesz = ph->p_filesz;
    } else {
      const elf32_phdr* ph = (const elf32_phdr*)p;
      if(ph->p_type != ELF_PT_LOAD)
        continue;
      p_vaddr = ph->p_vaddr;
      p_offset = ph->p_offset;
      p_filesz = ph->p_filesz;
    }

    if(vaddr >= p_vaddr && vaddr < p_vaddr + p_filesz) {
      *out = p_offset + (vaddr - p_vaddr);
      return 1;
    }
  }
  return 0;
}

/* the image has passed elf_check(), reads DT_NEEDED entries from .dynamic */
int
binfmt_elf_needed(const binfmt_file* bf, size_t* cursor, const char** lib, size_t* len) {
  const uint8* x = bf->baseaddr;
  uint64 phoff, phentsize, phnum;
  size_t i, dyn_idx = (size_t)-1;

  /* Validate ELF header fields against file size */
  if(bf->bits == B64) {
    const elf64_ehdr* h = (const elf64_ehdr*)x;
    if(h->e_phoff > bf->filesize)
      return 0;
    if(h->e_phentsize != sizeof(elf64_phdr))
      return 0;
    if(h->e_phnum == 0)
      return 0;
    if(h->e_phoff + (uint64)h->e_phnum * h->e_phentsize > bf->filesize)
      return 0;
    phoff = h->e_phoff;
    phentsize = h->e_phentsize;
    phnum = h->e_phnum;
  } else {
    const elf32_ehdr* h = (const elf32_ehdr*)x;
    if(h->e_phoff > bf->filesize)
      return 0;
    if(h->e_phentsize != sizeof(elf32_phdr))
      return 0;
    if(h->e_phnum == 0)
      return 0;
    if(h->e_phoff + (uint64)h->e_phnum * h->e_phentsize > bf->filesize)
      return 0;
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

      /* Pre-scan for DT_STRTAB and DT_STRSZ */
      uint64 strtab_vaddr = 0;
      uint64 strsz = 0;
      for(size_t j = 0; j < num_entries; ++j) {
        const elf64_dyn* e2 = dyn + j;
        if(e2->d_tag == ELF_DT_STRTAB)
          strtab_vaddr = e2->d_un.d_val;
        else if(e2->d_tag == ELF_DT_STRSZ)
          strsz = e2->d_un.d_val;
      }

      /* Translate string table virtual address to file offset */
      uint64 strtab_off;
      if(!elf_vaddr_to_offset(bf, strtab_vaddr, &strtab_off))
        return 0;

      /* Check string table lies inside the file */
      if(strtab_off >= bf->filesize || strsz > bf->filesize - strtab_off)
        return 0;

      const uint8* strtab = x + strtab_off;

      while(*cursor < num_entries) {
        const elf64_dyn* e = dyn + *cursor;
        ++*cursor;

        if(e->d_tag == ELF_DT_NULL)
          return 0;

        if(e->d_tag == ELF_DT_NEEDED) {
          if(e->d_un.d_val >= strsz)
            return 0;  /* offset past end of string table */

          const uint8* name = strtab + e->d_un.d_val;

          /* Verify NUL termination within string table bounds */
          size_t l = str_len((const char*)name);
          if(l >= strsz - e->d_un.d_val)
            return 0;  /* not NUL-terminated inside string table */

          *lib = (const char*)name;
          *len = l;
          return 1;
        }
      }
    } else {
      const elf32_dyn* dyn = (const elf32_dyn*)(x + dyn_off);
      size_t num_entries = dyn_sz / sizeof(elf32_dyn);

      /* Pre-scan for DT_STRTAB and DT_STRSZ */
      uint64 strtab_vaddr = 0;
      uint64 strsz = 0;
      for(size_t j = 0; j < num_entries; ++j) {
        const elf32_dyn* e2 = dyn + j;
        if(e2->d_tag == ELF_DT_STRTAB)
          strtab_vaddr = e2->d_un.d_val;
        else if(e2->d_tag == ELF_DT_STRSZ)
          strsz = e2->d_un.d_val;
      }

      /* Translate string table virtual address to file offset */
      uint64 strtab_off;
      if(!elf_vaddr_to_offset(bf, strtab_vaddr, &strtab_off))
        return 0;

      /* Check string table lies inside the file */
      if(strtab_off >= bf->filesize || strsz > bf->filesize - strtab_off)
        return 0;

      const uint8* strtab = x + strtab_off;

      while(*cursor < num_entries) {
        const elf32_dyn* e = dyn + *cursor;
        ++*cursor;

        if(e->d_tag == ELF_DT_NULL)
          return 0;

        if(e->d_tag == ELF_DT_NEEDED) {
          if(e->d_un.d_val >= strsz)
            return 0;  /* offset past end of string table */

          const uint8* name = strtab + e->d_un.d_val;

          /* Verify NUL termination within string table bounds */
          size_t l = str_len((const char*)name);
          if(l >= strsz - e->d_un.d_val)
            return 0;  /* not NUL-terminated inside string table */

          *lib = (const char*)name;
          *len = l;
          return 1;
        }
      }
    }
  }

  return 0;
}