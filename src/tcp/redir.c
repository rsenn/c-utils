/*
 *  Copyright (c) 1996-1999  Sam Creasey <sammy@oh.verio.com>
 *  Copyright (c) 1996       Nigel Metheringham <Nigel.Metheringham@ThePLAnet.net>
 *  Copyright (c) 2016       Joachim Nilsson <troglobit@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.

 * You should have received a copy of the GNU Lesser General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 */

#include "../../lib/alloc.h"
#include "../../lib/buffer.h"
#include "../../lib/byte.h"
#include "../../lib/case.h"
#include <stdlib.h>
#include "../../lib/fmt.h"
#include "../../lib/scan.h"
#include "../../lib/str.h"
#include "../../lib/uint32.h"
#include "../../lib/unix.h"
#include <signal.h>
#include <unistd.h>
#include <syslog.h>
#include <sys/types.h>
// #include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
// #include <sys/wait.h>
// #include <netinet/in.h>
// #include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>

#ifdef USE_TCP_WRAPPERS
#include <tcpd.h>
#endif

#define FTP_PORT 1
#define FTP_PASV 2

#define REDIR_IN 1
#define REDIR_OUT 0

int inetd = 0;
int background = 1;
int timeout = 0;
int loglevel = LOG_NOTICE;
int do_syslog = 0;
int transproxy = 0;

char* target_addr = NULL;
int target_port = 0;
char* local_addr = NULL;
int local_port = 0;
char* bind_addr = NULL;

#ifndef NO_FTP
int ftp = 0;
#endif

#ifndef NO_SHAPER
int max_bandwidth = 0;
int random_wait = 0;
int wait_in_out = 3; /* bit 0: wait for "in", bit 1:
                        wait for "out" */
int wait_in = 1;
int wait_out = 1;
#endif

size_t bufsize = 8192;
char* connect_str = NULL; /* CONNECT string passed to
                             proxy */
char* ident = NULL;

/* prototype anything needing it */
static int client_accept(int sd, struct sockaddr_in* target);
static int server_socket(char* addr, int port, int fail);

#ifndef NO_SHAPER
/* Used in this program to write
   something in a socket, it has the
   same parameters and return value as
   "write", but with the flag "in": true

   if
   it's the "in" socket and false if
   it's the "out" socket */
static inline ssize_t
redir_write(int fd, const void* buf, size_t size, int in) {
  ssize_t result;
  int wait;

  wait = in ? wait_in : wait_out;

  if(random_wait > 0 && wait) {
    fd_set empty;
    struct timeval waitbw; /* for bandwidth */
    int rand_time;

    FD_ZERO(&empty);

    rand_time = uint32_random() % (random_wait * 2);
    syslog(LOG_DEBUG, "random wait: %u", rand_time);
    waitbw.tv_sec = rand_time / 1000;
    waitbw.tv_usec = (rand_time % 1000) * 1000;

    select(1, &empty, NULL, NULL, &waitbw);
  }

  result = write(fd, buf, size);

  if(max_bandwidth > 0 && wait) {
    fd_set empty;
    unsigned long bits;
    struct timeval waitbw; /* for bandwidth */

    FD_ZERO(&empty);

    /* wait to be sure tu be below the
     * allowed bandwidth */
    bits = size * 8;
    syslog(LOG_DEBUG, "bandwidth wait: %lu", 1000 * bits / max_bandwidth);
    waitbw.tv_sec = bits / max_bandwidth;
    waitbw.tv_usec = (1000000 * (bits % max_bandwidth)) / max_bandwidth;

    select(1, &empty, NULL, NULL, &waitbw);
  }

  return result;
}
#else
/* macro if traffic shaper is disabled
 */
#define redir_write(fd, buf, size, in) write(fd, buf, size)
#endif

