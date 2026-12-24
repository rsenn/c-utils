#include "unit_test.h"
#include <stdint.h>
#include "../lib/arena.h"
#include "../lib/byte.h"

TEST(test_arena_fixed) {
  arena a;
  char mem[128];
  char* p;

  arena_init_fixed(&a, mem, sizeof(mem));
  ASSERT_EQ(0, arena_used(&a));
  p = arena_alloc(&a, 60, 1); /* the chunk header is in the buffer too */
  ASSERT_EQ(1, p > mem && p + 60 <= mem + sizeof(mem));
  ASSERT_EQ(60, arena_used(&a));
  ASSERT_EQ(1, arena_alloc(&a, 60, 1) == NULL); /* never grows */
  arena_reset(&a);
  ASSERT_EQ(1, arena_alloc(&a, 60, 1) == p);
  arena_free(&a);
  ASSERT_EQ(1, arena_alloc(&a, 1, 1) == NULL);
}

TEST(test_arena_heap) {
  arena a;
  arena_pos pos;
  char *p, *q;
  size_t used;

  arena_init(&a, &arena_heap, 128);
  p = arena_strndup(&a, "hello", 3);
  ASSERT_STR_EQUAL("hel", p);
  q = arena_alloc(&a, 8, 8);
  ASSERT_EQ(0, (int)((uintptr_t)q % 8));
  ASSERT_EQ(1, arena_allocn(&a, 16, (size_t)-1 / 8, 1) == NULL); /* overflow */

  q = arena_dup(&a, "abcd", 4);
  ASSERT_EQ(1, arena_grow(&a, q, 4, 1000) == NULL); /* never moves */
  ASSERT_EQ(1, arena_grow(&a, q, 4, 20) == q);
  ASSERT_EQ(0, byte_diff(q, 4, "abcd"));
  ASSERT_EQ(0, q[19]);
  arena_trim(&a, q, 20, 8);
  ASSERT_EQ(1, arena_alloc(&a, 1, 1) == q + 8);

  used = arena_used(&a);
  pos = arena_tell(&a);
  ASSERT_EQ(1, arena_alloc(&a, 5000, 1) != NULL);
  arena_rewind(&a, pos);
  ASSERT_EQ(used, arena_used(&a));
  ASSERT_STR_EQUAL("hel", p);
  arena_free(&a);
  ASSERT_EQ(0, arena_used(&a));
}

TESTS(arena) {
  RUN(test_arena_fixed);
  RUN(test_arena_heap);
}
