#include "../iom_internal.h"

#ifdef IOM_POLL
#include "../alloc.h"
#include "../byte.h"
#include <errno.h>
#include <time.h>
#include <unistd.h>

static int64
now_ms(void) {
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (int64)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* takes the reported descriptors out of the set, up to max are stored */
static int
iom_poll_collect(struct iom_set* set, const struct pollfd* p, size_t n, struct pollfd* out, int max) {
  size_t i, j;
  int count = 0;

  pthread_mutex_lock(&set->lock);

  for(i = 0; i < n && count < max; i++) {
    if(!p[i].revents)
      continue;

    for(j = 0; j < set->n; j++)
      if(set->p[j].fd == p[i].fd) {
        set->p[j] = set->p[--set->n];

        /* a closed descriptor is just forgotten, as epoll does */
        if(!(p[i].revents & POLLNVAL))
          out[count++] = p[i];

        break;
      }
  }

  pthread_mutex_unlock(&set->lock);
  return count;
}

int
iom_poll_wait(iomux_t* c, struct pollfd* out, int max, int timeout) {
  struct iom_set* set = c->set;
  int64 end = timeout < 0 ? 0 : now_ms() + timeout;

  if(!set) {
    errno = EBADF;
    return -1;
  }

  for(;;) {
    struct pollfd* p;
    size_t n;
    int r, left = -1, count = 0;
    char drain[64];

    pthread_mutex_lock(&set->lock);
    n = set->n;

    if((p = alloc((n + 1) * sizeof(*p))))
      byte_copy(p + 1, n * sizeof(*p), set->p);

    pthread_mutex_unlock(&set->lock);

    if(!p)
      return -1;

    p[0].fd = set->wake[0];
    p[0].events = POLLIN;

    if(timeout >= 0) {
      int64 ms = end - now_ms();

      left = ms > 0 ? (int)ms : 0;
    }

    if((r = poll(p, n + 1, left)) > 0) {
      if(p[0].revents)
        while(read(set->wake[0], drain, sizeof(drain)) > 0) {
        }

      count = iom_poll_collect(set, p + 1, n, out, max);
    }

    alloc_free(p);

    if(r < 0)
      return -1;

    if(count || r == 0 || c->working == -2 || (timeout >= 0 && now_ms() >= end))
      return count;
  }
}
#endif