static int
usage(const char* prognm, int code) {
  buffer_putm_internal(
      buffer_1,
      "\nUsage: ",
      prognm,
      " [-hinspv] [-b IP] [-f TYPE] [-I NAME] [-l LEVEL] [-t SEC]\n"
      "             [-x STR] [-m BPS] [-o FLAG] [-w MSEC] [-z BYTES]\n"
      "             [SRC]:PORT [DST]:PORT\n"
      "\nOptions:\n"
      " -b, --bind=IP            Force specific IP to bind() to when listening for\n"
      "                          incoming connections.  Not applicable with -p\n"
#ifndef NO_FTP
      " -f, --ftp=TYPE           Redirect FTP connections.  Where type is\n"
      "                          one of: 'port', 'pasv', or 'both'\n"
#endif
      " -h, --help               Show this help text\n"
      " -i, --inetd              Run from inetd, SRC:PORT comes from stdin\n"
      " -I, --ident=NAME         Identity, tag syslog messages with NAME\n"
      " -l, --loglevel=LEVEL     Set log level: none, err, notice*, info, debug\n"
      " -n, --foreground         Run in foreground, do not detach from terminal\n"
      " -p, --transproxy         Run in Linux's transparent proxy mode\n"
      " -s, --syslog             Log messages to syslog\n"
      " -t, --timeout=SEC        Set timeout to SEC seconds, default off (0)\n"
      " -v, --version            Show program version\n"
      " -x, --connect=STR        CONNECT string passed to proxy server\n"
#ifndef NO_SHAPER
      "\nTraffic Shaping:\n"
      " -m, --max-bandwidth=BPS  Limit the bandwidth to BPS bits/second\n"
      " -o, --wait-in-out=FLAG   Wait for in(1), out(2), or in&out(3)\n"
      " -w, --random-wait=MSEC   Wait MSEC milliseconds before each packet\n"
      " -z, --bufsize=BYTES      Size of the traffic shaping buffer\n"
#endif
      "\nSRC and DST are optional, the default is 0.0.0.0 (ANY)\n\n",
      NULL);
  buffer_flush(buffer_1);
  return code;
}

/* the number at the start of s, 0 without one */
static long
number(const char* s) {
  long n = 0;

  scan_long(s, &n);
  return n;
}

/* the level names of glibc's SYSLOG_NAMES, which not every libc has */
static const struct {
  const char* name;
  int value;
} priorities[] = {
    {"alert", LOG_ALERT},     {"crit", LOG_CRIT},     {"debug", LOG_DEBUG}, {"emerg", LOG_EMERG},
    {"err", LOG_ERR},         {"error", LOG_ERR},     {"info", LOG_INFO},   {"notice", LOG_NOTICE},
    {"panic", LOG_EMERG},     {"warn", LOG_WARNING},  {"warning", LOG_WARNING},
};

static int
loglvl(char* level) {
  int i;

  for(i = 0; i < (int)(sizeof(priorities) / sizeof(priorities[0])); i++)
    if(str_equal(priorities[i].name, level))
      return priorities[i].value;

  return number(level);
}

static int
parse_port(char* arg) {
  struct servent* s;

  if((s = getservbyname(arg, "tcp")))
    return ntohs(s->s_port);

  return number(arg);
}

static int
parse_ipport(char* arg, char* buf, size_t len) {
  size_t i;

  if(!arg || !buf || !len)
    return -1;

  i = str_chr(arg, ':');

  if(!arg[i])
    return -1;

  arg[i] = 0;
  str_copyn(buf, arg, len);

  return parse_port(arg + i + 1);
}

