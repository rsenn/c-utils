#include "../http.h"

const char*
http_method(http_req_t type) {
  switch(type) {
    case HTTP_POST: return "POST";
    case HTTP_PUT: return "PUT";
    case HTTP_DELETE: return "DELETE";
    case HTTP_PATCH: return "PATCH";
    case HTTP_HEAD: return "HEAD";
    default: return "GET";
  }
}
