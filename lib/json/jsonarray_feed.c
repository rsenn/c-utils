#include "../json.h"
#include "../byte.h"

/* parses the collected element, returns 1 if it gave a value */
static int
jsonarray_element(jsonarray* ja, ndjson_callback* cb, void* user) {
  size_t n = ja->element.len;
  jsonval* doc;

  if(n == 0)
    return 0;

  ja->element.len = 0;

  if(!(doc = json_parse_text(ja->element.s, n))) {
    ja->errors++;
    return 0;
  }

  ja->elements++;

  if(cb)
    cb(doc, user);

  json_free(doc);
  return 1;
}

/* Parses n bytes of a text which is one JSON array, fed in any pieces, calls cb
 * with every element as soon as it is complete (the value is released when the
 * callback returns) and returns how many that were */
size_t
jsonarray_feed(jsonarray* ja, const char* x, size_t n, ndjson_callback* cb, void* user) {
  size_t values = 0, i;

  for(i = 0; i < n && !ja->done; i++) {
    char c = x[i];

    if(ja->in_string) {
      stralloc_catc(&ja->element, c);

      if(ja->escape)
        ja->escape = 0;
      else if(c == '\\')
        ja->escape = 1;
      else if(c == '"')
        ja->in_string = 0;

      continue;
    }

    /* before the array and between the tokens */
    if(c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      /* kept inside an element, "1 2" must not become 12 */
      if(ja->element.len)
        stralloc_catc(&ja->element, ' ');

      continue;
    }

    if(!ja->started) {
      if(c == '[') {
        ja->started = 1;
      } else {
        ja->errors++;
        ja->done = 1;
      }

      continue;
    }

    if(ja->depth == 0 && (c == ',' || c == ']')) {
      while(ja->element.len && ja->element.s[ja->element.len - 1] == ' ')
        ja->element.len--;

      values += jsonarray_element(ja, cb, user);
      ja->done = c == ']';
      continue;
    }

    stralloc_catc(&ja->element, c);

    if(c == '"') {
      ja->in_string = 1;
    } else if(c == '{' || c == '[') {
      ja->depth++;
    } else if((c == '}' || c == ']') && ja->depth) {
      /* an object or array needs no ',' behind it to be complete */
      if(--ja->depth == 0)
        values += jsonarray_element(ja, cb, user);
    }
  }

  return values;
}
