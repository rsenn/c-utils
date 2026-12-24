#include "unit_test.h"
#include "../lib/process.h"
#include "../lib/str.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

/* runs sh -c command with stdout and stderr in one pipe, returns the exit
 * status and what was written in out */
static int
run_sh(const char* command, const char* cwd, char* out, size_t size) {
  char* argv[] = {"sh", "-c", (char*)command, NULL};
  fd_type std[3], p[2];
  size_t got = 0;
  ssize_t n;
  int pid;

  if(pipe(p) == -1)
    return -1;

  /* the child must not keep the reading end */
  fcntl(p[0], F_SETFD, FD_CLOEXEC);

  std[0] = 0;
  std[1] = p[1];
  std[2] = p[1];

  pid = process_create("sh", argv, std, cwd);
  close(p[1]);

  while(got + 1 < size && (n = read(p[0], out + got, size - 1 - got)) > 0)
    got += (size_t)n;

  out[got] = '\0';
  close(p[0]);

  return pid == -1 ? -1 : WEXITSTATUS(process_wait(pid));
}

/*
 * int process_create(const char*, char* const[], fd_type[3], const char*);
 * int process_wait(int);
 */
TEST(test_process_create) {
  char out[64];

  /* one descriptor for stdout and stderr */
  ASSERT_EQ(3, run_sh("echo a; echo b >&2; exit 3", 0, out, sizeof(out)));
  ASSERT_STR_EQUAL("a\nb\n", out);

  ASSERT_EQ(0, run_sh("pwd", "/", out, sizeof(out)));
  ASSERT_STR_EQUAL("/\n", out);

  /* the caller lives on when the directory cannot be used */
  ASSERT_EQ(127, run_sh("pwd", "/nonexistent-directory", out, sizeof(out)));
}

TEST(test_process_create_missing) {
  char* argv[] = {"nonexistent-program", NULL};
  fd_type std[3];
  int pid, null;

  null = open("/dev/null", O_WRONLY);
  std[0] = 0;
  std[1] = std[2] = null;
  pid = process_create(argv[0], argv, std, 0);
  close(null);

  ASSERT_EQ(1, pid > 0);
  ASSERT_EQ(127, WEXITSTATUS(process_wait(pid)));
}

/*
 * char* process_executable(void);
 */
TEST(test_process_executable) {
  char* self = process_executable();

  ASSERT_EQ(1, self != NULL);
  ASSERT_EQ(1, self[0] == '/');
  ASSERT_EQ(0, access(self, X_OK));
}

TESTS(process) {
  RUN(test_process_create);
  RUN(test_process_create_missing);
  RUN(test_process_executable);
}
