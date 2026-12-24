# sig

`lib/sig.h` + `lib/sig/*.c` -- signal handling helpers modeled on djb-style
signal action/block primitives (see `lib/sig.h` in `README.txt`). One
function per file under `lib/sig/`, following the module convention
described in `CLAUDE.md`.

Everything degrades to a no-op (returning -1) on `WINDOWS_NATIVE` builds
unless noted otherwise; `sig.h` supplies `sigset_t`/`sigaction`/
`sigemptyset`-family shims for that case.

Covers only the standard POSIX signal range (1..`NSIG`-1); the
`SIGRTMIN..SIGRTMAX` real-time range is out of scope (see
`lib/sig_internal.h`).

## Installing and removing handlers

```c
int sig_action(int sig, struct sigaction const* new, struct sigaction* old);
int sig_catch(int sig, sighandler_t_ref f);
int sig_ignore(int sig);
```

`sig_action` is a thin, honest wrapper around `sigaction(2)` on POSIX: `new`
and `old` are real `struct sigaction`, passed through untouched. Every
field -- `sa_mask`, `sa_flags` (`SA_RESTART`, `SA_SIGINFO`, `SA_ONSTACK`,
`SA_NODEFER`, ...), `sa_sigaction` for siginfo-style handlers -- is under
the caller's control; nothing is second-guessed, defaulted, or forced.
Returns 0 on success, -1 on failure with `errno` set (as `sigaction(2)`).

`sig_catch(sig, f)` is the common-case convenience: install handler `f` for
`sig` with the full signal set blocked while it runs and `SA_RESTART`
(where available). `sig_ignore(sig)` sets the disposition to `SIG_IGN`.
Both are MT-unsafe. For anything `sig_catch` doesn't cover -- `SA_SIGINFO`
handlers, `SA_ONSTACK` (e.g. catching `SIGSEGV` off a dedicated alternate
stack after a stack overflow), a partial mask, `SA_NODEFER` -- call
`sig_action` directly with a fully-populated `struct sigaction`.

Two macros built on `sig_action`:

```c
#define sig_catcha(sig, ac) sig_action(sig, (ac), 0)
#define sig_restore(sig)    sig_action((sig), &sig_dfl, 0)
```

`sig_catcha` installs a full `struct sigaction const*` directly (equivalent
to calling `sig_action` with no `old` output). `sig_restore(sig)` puts
`sig` back to its default disposition, using the predefined constants:

```c
extern struct sigaction const sig_dfl; /* {.sa_handler = SIG_DFL} */
extern struct sigaction const sig_ign; /* {.sa_handler = SIG_IGN} */
```

## Signals in an event loop

```c
int sig_watch(int sig);
int sig_read(int fd);
```

`sig_watch` catches `sig` with a handler that writes its number into a pipe
(the self-pipe trick) and returns the read end, the same descriptor for every
watched signal. Wait on it with `select`, `poll` or `io_wait`, then call
`sig_read` until it returns 0:

```c
int fd = sig_watch(SIGINT);
sig_watch(SIGTERM);
/* ... fd is readable ... */
while((sig = sig_read(fd)) > 0)
  handle(sig);
```

`sig_restore` ends the watching of a signal. Both functions need POSIX.

## Handler stack

```c
int sig_push(int sig, sighandler_t_ref f);
int sig_pusha(int sig, struct sigaction const* ssa);
int sig_pop(int sig);
```

`sig_push`/`sig_pusha` install a new handler for `sig` while saving the
previous disposition on a fixed-depth per-signal stack (`SIGSTACKSIZE` =
16 entries, `sig.h`; sized per-signal for `1..NSIG-1`, see `lib/sig_internal.h`).
`sig_pop` undoes the most recent push, restoring the disposition that was
active before it. Both directions are MT-unsafe. Returns the resulting
stack depth on success, -1 on failure (`errno` is `EINVAL` for an
out-of-range `sig`, `EFAULT` from `sig_pop` on an empty stack, `ENOBUFS`
from `sig_push`/`sig_pusha` when the stack is full).

```c
void sig_restoreto(const sigset_t* ss, unsigned int n);
```

Bulk helper: for every signal number `1..n` present in `ss`, calls
`sig_restore` on it (restores default disposition). Typically used with a
mask captured earlier (e.g. from `sigprocmask`) to reset everything that
was touched.

## Blocking

```c
int sig_block(int sig);
int sig_unblock(int sig);
int sig_blocknone(void);
int sig_blockset(const void* set);
```

`sig_block`/`sig_unblock` add/remove a single signal from the process
signal mask via `sigprocmask(SIG_BLOCK/SIG_UNBLOCK, ...)`.
`sig_blocknone` clears the mask entirely (`SIG_SETMASK` to the empty set).
`sig_blockset` replaces the mask outright with the given `sigset_t*`. All
four return `sigprocmask`'s result (0 on success, -1 with `errno` set on
failure) rather than assuming it always succeeds.

```c
int sig_shield(void);
int sig_unshield(void);
```

Convenience pair that block/unblock a fixed set of signals in one call --
`SIGTERM`, `SIGQUIT`, `SIGABRT`, `SIGINT`, `SIGPIPE`, `SIGHUP` -- typically
used to protect a critical section from being interrupted.

```c
void sig_pause(void);
```

Blocks until a signal is delivered (`sigsuspend` with an empty mask).

## Name/number lookup

```c
char const* sig_name(int sig);
int sig_number(char const* name);
```

Translate between a signal number and its short name (`"INT"`, `"SEGV"`,
`"USR1"`, ...) via the `sigtable[]` array built in `lib/sig/sig_table.c`
from whichever `SIG*` macros the platform defines. `sig_name` returns
`"???"` for an unknown number; `sig_number` returns 0 for an unknown name
(name lookup is case-insensitive, via `case_diffs`).

## Test helpers

```c
int sigfpe(void);
int sigsegv(void);
```

Raise `SIGFPE`/`SIGSEGV` against the current process (`raise(2)`); return
nonzero on success. Useful for exercising a handler installed with
`sig_catch`/`sig_push`.

## Not covered (yet)

- **Event-loop integration.** No self-pipe or `signalfd` support -- a
  handler installed with `sig_catch`/`sig_action` still has to do its work
  (or hand off some other way) from signal-handler context; there's no
  built-in way to turn a caught signal into something a `select`/`poll`/
  `epoll` loop can wait on.
- **Real-time signals** (`SIGRTMIN..SIGRTMAX`) -- out of scope by design,
  see `lib/sig_internal.h`.

## See also

Man pages for each function live alongside the source in `lib/sig/*.3`
(e.g. `lib/sig/sig_push.3`).
