#include "../binfmt.h"

/* the name of the flag with number bit, NULL when the format gives it none */
const char*
binfmt_section_flagname(const binfmt_file* bf, unsigned bit) {
  static const char* const elf[] = {"WRITE", "ALLOC", "EXECINSTR", NULL, "MERGE", "STRINGS",
                                    "INFO_LINK", "LINK_ORDER", "OS_NONCONFORMING", "GROUP", "TLS",
                                    "COMPRESSED"};
  static const char* const scn[] = {
      NULL,          NULL,          NULL,            "TYPE_NO_PAD",  NULL,
      "CNT_CODE",    "CNT_INITIALIZED_DATA",         "CNT_UNINITIALIZED_DATA",
      "LNK_OTHER",   "LNK_INFO",    NULL,            "LNK_REMOVE",   "LNK_COMDAT",
      NULL,          NULL,          "GPREL",         NULL,           NULL,
      NULL,          NULL,          NULL,            NULL,           NULL,
      NULL,          "LNK_NRELOC_OVFL",              "MEM_DISCARDABLE",
      "MEM_NOT_CACHED",             "MEM_NOT_PAGED", "MEM_SHARED",   "MEM_EXECUTE",
      "MEM_READ",    "MEM_WRITE"};

  static const char* const pic[] = {
      NULL,     NULL,      NULL,     NULL,  NULL,     "TEXT",   "DATA",  "BSS",
      "DATA_ROM", NULL,    NULL,     NULL,  "ABS",    "SHARED", "OVERLAY",
      "ACCESS", "ACTREC",  "RELOC",  "BPACK"};

  /* Microchip COFF: magic 0x1234 or 0x1240 */
  if(bf->type == COFF && bf->baseaddr[1] == 0x12 &&
     (bf->baseaddr[0] == 0x34 || bf->baseaddr[0] == 0x40))
    return bit < sizeof(pic) / sizeof(*pic) ? pic[bit] : NULL;

  if(bf->type == ELF)
    return bit < sizeof(elf) / sizeof(*elf) ? elf[bit] : NULL;

  if(bf->type == PE || bf->type == COFF)
    return bit < sizeof(scn) / sizeof(*scn) ? scn[bit] : NULL;

  return NULL;
}
