#include "../iom_internal.h"

#ifdef IOM_POLL
#include <unistd.h>

/* ends a running poll() so it sees the current set */
void
iom_poll_wake(iomux_t* c) {
  struct iom_set* set = c->set;

  /* a full pipe already wakes, so the result does not matter */
  if(write(set->wake[1], "", 1) == -1)
    return;
}
#endif
