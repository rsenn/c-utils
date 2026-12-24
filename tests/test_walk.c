#include "unit_test.h"
#include "../lib/walk.h"
#include "../lib/str.h"
#include "../lib/open.h"
#include <unistd.h>
#include <sys/stat.h>

static int
touch(const char* path) {
  int fd = open_trunc(path);

  if(fd < 0)
    return -1;
  close(fd);
  return 0;
}

/*
 * int walk_open(struct walk*, const char*, unsigned);
 * struct walk_ent* walk_read(struct walk*);
 * void walk_close(struct walk*);
 */
TEST(test_walk_read) {
  struct walk w;
  struct walk_ent* e;
  unsigned found = 0;

  mkdir("test_walk.tmp", 0755);
  mkdir("test_walk.tmp/sub", 0755);
  touch("test_walk.tmp/a.txt");
  touch("test_walk.tmp/sub/b.txt");

  ASSERT_EQ(0, walk_open(&w, "test_walk.tmp", 0));

  while((e = walk_read(&w))) {
    if(str_end(e->path, "a.txt"))
      found |= 1;
    else if(str_end(e->path, "sub/b.txt"))
      found |= 2;
  }
  walk_close(&w);

  unlink("test_walk.tmp/sub/b.txt");
  unlink("test_walk.tmp/a.txt");
  rmdir("test_walk.tmp/sub");
  rmdir("test_walk.tmp");

  /* both the file in the directory and the one in its subdirectory */
  ASSERT_EQ(3, found);
}

static int
reverse(const char* a, const char* b) {
  return str_diff(b, a);
}

/*
 * walk_skip, walk_keep, walk_stat, dirlist_sort
 */
TEST(test_walk_skip_keep_stat) {
  struct walk w;
  struct walk_ent* e;
  struct dirlist d;
  arena a;
  int in_skipped = 0, kept = 0, size = -1;

  mkdir("test_walk.tmp", 0755);
  mkdir("test_walk.tmp/skip", 0755);
  mkdir("test_walk.tmp/keep", 0755);
  touch("test_walk.tmp/skip/x");
  touch("test_walk.tmp/keep/y");

  arena_init(&a, &arena_heap, 0);
  d = dirlist_read(&a, "test_walk.tmp", DIRLIST_SORT);
  ASSERT_EQ(2, d.n);
  ASSERT_STR_EQUAL("keep", dirlist_name(d.s));
  ASSERT_EQ(0, dirlist_sort(&a, &d, reverse));
  ASSERT_STR_EQUAL("skip", dirlist_name(d.s));
  arena_free(&a);

  ASSERT_EQ(0, walk_open(&w, "test_walk.tmp", WALK_PRE | WALK_POST));

  while((e = walk_read(&w))) {
    if(e->phase == WALK_PRE && str_equal(e->rel, "skip"))
      walk_skip(&w);
    else if(str_start(e->rel, "skip/"))
      in_skipped = 1;
    else if(str_equal(e->rel, "keep/y")) {
      const struct stat* st = walk_stat(&w);

      size = st ? (int)st->st_size : -1;
      walk_keep(&w);
    } else if(e->phase == WALK_POST && str_equal(e->rel, "keep"))
      kept |= e->kept;
    else if(e->phase == WALK_POST && e->depth == 0)
      kept |= e->kept << 1;
  }
  walk_close(&w);

  unlink("test_walk.tmp/skip/x");
  unlink("test_walk.tmp/keep/y");
  rmdir("test_walk.tmp/skip");
  rmdir("test_walk.tmp/keep");
  rmdir("test_walk.tmp");

  ASSERT_EQ(0, in_skipped);
  ASSERT_EQ(0, size);
  ASSERT_EQ(3, kept); /* the directory and the one above it */
}

#define RUN_WALK_TESTS() \
  RUN(test_walk_read); \
  RUN(test_walk_skip_keep_stat)

TESTS(walk) { RUN_WALK_TESTS(); }
