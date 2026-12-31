#include "unit_test.h"
#include "../lib/buffer.h"
#include "../lib/path.h"
#include "../lib/strlist.h"
#include "../lib/iarray.h"
// #include "../lib/tuple.h"
/*
#include "test_path.c"
#include "test_strlist.c"
*/
TESTS(stralloc);
TESTS(strlist);
TESTS(path);
TESTS(tuple);
TESTS(hashmap);
TESTS(iarray);
TESTS(alloc);
TESTS(array);
TESTS(buffer);
TESTS(byte);
TESTS(case);
TESTS(errmsg);
TESTS(fmt);
TESTS(iob);
TESTS(io);
TESTS(iom);
TESTS(str);
TESTS(scan);
TESTS(unix);
TESTS(socket);
TESTS(mmap);
TESTS(env);
TESTS(process);
TESTS(pathmap);
TESTS(safemult);
TESTS(open);
TESTS(taia);
TESTS(wait);
TESTS(uint32);
TESTS(uint64);
TESTS(uint16);
TESTS(seek);
TESTS(tai);
TESTS(ndelay);
TESTS(ini);
TESTS(uri);
TESTS(textcode);
TESTS(strarray);
TESTS(walk);
TESTS(binfmt);
TESTS(xml);
TESTS(tokenizer);
TESTS(utf8);
TESTS(arena);
TESTS(strview);
TESTS(dlist);
TESTS(cbmap);
TESTS(set);
TESTS(cpp);
TESTS(coff);
TESTS(omf);
TESTS(bmap);
TESTS(debug);
TESTS(playlist);
TESTS(sig);
TESTS(ucs);
TESTS(textbuf);
TESTS(charbuf);
TESTS(atomic);
TESTS(critbit);
TESTS(cdb);
TESTS(hmap);
TESTS(pe);
TESTS(elf);
TESTS(macho);
TESTS(cb);
TESTS(slist);
TESTS(range);
TESTS(json);
TESTS(ihex);
TESTS(gaps);
TESTS(terminal);
TESTS(dns);
TESTS(gpio);
TESTS(tls);
TESTS(http);
TESTS(sse);

START() {
  EXEC(stralloc);
  EXEC(strlist);
  EXEC(path);
  EXEC(tuple);
  EXEC(hashmap);
  EXEC(iarray);
  EXEC(alloc);
  EXEC(array);
#if !WINDOWS_NATIVE
  EXEC(buffer);
#endif
  EXEC(byte);
  EXEC(case);
  EXEC(errmsg);
  EXEC(fmt);
#if !WINDOWS_NATIVE
  EXEC(iob);
#endif
  EXEC(io);
  EXEC(iom);
  EXEC(str);
  EXEC(scan);
  EXEC(unix);
  EXEC(socket);
#if !WINDOWS_NATIVE
  EXEC(mmap);
#endif
#if !WINDOWS_NATIVE
  EXEC(env);
  EXEC(process);
#endif
  EXEC(pathmap);
  EXEC(safemult);
  EXEC(open);
  EXEC(taia);
#if !WINDOWS_NATIVE
  EXEC(wait);
#endif
  EXEC(uint32);
  EXEC(uint64);
  EXEC(uint16);
  EXEC(seek);
  EXEC(tai);
  EXEC(ndelay);
  EXEC(ini);
  EXEC(uri);
  EXEC(textcode);
  EXEC(strarray);
#if !WINDOWS_NATIVE
  EXEC(walk);
#endif
  EXEC(binfmt);
  EXEC(xml);
  EXEC(tokenizer);
  EXEC(utf8);
  EXEC(arena);
  EXEC(strview);
  EXEC(dlist);
  EXEC(cbmap);
  EXEC(set);
  EXEC(cpp);
  EXEC(coff);
  EXEC(omf);
  EXEC(bmap);
  EXEC(debug);
  EXEC(playlist);
#if !WINDOWS_NATIVE
  EXEC(sig);
#endif
  EXEC(ucs);
  EXEC(textbuf);
  EXEC(charbuf);
  EXEC(atomic);
  EXEC(critbit);
  EXEC(cdb);
  EXEC(hmap);
  EXEC(pe);
  EXEC(elf);
  EXEC(macho);
  EXEC(cb);
  EXEC(slist);
  EXEC(range);
  EXEC(json);
  EXEC(ihex);
#if !WINDOWS_NATIVE
  EXEC(gaps);
#endif
#if !WINDOWS_NATIVE
  EXEC(terminal);
#endif
#if !WINDOWS_NATIVE
  EXEC(dns);
#endif
  EXEC(gpio);
#if !WINDOWS_NATIVE
  EXEC(tls);
#endif
#if !WINDOWS_NATIVE
  EXEC(http);
#endif
  EXEC(sse);
}