static void
parse_args(int argc, char* argv[]) {
  static const struct unix_longopt long_options[] = {{"help", 0, 0, 'h'},
                                         {"bind_addr", 1, 0, 'b'},
                                         {"bind", 1, 0, 'b'},
                                         {"timeout", 1, 0, 't'},
                                         {"inetd", 0, 0, 'i'},
                                         {"ident", 1, 0, 'I'},
                                         {"loglevel", 1, 0, 'l'},
                                         {"name", 1, 0, 'I'},
                                         {"syslog", 0, 0, 's'},
                                         {"foreground", 0, 0, 'n'},
                                         {"connect", 1, 0, 'x'},
#ifndef NO_FTP
                                         {"ftp", 1, 0, 'f'},
#endif
                                         {"transproxy", 0, 0, 'p'},
#ifndef NO_SHAPER
                                         {"bufsize", 1, 0, 'z'},
                                         {"max_bandwidth", 1, 0, 'm'}, /* compat */
                                         {"max-bandwidth", 1, 0, 'm'},
                                         {"random_wait", 1, 0, 'w'}, /* compat */
                                         {"random-wait", 1, 0, 'w'},
                                         {"wait_in_out", 1, 0, 'o'}, /* compat */
                                         {"wait-in-out", 1, 0, 'o'},
#endif
#ifdef COMPAT_OPTIONS
                                         {"caddr", 1, 0, 128},
                                         {"cport", 1, 0, 129},
                                         {"laddr", 1, 0, 130},
                                         {"lport", 1, 0, 131},
#endif
                                         {"version", 0, 0, 'v'},
                                         {0, 0, 0, 0}};

  int opt, compat = 0;
  char src[INET6_ADDRSTRLEN] = "", dst[INET6_ADDRSTRLEN] = "";
#ifndef NO_FTP
  char* ftp_type = NULL;
#define FTP_OPTS "f:"
#else
#define FTP_OPTS ""
#endif

#ifndef NO_SHAPER
#define SHAPER_OPTS "m:o:w:z:"
#else
#define SHAPER_OPTS ""
#endif
  const char* prognm = str_basename(argv[0]);

  while((opt = unix_getopt_long(argc, argv, "b:hiI:l:npst:vx:" FTP_OPTS SHAPER_OPTS, long_options, NULL)) != -1) {
    switch(opt) {
      case 'b': bind_addr = unix_optarg; break;

#ifndef NO_FTP
      case 'f':
        ftp_type = unix_optarg;

        if(!ftp_type)
          exit(usage(prognm, 1));
        break;
#endif

      case 'h': exit(usage(prognm, 0));

      case 'i': inetd++; break;

      case 'I':
        /* This is the ident which is
         * added to syslog messages */
        ident = unix_optarg;
        break;

      case 'l':
        loglevel = loglvl(unix_optarg);

        if(-1 == loglevel)
          exit(usage(prognm, 1));
        break;

      case 'n':
        background = 0;

        do_syslog--;
        break;

      case 'p': transproxy++; break;

      case 's': do_syslog++; break;

      case 't': timeout = number(unix_optarg); break;

#ifndef NO_SHAPER
      case 'm': max_bandwidth = number(unix_optarg); break;

      case 'o':
        wait_in_out = number(unix_optarg);
        wait_in = wait_in_out & 1;
        wait_out = wait_in_out & 2;
        break;

      case 'w': random_wait = number(unix_optarg); break;

      case 'z':
        bufsize = (unsigned int)number(unix_optarg);

        if(bufsize < 256) {
          syslog(LOG_ERR, "Too small buffer (%zd), must be at least 256 bytes!", bufsize);
          exit(usage(prognm, 1));
        }
        break;
#endif
      case 'v': buffer_putsflush(buffer_1, "1.0\n"); exit(0);

      case 'x': connect_str = unix_optarg; break;
#ifdef COMPAT_OPTIONS
      case 128: /* --caddr=1.2.3.4 */
        compat = 1;
        target_addr = str_dup(unix_optarg);
        break;

      case 129: /* --cport=80 */
        compat = 1;
        target_port = parse_port(unix_optarg);
        break;

      case 130: /* --laddr=127.0.0.1 */
        compat = 1;
        local_addr = str_dup(unix_optarg);
        break;

      case 131: /* --lport=8080 */
        compat = 1;
        local_port = parse_port(unix_optarg);
        break;
#endif
      default: exit(usage(prognm, 1));
    }
  }

  if(compat) {
    background = 0;

    do_syslog--;
    goto done;
  }

  if(unix_optind >= argc)
    exit(usage(prognm, 2));

  if(inetd) {
    /* In inetd mode we redirect from
     * src=stdin to dst:port */
    target_port = parse_ipport(argv[unix_optind], dst, sizeof(dst));

    if(str_len(dst) > 1)
      target_addr = str_dup(dst);
  } else {
    /* We need at least [src]:port, if
     * src is left out we listen to any
     */
    local_port = parse_ipport(argv[unix_optind++], src, sizeof(src));

    if(-1 == local_port)
      exit(usage(prognm, 3));

    if(str_len(src) > 1)
      local_addr = str_dup(src);

    target_port = parse_ipport(argv[unix_optind], dst, sizeof(dst));

    if(str_len(dst) > 1)
      target_addr = str_dup(dst);
  }

done:

  if(!ident)
    ident = (char*)prognm;

#ifndef NO_FTP
  /* some kind of ftp being forwarded?
   */

  if(ftp_type) {
    if(str_len(ftp_type) >= 4 && !case_diffb(ftp_type, 4, "port"))
      ftp = FTP_PORT;
    else if(str_len(ftp_type) >= 4 && !case_diffb(ftp_type, 4, "pasv"))
      ftp = FTP_PASV;
    else if(str_len(ftp_type) >= 4 && !case_diffb(ftp_type, 4, "both"))
      ftp = FTP_PORT | FTP_PASV;
    else
      exit(usage(prognm, 1));
  }
#endif
}

