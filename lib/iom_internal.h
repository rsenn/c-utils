#ifndef IOM_INTERNAL_H
#define IOM_INTERNAL_H

#include "iom.h"

/* the poll() backend, for systems without epoll and kqueue */
#if !defined(HAVE_EPOLL) && !defined(HAVE_KQUEUE) && !WINDOWS_NATIVE
#define IOM_POLL 1

#include <poll.h>

/* the descriptors waited for, poll() keeps no set of its own */
struct iom_set {
  pthread_mutex_t lock;
  int wake[2]; /* a byte in this pipe ends a running poll() */
  struct pollfd* p;
  size_t n, a;
};

int iom_poll_init(iomux_t* c);
int iom_poll_add(iomux_t* c, int fd, short events);
void iom_poll_wake(iomux_t* c);

/* waits like epoll_wait(): stores up to max ready descriptors, removes them
 * from the set (one shot) and returns how many, 0 on timeout, -1 on error */
int iom_poll_wait(iomux_t* c, struct pollfd* out, int max, int timeout);
#endif

#endif
