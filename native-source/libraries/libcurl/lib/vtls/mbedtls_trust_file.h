/* Bounded CA bundle loading for targets without MBEDTLS_FS_IO. */
#ifndef CURL_MBEDTLS_TRUST_FILE_H
#define CURL_MBEDTLS_TRUST_FILE_H
#include <stdio.h>
#include <stdlib.h>
#include <mbedtls/x509_crt.h>
static int Curl_mbedtls_load_trust_file(mbedtls_x509_crt *chain,
                                      const char *path, size_t *loaded)
{
  FILE *file;
  long length;
  unsigned char *pem;
  size_t count = 0;
  int ret;
  mbedtls_x509_crt *crt;
  if(loaded) *loaded = 0;
  if(!path || !*path) return MBEDTLS_ERR_X509_FILE_IO_ERROR;
  file = fopen(path, "rb");
  if(!file) return MBEDTLS_ERR_X509_FILE_IO_ERROR;
  if(fseek(file, 0, SEEK_END) || (length = ftell(file)) <= 0 ||
     length > 1048576 || fseek(file, 0, SEEK_SET)) {
    fclose(file);
    return MBEDTLS_ERR_X509_FILE_IO_ERROR;
  }
  pem = (unsigned char *)calloc((size_t)length + 1, 1);
  if(!pem) { fclose(file); return MBEDTLS_ERR_X509_ALLOC_FAILED; }
  if(fread(pem, 1, (size_t)length, file) != (size_t)length) {
    free(pem); fclose(file); return MBEDTLS_ERR_X509_FILE_IO_ERROR;
  }
  fclose(file);
  ret = mbedtls_x509_crt_parse(chain, pem, (size_t)length + 1);
  free(pem);
  if(ret < 0) return ret;
  for(crt = chain; crt; crt = crt->next) if(crt->raw.p) ++count;
  if(!count) return MBEDTLS_ERR_X509_INVALID_FORMAT;
  if(loaded) *loaded = count;
  return 0;
}
#endif
