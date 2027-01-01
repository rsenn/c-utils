#include "../binfmt_internal.h"

/* section reader of OMF objects: one section per SEGDEF record of the first
   module. The data of a segment is spread over LEDATA records, so offset and
   filesize are 0 */
int
binfmt_omf_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  if(!binfmt_omf_segment(bf, *cursor + 1, s))
    return 0;

  ++*cursor;
  return 1;
}