#ifndef NO_FTP
/* with the --ftp option, this one
   changes passive mode replies from the
   ftp server to point to a new
   redirector which we spawn, now it
   also change the PORT commando when
   the client accept the
   dataconnection */

/* "(a,b,c,d,e,f" or " a,b,c,d,e,f", six numbers below 256 */
static int
scan_address(const char* s, unsigned long addr[6]) {
  size_t n;
  int i;

  if(*s)
    s++;

  for(i = 0; i < 6; i++) {
    if(i && *s++ != ',')
      return 0;

    if(!(n = scan_ulong(s, &addr[i])) || addr[i] > 255)
      return 0;

    s += n;
  }

  return 1;
}

/* "a,b,c,d,e,f" of the address of sockname, returns the length */
static size_t
fmt_address(char* dest, const struct sockaddr_in* sockname) {
  const unsigned char* ip = (const unsigned char*)&sockname->sin_addr;
  const unsigned char* port = (const unsigned char*)&sockname->sin_port;
  size_t n = 0;
  int i;

  for(i = 0; i < 6; i++) {
    if(i)
      dest[n++] = ',';

    n += fmt_ulong(dest + n, i < 4 ? ip[i] : port[i - 4]);
  }

  return n;
}

void
ftp_clean(int send, char* buf, ssize_t* bytes, int ftpsrv) {
  char* port_start;
  unsigned long addr[6];
  int lport, rport;
  int sd;
  socklen_t socksize = sizeof(struct sockaddr_in);
  struct sockaddr_in newsession;
  struct sockaddr_in sockname;

  /* a PORT command of the client or the passive mode reply of the server */
  if(*bytes < 4 || byte_diff(buf, ftpsrv ? 3 : 4, ftpsrv ? "227" : "PORT")) {
    redir_write(send, buf, (*bytes), REDIR_OUT);
    return;
  }

  port_start = buf + str_chr(buf, ftpsrv ? '(' : ' ');

  /* parse the old address out of the buffer */
  if(!scan_address(port_start, addr)) {
    redir_write(send, buf, (*bytes), REDIR_OUT);
    return;
  }

  /* get the outside interface so we can
   * listen */

  if(getsockname(send, (struct sockaddr*)&sockname, &socksize) != 0) {
    syslog(LOG_ERR, "Failed getsockname(): %m");
    exit(1);
  }

  rport = (addr[4] << 8) | addr[5];

  /* we need to listen on a port for the
     incoming connection. we will use
     the port 0, so let the system pick
     one. */
  {
    char ip[FMT_ULONG * 4];
    size_t n = 0;
    int i;

    for(i = 0; i < 4; i++) {
      if(i)
        ip[n++] = '.';

      n += fmt_ulong(ip + n, ((const unsigned char*)&sockname.sin_addr)[i]);
    }

    ip[n] = 0;
    sd = server_socket(ip, 0, 1);
  }

  if(sd == -1) {
    syslog(LOG_ERR, "Failed creating server socket: %m");
    exit(1);
  }

  /* get the real info */

  if(getsockname(sd, (struct sockaddr*)&sockname, &socksize) < 0) {
    syslog(LOG_ERR, "Failed getsockname(): %m");
    exit(1);
  }

  lport = ntohs(sockname.sin_port);

  /* send the new port and address on */
  {
    size_t n = str_copy(buf, ftpsrv ? "227 Entering Passive Mode (" : "PORT ");

    n += fmt_address(buf + n, &sockname);

    if(ftpsrv)
      buf[n++] = ')';

    buf[n++] = '\r';
    buf[n++] = '\n';
    *bytes = n;
  }

  newsession.sin_port = htons(rport);
  newsession.sin_family = AF_INET;
  {
    unsigned char* ip = (unsigned char*)&newsession.sin_addr;
    int i;

    for(i = 0; i < 4; i++)
      ip[i] = addr[i];
  }

  syslog(LOG_DEBUG, "ftpdata server ip: %s", inet_ntoa(newsession.sin_addr));
  syslog(LOG_DEBUG, "ftpdata server port: %d", rport);
  syslog(LOG_DEBUG, "listening for ftpdata on port %d", lport);
  syslog(LOG_DEBUG, "listening for ftpdata on addr %s", inet_ntoa(sockname.sin_addr));

  /* now that we're bound and listening,
     we can safely send the new string
     without fear of them getting a
     connection refused. */
  redir_write(send, buf, (*bytes), REDIR_OUT);

  /* make a new process to handle the
     dataconnection correctly, for the
     PASV mode this isn't a problem
     because after sending the PASV
     command, the data connection, get
     active. For the PORT command the
     server must send a success, if
     starting here with the copyloop
     the success command never arrive
     the client.*/

  switch(fork()) {
    case -1: /* Error */ syslog(LOG_ERR, "Failed calling fork(): %m"); exit(1);

    case 0: /* Child */
      /* turn off ftp checking while the
       * data connection is active */
      ftp = 0;
      client_accept(sd, &newsession);
      close(sd);
      exit(0);

    default: /* Parent */ close(sd); break;
  }
}
#endif

