#include "../tls_internal.h"

#ifdef HAVE_OPENSSL
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

/* Sets the host that the client on fd expects: the certificate has to be for
 * this name or address. A name is also announced in the handshake (SNI).
 * Returns 1 on success, 0 if there is no TLS instance or it was refused. */
int
tls_servername(fd_type fd, const char* name) {
  tls_instance_t* i = iarray_get(&tls_list, fd);

  if(i == NULL || i->ssl == NULL || name == NULL)
    return 0;

  if(X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(i->ssl), name) == 1)
    return 1;

  return SSL_set1_host(i->ssl, name) == 1 && SSL_set_tlsext_host_name(i->ssl, name) == 1;
}
#endif
