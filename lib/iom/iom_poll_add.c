#include "../iom_internal.h"

#ifdef IOM_POLL
#include "../alloc.h"
#include <errno.h>
#include <fcntl.h>

/* adds fd to the set or re-arms it with events, returns 0, or -1 with errno */
int
iom_poll_add(iomux_t* c, int fd, short events) {
  struct iom_set* set = c->set;
  size_t i;
  int ret = 0;

  if(!set || fcntl(fd, F_GETFD) == -1) {
    errno = EBADF;
    return -1;
  }

  pthread_mutex_lock(&set->lock);

  for(i = 0; i < set->n; i++)
    if(set->p[i].fd == fd)
      break;

  if(i == set->n && set->n == set->a) {
    size_t a = set->a ? set->a * 2 : 16;

    if(alloc_re(&set->p, set->a * sizeof(*set->p), a * sizeof(*set->p)))
      set->a = a;
    else
      ret = -1;
  }

  if(!ret) {
    set->p[i].fd = fd;
    set->p[i].events = events;

    if(i == set->n)
      set->n++;
  }

  pthread_mutex_unlock(&set->lock);

  if(!ret)
    iom_poll_wake(c);

  return ret;
}
#endif