static void
copyloop(int insock, int outsock, int timeout_secs) {
  int max_fd; /* Maximum numbered fd
                 used */
  struct timeval timeout;
  ssize_t bytes;
  ssize_t bytes_in = 0;
  ssize_t bytes_out = 0;
  unsigned int start_time, end_time;
  char* buf;

  /* Record start time */
  start_time = (unsigned int)time(NULL);

  if(insock > outsock)
    max_fd = insock;
  else
    max_fd = outsock;

  buf = alloc(bufsize + 128);

  if(!buf) {
    syslog(LOG_ERR, "Failed allocating session buffer: %m");
    goto no_mem;
  }

  syslog(LOG_DEBUG, "Entering copyloop() - timeout is %d", timeout_secs);

  for(;;) {
    fd_set iofds;

    FD_ZERO(&iofds);
    FD_SET(insock, &iofds);
    FD_SET(outsock, &iofds);

    /* Set up timeout, Linux returns
     * seconds left in this structure
     * so we have to reset it before
     * each select(). */
    timeout.tv_sec = timeout_secs;
    timeout.tv_usec = 0;

    if(select(max_fd + 1, &iofds, NULL, NULL, (timeout_secs ? &timeout : NULL)) <= 0) {
      syslog(LOG_DEBUG, "Connection timeout: %d sec", timeout_secs);
      break;
    }

    if(FD_ISSET(insock, &iofds)) {
      bytes = read(insock, buf, bufsize - 1);

      if(bytes <= 0)
        break;

      /* Make sure to terminate buffer
       * before passing it to
       * ftp_clean() */
      buf[bytes] = 0;

#ifndef NO_FTP
      if(ftp & FTP_PORT)
        /* if we're correcting FTP,
           lookup for a PORT commando in
           the buffer, if yes change
           this and establish a new
           redirector for the data */
        ftp_clean(outsock, buf, &bytes, 0);
      else
#endif

          if(redir_write(outsock, buf, bytes, REDIR_OUT) != bytes)
        break;
      bytes_out += bytes;
    }

    if(FD_ISSET(outsock, &iofds)) {
      bytes = read(outsock, buf, bufsize - 1);

      if(bytes <= 0)
        break;

      /* Make sure to terminate buffer
       * before passing it to
       * ftp_clean() */
      buf[bytes] = 0;

#ifndef NO_FTP
      /* if we're correcting for PASV on
       * ftp redirections, then fix buf
       * and bytes to have the new
       * address, among other things */

      if(ftp & FTP_PASV)
        ftp_clean(insock, buf, &bytes, 1);
      else
#endif

          if(redir_write(insock, buf, bytes, REDIR_IN) != bytes)
        break;
      bytes_in += bytes;
    }
  }
  alloc_free(buf);
no_mem:
  shutdown(insock, SHUT_RDWR);
  shutdown(outsock, SHUT_RDWR);
  close(insock);
  close(outsock);
  end_time = (unsigned int)time(NULL);
  syslog(LOG_INFO, "Disconnect after %d sec, %ld bytes in, %ld bytes out", (end_time - start_time), bytes_in, bytes_out);
}

