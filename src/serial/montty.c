/*
 * Unobtrusively log data coming in on a
 * serial device.
 *
 * Diomidis Spinellis, December 2001 -
 * July 2016
 *
 */

#include "../../lib/buffer.h"
#include "../../lib/fmt.h"
#include "../../lib/open.h"
#include "../../lib/scan.h"
#include "../../lib/str.h"
#include "../../lib/stralloc.h"
#include "../../lib/uint64.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <syslog.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>

static int lockpid;

/*
 * Set terminal fd speed to s; clear
 * non-blocking mode to make poll work
 */
static void
init_term(int fd, int s) {
  struct termios tio;
  int val;

  if(tcgetattr(fd, &tio) < 0) {
    syslog(LOG_ERR, "unable get termios: %m");
    _exit(1);
  }
  tio.c_iflag |= IGNBRK;
  tio.c_iflag &= ~(ICRNL | IMAXBEL | IXON | BRKINT);
  tio.c_oflag &= ~(OPOST | ONLCR);
  tio.c_cflag |= CS8;
  tio.c_cflag &= ~(CRTSCTS);
  tio.c_lflag |= NOFLSH;
  tio.c_lflag &= ~(ISIG | ICANON | IEXTEN | ECHO | ECHOE | ECHOK | ECHOCTL | ECHOKE);

  if(cfsetspeed(&tio, s) < 0) {
    syslog(LOG_ERR, "unable to set speed to %d: %m", s);
    _exit(1);
  }

  if(tcsetattr(fd, TCSAFLUSH, &tio) < 0) {
    syslog(LOG_ERR, "unable set termios: %m");
    _exit(1);
  }

  if((val = fcntl(fd, F_GETFL, 0)) < 0) {
    syslog(LOG_ERR, "fcntl(F_GETFL) failed: %m");
    _exit(1);
  }
  val &= ~O_NONBLOCK;

  if(fcntl(fd, F_SETFL, val) < 0) {
    syslog(LOG_ERR, "fcntl(F_SETFL) failed: %m");
    _exit(1);
  }
}

/*
 * Expand the escapes of src to dst of len bytes, returns the length
 */
static size_t
expand(const char* src, char* dst, size_t len) {
  size_t n;

  for(n = 0; *src && n < len; src++, n++)
    if(*src == '\\')
      switch(*++src) {
        case '\\': dst[n] = '\\'; break;
        case 'a': dst[n] = '\a'; break;
        case 'b': dst[n] = '\b'; break;
        case 'f': dst[n] = '\f'; break;
        case 't': dst[n] = '\t'; break;
        case 'r': dst[n] = '\r'; break;
        case 'n': dst[n] = '\n'; break;
        case 'v': dst[n] = '\v'; break;
        case '0': dst[n] = '\0'; break;
        default: syslog(LOG_ERR, "invalid escape in %s", src); _exit(1);
      }
    else
      dst[n] = *src;

  return n;
}

/* First argv used for initialisation */
#define INIT_ARGV 2

/* puts prefix, name and suffix into sa, the program ends without memory */
static const char*
path(stralloc* sa, const char* prefix, const char* name, const char* suffix) {
  if(!stralloc_copys(sa, prefix) || !stralloc_cats(sa, name) || !stralloc_cats(sa, suffix) || !stralloc_nul(sa)) {
    syslog(LOG_ERR, "out of memory");
    _exit(1);
  }

  return sa->s;
}

/* writes "pid\n" to the file, 0 on success */
static int
write_pid(const char* file) {
  char num[FMT_ULONG + 1];
  size_t n = fmt_ulong(num, lockpid);
  int fd, ret;

  num[n++] = '\n';

  if((fd = open_trunc(file)) == -1)
    return -1;

  ret = write(fd, num, n) == (ssize_t)n ? 0 : -1;
  close(fd);
  return ret;
}

/* tells if the process which holds the lock file is gone */
static int
stale(const char* file) {
  char num[FMT_ULONG + 1];
  unsigned long pid;
  ssize_t n;
  int fd;

  if((fd = open_read(file)) == -1)
    return 0;

  n = read(fd, num, sizeof(num) - 1);
  close(fd);

  if(n <= 0)
    return 0;

  num[n] = 0;
  return scan_ulong(num, &pid) && pid && kill((pid_t)pid, 0) == -1 && errno == ESRCH;
}

/* the lock of uucp on a tty line: 0 when it is ours, 1 when somebody else
 * holds it, -1 on an error */
