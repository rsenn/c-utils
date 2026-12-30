#include "../scan.h"
#include "../compiletimeassert.h"

size_t scan_pb_type5_float(const char* in,size_t len,float* f) {
  union {
    float f;
    uint32 u;
  } u;
  size_t n;

  compiletimeassert(sizeof(float)==4);
  n=scan_pb_type5_fixed32(in,len,&u.u);
  if (n) *f=u.f;
  return n;
}
