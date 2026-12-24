#include "../tls_internal.h"

#ifdef HAVE_OPENSSL
#include <openssl/ssl.h>

/* trusts the certificates in the PEM file ca_file, in addition to the system
 * store. with NULL the clients stop checking the server, for tests and for
 * hosts with a certificate nobody signed. returns 1 on success */
int
tls_trust(const char* ca_file) {
  if(!tls_initialized)
    tls_init(0, 0);

  if(!ca_file) {
    SSL_CTX_set_verify(tls_client_ctx, SSL_VERIFY_NONE, 0);
    return 1;
  }

  SSL_CTX_set_verify(tls_client_ctx, SSL_VERIFY_PEER, tls_verify);
  return SSL_CTX_load_verify_locations(tls_client_ctx, ca_file, 0) == 1;
}
#endif