static int
lock(const char* ttyname) {
  static stralloc tmp, file;
  char num[FMT_ULONG];
  int i, ret = -1;

  path(&file, "/var/lock/LCK..", ttyname, "");
  num[fmt_ulong(num, lockpid)] = 0;

  if(!stralloc_copys(&tmp, file.s) || !stralloc_cats(&tmp, ".") || !stralloc_cats(&tmp, num) || !stralloc_nul(&tmp))
    return -1;

  unlink(tmp.s);

  if(write_pid(tmp.s))
    return -1;

  /* link() fails when the lock exists, rename() would replace it */
  for(i = 0; i < 2; i++) {
    if(link(tmp.s, file.s) == 0) {
      ret = 0;
      break;
    }

    if(errno != EEXIST)
      break;

    ret = 1;

    if(!stale(file.s))
      break;

    unlink(file.s);
  }

  unlink(tmp.s);
  return ret;
}

static int
unlock(const char* ttyname) {
  static stralloc file;

  return unlink(path(&file, "/var/lock/LCK..", ttyname, ""));
}

int
main(int argc, char* argv[]) {
  static stralloc logname, pidfile, devname;
  char buff[1024];
  struct pollfd pfd[1];
  ssize_t n;
  /* True when initialisation strings
   * must be sent */
  int need_init = 1;
  int init_index = INIT_ARGV;

  if(argc < 2) {
    buffer_putm_internal(buffer_2,
                         "usage: ",
                         argv[0],
                         " line [initialisation string] ...\ne.g. ",
                         argv[0],
                         " ttyACM0 'ATS82=76\\r\\n'\n",
                         NULL);
    buffer_flush(buffer_2);
    return 1;
  }

  if(daemon(0, 0) == -1)
    return 1;

  lockpid = getpid();
  openlog(path(&logname, "montty.", argv[1], ""), 0, LOG_LOCAL0);
  syslog(LOG_INFO, "starting up: pid %d", lockpid);

  if(write_pid(path(&pidfile, "/var/run/montty.", argv[1], ".pid"))) {
    syslog(LOG_ERR, "unable to write pid file %s: %m", pidfile.s);
    return 1;
  }

  path(&devname, "/dev/", argv[1], "");

  if((pfd[0].fd = open(devname.s, O_RDWR | O_NONBLOCK)) < 0) {
    syslog(LOG_ERR, "unable to open monitor file %s: %m", devname.s);
    return 1;
  }

  syslog(LOG_INFO, "monitoring %s", devname.s);
  pfd[0].events = POLLIN | POLLRDNORM | POLLERR;

  for(;;) {
    if(!need_init) {
      /* No initialisation needed, just
       * wait for input */
      syslog(LOG_DEBUG, "waiting for input");

      if(poll(pfd, 1, -1) < 0) {
        syslog(LOG_ERR, "poll(INFTIM) failed: %m");
        return 1;
      }
    }
    /*
     * We have input, or we need to
     * initialise the device; acquire a
     * lock.
     */

    switch(lock(argv[1])) {
      case 0:
        syslog(LOG_DEBUG, "acquired lock");
        /*
         * Now that we have the lock,
         * check if we need to write the
         * initialisation data.
         */

        if(need_init) {
          if(init_index == INIT_ARGV) {
            syslog(LOG_DEBUG, "recycle fd");
            /* Refresh fd */
            close(pfd[0].fd);

            if((pfd[0].fd = open(devname.s, O_RDWR | O_NONBLOCK)) < 0) {
              syslog(LOG_ERR, "unable to re-open monitor file %s: %m", devname.s);
              return 1;
            }
            init_term(pfd[0].fd, B115200);
          }

          if(init_index < argc) {
            size_t len = expand(argv[init_index], buff, sizeof(buff));

            syslog(LOG_DEBUG, "write: %.*s", (int)len, buff);

            if(write(pfd[0].fd, buff, len) != (ssize_t)len) {
              syslog(LOG_ERR, "write failed: %m");
              return 1;
            }
            init_index++;
            sleep(1);
          }

          if(init_index == argc)
            need_init = 0;
          syslog(LOG_DEBUG, "sent init string");
        }
        /* Check if there is still
         * something to read. */

        if(poll(pfd, 1, 0) < 0) {
          syslog(LOG_ERR, "poll(0) failed: %m");
          return 1;
        }

        if(pfd[0].revents & (POLLIN | POLLRDNORM)) {
          if((n = read(pfd[0].fd, buff, sizeof(buff) - 1)) == -1) {
            syslog(LOG_ERR, "read failed: %m");
            return 1;
          }
          syslog(LOG_DEBUG, "read %d bytes", (int)n);
          buff[n] = 0;
          syslog(LOG_INFO, "%s", buff);
        }

        if(unlock(argv[1]) == -1) {
          syslog(LOG_ERR, "unlock error %m");
          return 1;
        }
        syslog(LOG_DEBUG, "lock released");
        break;
      case 1:
        syslog(LOG_DEBUG, "lock in use; sleeping");
        sleep(1);
        /* Someone is using the device,
         * we must re-init it */
        need_init = 1;
        init_index = INIT_ARGV;
        break;
      default: syslog(LOG_ERR, "lock error %m"); sleep(1);
    }
  }
}