void
doproxyconnect(int socket) {
  int x;
  char buf[128];
  size_t n;

  if(str_len(connect_str) > sizeof(buf) - 32)
    exit(1);

  /* write CONNECT string to proxy */
  n = str_copy(buf, "CONNECT ");
  n += str_copy(buf + n, connect_str);
  n += str_copy(buf + n, " HTTP/1.0\r\n\r\n");
  x = write(socket, buf, n);

  if(x < 1) {
    syslog(LOG_ERR, "Failed writing to proxy: %m");
    exit(1);
  }

  /* now read result */
  x = read(socket, (char*)&buf, sizeof(buf));

  if(x < 1) {
    syslog(LOG_ERR, "Failed reading reply from proxy: %m");
    exit(1);
  }
  /* no more error checking for now --
   * something should be added later */
  /* HTTP/1.0 200 Connection established
   */
}

#ifdef USE_TCP_WRAPPERS
static int
verify_request(int sd) {
  struct request_info ri;

  request_init(&ri, RQ_DAEMON, ident, RQ_FILE, sd, 0);
  sock_host(&ri);
  sock_hostname(ri.client);
  sock_hostaddr(ri.client);

  if(!hosts_access(&ri)) {
    syslog(LOG_WARNING, "Connection from %s DENIED", eval_client(&ri));
    refuse(&ri);
    return -1;
  }

  syslog(LOG_INFO, "Connection from %s ALLOWED", eval_client(&ri));

  return 0;
}
#endif /* USE_TCP_WRAPPERS */

static int
target_init(char* addr, int port, struct sockaddr_in* target) {
  target->sin_family = AF_INET;
  target->sin_port = htons(port);

  if(addr) {
    struct hostent* hp;

    hp = gethostbyname(addr);

    if(!hp) {
      syslog(LOG_ERR, "Unknown host %s", addr);
      return -1;
    }

    syslog(LOG_DEBUG, "target is %s:%d", addr, port);
    byte_copy(&target->sin_addr, hp->h_length, hp->h_addr);
  } else {
    syslog(LOG_DEBUG, "target is default, 0.0.0.0:%d", port);
    target->sin_addr.s_addr = htonl(inet_addr("0.0.0.0"));
  }

  return 0;
}

