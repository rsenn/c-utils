#include "../http.h"

int
http_post(http* h, const char* location) {
  return http_open(h, HTTP_POST, location);
}
