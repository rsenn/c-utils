#include "../pe.h"

/* the name a DLL exports itself under, or NULL: no DLL, no export directory */
char*
pe_dllname(uint8* base) {
  pe32_nt_headers* nt_headers = pe_header_nt(base);
  uint8 *opt, *end;
  pe_data_directory* dir;
  pe_export_directory* exports;
  uint32 num;

  if(!(uint16_get(&nt_headers->coff_header.characteristics) & PE_FILE_DLL))
    return NULL;

  opt = pe_header_opt(base);
  end = opt + uint16_get(&nt_headers->coff_header.size_of_optional_header);
  pe_get_datadir(base, &num);
  dir = &pe_header_datadir(base)[PE_DIRECTORY_ENTRY_EXPORT];

  /* the entry exists and lies in the optional header */
  if(num <= PE_DIRECTORY_ENTRY_EXPORT || (uint8*)(dir + 1) > end || !uint32_get(&dir->virtual_address))
    return NULL;

  if(!(exports = pe_rva2ptr(base, uint32_get(&dir->virtual_address))))
    return NULL;

  return pe_rva2ptr(base, uint32_get(&exports->name));
}