static int
target_connect(int client, struct sockaddr_in* target) {
  int sd;
  struct sockaddr_in peer, addr_out;
  socklen_t peerlen = sizeof(peer);

  byte_zero(&peer, sizeof(peer));
  byte_zero(&addr_out, sizeof(addr_out));

#ifdef USE_TCP_WRAPPERS
  if(verify_request(client))
    return -1;
#endif /* USE_TCP_WRAPPERS */

  if(!getpeername(client, (struct sockaddr*)&peer, &peerlen)) {
    syslog(LOG_DEBUG, "peer IP is %s", inet_ntoa(peer.sin_addr));
    syslog(LOG_DEBUG, "peer socket is %d", ntohs(peer.sin_port));
  }

  syslog(LOG_DEBUG, "target IP address is %s", inet_ntoa(target->sin_addr));
  syslog(LOG_DEBUG, "target port is %d", ntohs(target->sin_port));

  if(transproxy) {
    byte_copy(&addr_out, sizeof(struct sockaddr_in), &peer);
    addr_out.sin_port = 0;
  }

  /* Set up outgoing IP addr (optional)
   */

  if(bind_addr && !transproxy) {
    struct hostent* hp;

    addr_out.sin_family = AF_INET;
    addr_out.sin_port = 0;
    hp = gethostbyname(bind_addr);

    if(!hp) {
      syslog(LOG_ERR, "Failed resolving outbound IP address, %s: %m", bind_addr);
      return -1;
    }

    byte_copy(&addr_out.sin_addr, hp->h_length, hp->h_addr);
    syslog(LOG_DEBUG, "IP address for target is %s", inet_ntoa(addr_out.sin_addr));
  }

  sd = socket(AF_INET, SOCK_STREAM, 0);

  if(sd < 0) {
    syslog(LOG_ERR, "Failed creating target socket: %m");
    return -1;
  }

  if(bind_addr || transproxy) {
    if(bind(sd, (struct sockaddr*)&addr_out, sizeof(addr_out)) < 0) {
      syslog(LOG_ERR, "Failed binding to outbound address: %m");
      close(sd);
      return -1;
    }
  }

  if(connect(sd, (struct sockaddr*)target, sizeof(*target)) < 0) {
    syslog(LOG_ERR, "Failed connecting to target %s: %m", inet_ntoa(target->sin_addr));
           close(sd);
           return -1;
  }

  syslog(LOG_INFO, "Connecting %s:%d to %s:%d", inet_ntoa(peer.sin_addr), ntohs(peer.sin_port), inet_ntoa(target->sin_addr), ntohs(target->sin_port));

         return sd;
}

static int
client_accept(int sd, struct sockaddr_in* target) {
  int client, status;

  syslog(LOG_DEBUG, "Waiting for client to connect on server socket ...");
  client = accept(sd, NULL, NULL);

  if(client < 0) {
    syslog(LOG_ERR, "Failed calling accept(): %m");

    switch(errno) {
      case EHOSTUNREACH:
      case ECONNRESET:
      case ETIMEDOUT: return 0; /* non-fatal errors */

      default:
        return 1; /* all other errors
                     assumed fatal */
    }
  }

  /*
   * Double fork here so we don't have
   * to wait later This detaches us from
   * our parent so that the parent does
   * not need to pick up dead kids
   * later.
   *
   * This needs to be done before the
   * hosts_access stuff, because
   * extended hosts_access options
   * expect to be run from a child.
   */

  switch(fork()) {
    case -1: /* Error */
      syslog(LOG_ERR, "Server failed fork(): %m");
      close(client);
      return 1;

    case 0: /* Child */ break;

    default: /* Parent */
      /* Wait for child (who has forked
       * off grandchild) */
      (void)wait(&status);

      /* Close sockets to prevent
       * confusion */
      close(client);
      return 0;
  }

  /* We are now the first child. Fork
   * again and exit */

  switch(fork()) {
    case -1: /* Error */ syslog(LOG_ERR, "Failed duoble fork(): %m"); exit(1);

    case 0: /* Child */ break;

    default: /* Parent */ exit(0);
  }

  /* We are now the grandchild */
  sd = target_connect(client, target);

  if(sd < 0)
    exit(1);

  /* do proxy stuff */

  if(connect_str)

    doproxyconnect(sd);

#ifndef NO_SHAPER
  /* initialise random number if
   * necessary */

  if(random_wait > 0)
    uint32_seed(0, 0);
#endif

  copyloop(client, sd, timeout);
  exit(0);

  return 0;
}

/*
 * bind to a new socket, we do this out
 * here because passive-fixups are going
 * to call it too, and there's no sense
 * dupliciting the code.
 *
 * fail is true if we should just return
 * a -1 on error, false if we should
 * bail.
 */
