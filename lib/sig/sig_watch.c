#include "../windoze.h"
#include "../sig.h"

#if !WINDOWS_NATIVE
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

/* a handler can only reach the pipe through these */
static int sig_pipe[2] = {-1, -1};

static void
sig_tell(int sig) {
  int saved = errno;
  unsigned char c = (unsigned char)sig;

  /* a full pipe drops it, there is a wakeup pending then anyway */
  if(write(sig_pipe[1], &c, 1) == -1) {
  }

  errno = saved;
}

static int
sig_pipe_init(void) {
  int i;

  if(sig_pipe[0] != -1)
    return 0;

  if(pipe(sig_pipe) == -1)
    return -1;

  for(i = 0; i < 2; i++) {
    fcntl(sig_pipe[i], F_SETFL, fcntl(sig_pipe[i], F_GETFL) | O_NONBLOCK);
    fcntl(sig_pipe[i], F_SETFD, FD_CLOEXEC);
  }

  return 0;
}
#endif

/* from now on sig is queued in a pipe, instead of interrupting with its usual
 * action. returns the descriptor to wait on for reading, the same one for
 * every signal, -1 on error. sig_restore() ends it */
int
sig_watch(int sig) {
#if !WINDOWS_NATIVE
  if(sig_pipe_init() == -1 || sig_catch(sig, &sig_tell) == -1)
    return -1;

  return sig_pipe[0];
#else
  (void)sig;
  return -1;
#endif
}
