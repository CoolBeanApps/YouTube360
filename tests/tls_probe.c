/* Uses the actual Xbox TLS configuration and the production CA loader. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netdb.h>
#include <mbedtls/ssl.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/platform_util.h>
#include "mbedtls_trust_file.h"
int mbedtls_hardware_poll(void *p,unsigned char *out,size_t n,size_t *olen){
 size_t done=0;(void)p;*olen=0;
 while(done<n){ssize_t count=getrandom(out+done,n-done,0);if(count<0&&errno==EINTR)continue;if(count<=0)return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;done+=(size_t)count;}
 *olen=done;return 0;
}
struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *t,struct tm *out){return gmtime_r(t,out);}
static int send_data(void *p,const unsigned char *b,size_t n){int v=(int)send(*(int*)p,b,n,0);return v<0?MBEDTLS_ERR_SSL_INTERNAL_ERROR:v;}
static int recv_data(void *p,unsigned char *b,size_t n){int v=(int)recv(*(int*)p,b,n,0);return v<0?MBEDTLS_ERR_SSL_INTERNAL_ERROR:v;}
int main(int argc,char **argv){
 mbedtls_ssl_context ssl;mbedtls_ssl_config config;mbedtls_x509_crt ca;mbedtls_entropy_context entropy;mbedtls_ctr_drbg_context rng;
 struct addrinfo hints,*addr=0;struct timeval timeout={8,0};int fd=-1,ret=0;size_t loaded=0;char error[200];
 if(argc!=5)return 2;
 mbedtls_ssl_init(&ssl);mbedtls_ssl_config_init(&config);mbedtls_x509_crt_init(&ca);mbedtls_entropy_init(&entropy);mbedtls_ctr_drbg_init(&rng);
 if(strcmp(argv[3],"EMPTY")){ret=Curl_mbedtls_load_trust_file(&ca,argv[3],&loaded);if(ret)goto done;}
 printf("Trust anchors loaded: %lu\n",(unsigned long)loaded);
 if(!strcmp(argv[1],"PARSE"))goto done;
 ret=mbedtls_ctr_drbg_seed(&rng,mbedtls_entropy_func,&entropy,0,0);if(ret)goto done;
 ret=mbedtls_ssl_config_defaults(&config,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT);if(ret)goto done;
 mbedtls_ssl_conf_min_version(&config,MBEDTLS_SSL_MAJOR_VERSION_3,MBEDTLS_SSL_MINOR_VERSION_3);
 mbedtls_ssl_conf_authmode(&config,MBEDTLS_SSL_VERIFY_REQUIRED);mbedtls_ssl_conf_ca_chain(&config,&ca,0);mbedtls_ssl_conf_rng(&config,mbedtls_ctr_drbg_random,&rng);
 ret=mbedtls_ssl_setup(&ssl,&config);if(ret)goto done;
 ret=mbedtls_ssl_set_hostname(&ssl,argv[4]);if(ret)goto done;
 memset(&hints,0,sizeof(hints));hints.ai_socktype=SOCK_STREAM;
 if(getaddrinfo(argv[1],argv[2],&hints,&addr)){ret=-1;goto done;}
 fd=socket(addr->ai_family,addr->ai_socktype,addr->ai_protocol);if(fd<0){ret=-2;goto done;}
 setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
 if(connect(fd,addr->ai_addr,addr->ai_addrlen)){ret=-3;goto done;}
 mbedtls_ssl_set_bio(&ssl,&fd,send_data,recv_data,0);
 ret=mbedtls_ssl_handshake(&ssl);
 if(!ret)printf("TLS handshake verified: %s %s\n",mbedtls_ssl_get_version(&ssl),mbedtls_ssl_get_ciphersuite(&ssl));
done:
 if(ret){mbedtls_strerror(ret,error,sizeof(error));printf("TLS failure: -0x%04x %s; verify flags=%lu\n",-ret,error,(unsigned long)mbedtls_ssl_get_verify_result(&ssl));}
 if(fd>=0)close(fd);if(addr)freeaddrinfo(addr);
 mbedtls_ssl_free(&ssl);mbedtls_ssl_config_free(&config);mbedtls_x509_crt_free(&ca);mbedtls_ctr_drbg_free(&rng);mbedtls_entropy_free(&entropy);
 return ret?1:0;
}
