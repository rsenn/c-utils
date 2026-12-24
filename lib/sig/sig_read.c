#include "../windoze.h"
#include "../sig.h"

#if !WINDOWS_NATIVE
#include <errno.h>
#include <unistd.h>
#endif

/* the next signal queued on the descriptor of sig_watch(), 0 if there is none,
 * -1 on error */
int
sig_read(int fd) {
#if !WINDOWS_NATIVE
  unsigned char c;
  ssize_t n;

  do
    n = read(fd, &c, 1);
  while(n == -1 && errno == EINTR);

  if(n == 1)
    return c;

  return n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK) ? 0 : -1;
#else
  (void)fd;
  return -1;
#endif
}
