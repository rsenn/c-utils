#ifndef SELECT_H
#define SELECT_H

#include "socket.h"

/* sysdep: +sysselect */

#include <sys/types.h>

/* its <windows.h> leaves out fd_set and struct timeval */
#ifdef __ORANGEC__
#include <winsock.h>
#endif

#if !WINDOWS_NATIVE
#include <sys/time.h>
#include <sys/select.h>
#endif

/* braindead BSD uses bzero in FD_ZERO but doesn't #include string.h */
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(_WINSOCKAPI_) && !defined(_WINSOCK2API_) && !defined(__ORANGEC__)
extern int select(int, fd_set*, fd_set*, fd_set*, struct timeval*);
#endif

#ifdef __cplusplus
}
#endif
#endif
