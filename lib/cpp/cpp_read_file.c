#include "../cpp_internal.h"
#include "../str.h"
#include "../open.h"
#include "../seek.h"
#include "../errmsg.h"
#include "../alloc.h"
#include <stdio.h>
#if WINDOWS_NATIVE
#include <io.h>
#else
#include <unistd.h>
#endif

/* returns the contents of the file path ("-" is stdin), which always end in
   a newline: the last line of a source may lack it */
char*
cpp_read_file(char* path) {
  char* s;
  fd_type fd;
  seek_pos size;

  if(str_equal(path, "-")) {
    fd = 0;
    size = -1;
  } else {
    if((fd = open_read(path)) < 0) {
      errmsg_infosys("open", 0);
      return 0;
    }
    size = seek_end(fd);
  }

  if(size < 0) {
    stralloc sa;
    stralloc_init(&sa);

    if(readclose(fd, &sa, 4096) == -1) {
      errmsg_infosys("readclose", 0);
      stralloc_free(&sa);
      close(fd);
      return 0;
    }

    if(!sa.len || sa.s[sa.len - 1] != '\n')
      stralloc_catc(&sa, '\n');

    stralloc_catc(&sa, '\0');
    close(fd);
    return sa.s;
  }

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "file size: ");
  buffer_putlong(buffer_2, size);
  buffer_putnlflush(buffer_2);
#endif

  seek_begin(fd);
  if((s = alloc(size + 2)) && read(fd, s, size) == size) {
    if(!size || s[size - 1] != '\n')
      s[size++] = '\n';

    s[size] = '\0';
  } else {
    alloc_free(s);
    s = 0;
  }

  if(fd > 2)
    close(fd);

  return s;
}
