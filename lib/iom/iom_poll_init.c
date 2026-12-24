#include "../iom_internal.h"

#ifdef IOM_POLL
#include "../alloc.h"
#include <fcntl.h>
#include <unistd.h>

/* allocates the descriptor set of c, returns 1 on success, 0 on failure */
int
iom_poll_init(iomux_t* c) {
  struct iom_set* set;
  int i;

  c->set = 0;

  if(!(set = alloc_zero(sizeof(struct iom_set))))
    return 0;

  if(pipe(set->wake) == -1) {
    alloc_free(set);
    return 0;
  }

  for(i = 0; i < 2; i++) {
    fcntl(set->wake[i], F_SETFD, FD_CLOEXEC);
    fcntl(set->wake[i], F_SETFL, O_NONBLOCK);
  }

  pthread_mutex_init(&set->lock, 0);
  c->set = set;
  return 1;
}
#endif
