#include "../json_internal.h"

jsonval
json_property_get(jsonval obj, jsonval name) {
  jsonval ret = json_undefined();

  if(obj.type == JSON_ARRAY || obj.type == JSON_STRING)
    if(str_equal(json_string_cstr(&name), "length"))
      return json_int(json_length(obj));

  if(obj.type == JSON_OBJECT) {
    stralloc key;
    jsonval* found;

    stralloc_init(&key);
    json_tostring(name, &key);
    stralloc_nul(&key);
    found = MAP_GET(obj.dictv, key.s, key.len);

    if(found)
      ret = *found;

    stralloc_free(&key);
  } else if(obj.type == JSON_ARRAY) {
    int64 i = json_toint(name);
    return json_property_get_int(obj, i);
  }

  return ret;
}
