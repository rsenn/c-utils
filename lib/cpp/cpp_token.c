#include "../cpp_internal.h"
#include "../alloc.h"
#include "../errmsg.h"
#include <stdlib.h>

/* Create a new token. */
cpp_token*
cpp_token_new(cpp_ctx* pp, cpp_token_kind kind, char* start, char* end) {
  cpp_token* tok;

  if((tok = alloc_zero(sizeof(cpp_token)))) {
    tok->kind = kind;
    tok->loc = start;
    tok->len = end - start;
    tok->file = pp->cur_file ? cpp_file_dup(pp->cur_file) : 0;
    tok->filename = pp->cur_file ? pp->cur_file->display_name : 0;
    tok->at_bol = pp->bol;
    tok->has_space = pp->has_sp;
  }

  pp->bol = pp->has_sp = 0;
  return tok;
}

cpp_token*
cpp_token_eof(cpp_token* tok) {
  cpp_token* t;

  if((t = cpp_token_copy(tok))) {
    t->kind = TK_EOF;
    t->len = 0;
  }

  return t;
}

cpp_token*
cpp_token_free(cpp_token* tok) {
  cpp_token* next = tok->next;

  if(tok->file)
    cpp_file_free(tok->file);

  alloc_free(tok);
  return next;
}

cpp_token*
cpp_token_copy(cpp_token* tok) {
  cpp_token* t;

  /* the callers chain the result: like cpp_error() this ends the program */
  if(!(t = alloc_zero(sizeof(cpp_token)))) {
    errmsg_warnsys("out of memory", (char*)0);
    exit(1);
  }

  *t = *tok;

  if(t->file)
    cpp_file_dup(t->file);

  t->next = NULL;
  return t;
}

/* Append tok2 to the end of tok1. */
cpp_token*
cpp_token_append(cpp_token* tok1, cpp_token* tok2) {
  cpp_token head = {0};
  cpp_token* cur;
  if(tok1->kind == TK_EOF)
    return tok2;

  cur = &head;

  for(; tok1->kind != TK_EOF; tok1 = tok1->next)
    cur = cur->next = cpp_token_copy(tok1);

  cur->next = tok2;
  return head.next;
}

void
cpp_token_dump(buffer* out, cpp_token* tok) {
  static const char* const kinds[] = {"IDENT  ", "PUNCT  ", "KEYWORD", "STR    ", "NUM    ", "PP_NUM ", "EOF    "};

  if(tok->file) {
    buffer_puts(out, "file: ");
    buffer_puts(out, tok->file->name);

    if(tok->line_no) {
      buffer_puts(out, ":");
      buffer_putulong(out, tok->line_no);
    }
  }

  if(tok->file) {
    size_t pos = tok->loc - tok->file->contents;

    buffer_puts(out, "  pos: ");
    buffer_putulonglongpad(out, pos, 5);
  }

  buffer_puts(out, "  kind: ");
  buffer_puts(out, kinds[tok->kind]);

  buffer_puts(out, "  at_bol=");
  buffer_putulong(out, tok->at_bol);

  buffer_puts(out, "  str: '");
  buffer_put(out, tok->loc, tok->len);
  buffer_puts(out, "'");

  buffer_putnlflush(out);
}