static int
server_socket(char* addr, int port, int fail) {
  int ret, sd;
  struct sockaddr_in server;
  int reuse_addr = 1;                /* allow address reuse */
  struct linger linger_opt = {0, 0}; /* do not linger */

  /*
   * Get a socket to work with.  This
   * socket will be in the Internet
   * domain, and will be a stream
   * socket.
   */
  sd = socket(AF_INET, SOCK_STREAM, 0);

  if(sd < 0) {
    if(fail)
      return -1;

    syslog(LOG_ERR, "Failed creating server socket: %m");
    exit(1);
  }

  byte_zero(&server, sizeof(server));
  server.sin_family = AF_INET;
  server.sin_port = htons(port);

  if(addr != NULL) {
    struct hostent* hp;

    hp = gethostbyname(addr);

    if(!hp) {
      if(fail) {
        close(sd);
        return -1;
      }

      syslog(LOG_ERR, "Cannot resolve hostname %s: %m", addr);
      exit(1);
    }

    syslog(LOG_DEBUG, "listening on %s:%d", addr, port);
    byte_copy(&server.sin_addr, hp->h_length, hp->h_addr);
  } else {
    syslog(LOG_DEBUG, "local IP is default, listening on 0.0.0.0:%d", port);
    server.sin_addr.s_addr = htonl(inet_addr("0.0.0.0"));
  }

  ret = setsockopt(sd, SOL_SOCKET, SO_REUSEADDR, &reuse_addr, sizeof(reuse_addr));

  if(ret != 0) {
    if(fail) {
      close(sd);
      return -1;
    }

    syslog(LOG_ERR, "Failed setting socket option SO_REUSEADDR: %m");
    exit(1);
  }

  ret = setsockopt(sd, SOL_SOCKET, SO_LINGER, &linger_opt, sizeof(linger_opt));

  if(ret != 0) {
    if(fail) {
      close(sd);
      return -1;
    }

    syslog(LOG_ERR, "Failed setting socket option SO_LINGER: %m");
    exit(1);
  }

  /*
   * Try to bind the address to the
   * socket.
   */

  if(bind(sd, (struct sockaddr*)&server, sizeof(server)) < 0) {
    if(fail) {
      close(sd);
      return -1;
    }

    syslog(LOG_ERR, "Failed binding server socket: %m");
    exit(1);
  }

  /*
   * Listen on the socket.
   */

  if(listen(sd, 10) < 0) {
    if(fail) {
      close(sd);
      return -1;
    }

    syslog(LOG_ERR, "Failed calling listen() on server socket: %m");
    exit(1);
  }

  return sd;
}

int
daemonize(int nochdir, int noclose) {
  if(!nochdir && chdir("/"))
    return -1;

  if(!noclose) {
    int fd, failed = 0;

    if((fd = open("/dev/null", O_RDWR)) < 0)
      return -1;

    if(dup2(fd, 0) < 0 || dup2(fd, 1) < 0 || dup2(fd, 2) < 0)
      failed++;

    if(fd > 2)
      close(fd);

    if(failed)
      return -1;
  }

  switch(fork()) {
    case 0: break;
    case -1: return -1;
    default: exit(0);
  }

  if(setsid() < 0)
    return -1;

  switch(fork()) {
    case 0: break;
    case -1: return -1;
    default: exit(0);
  }

  return 0;
}

int
main(int argc, char* argv[]) {
  int log_opts = LOG_PID | LOG_CONS | LOG_NDELAY;

  parse_args(argc, argv);

#ifdef LOG_PERROR
  if(!background && do_syslog < 1)
    log_opts |= LOG_PERROR;
#endif
  openlog(ident, log_opts, LOG_DAEMON);
  setlogmask(LOG_UPTO(loglevel));

  if(inetd) {
    int sd;
    struct sockaddr_in target;

    byte_zero(&target, sizeof(target));

    if(target_init(target_addr, target_port, &target))
      return 1;

    sd = target_connect(STDIN_FILENO, &target);

    if(sd < 0)
      return 1;

    copyloop(STDIN_FILENO, sd, timeout);
  } else {
    int sd;

    if(background) {
      syslog(LOG_DEBUG, "Daemonizing ...");

      if(-1 == daemonize(0, 0)) {
        syslog(LOG_ERR, "Failed daemonizing: %m");
        return 1;
      }
    }

    sd = server_socket(local_addr, local_port, 0);

    if(sd == -1) {
      syslog(LOG_ERR, "Failed server_socket(): %m");
      return 1;
    }

    for(;;) {
      struct sockaddr_in target;

      byte_zero(&target, sizeof(target));

      if(target_init(target_addr, target_port, &target))
        return 1;

      if(client_accept(sd, &target))
        return 1;
    }
  }

  return 0;
}
