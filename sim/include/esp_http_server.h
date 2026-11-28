#pragma once
#include <sys/types.h>
#include <cstddef>
#include <cstdint>
#include "esp_err.h"
typedef void* httpd_handle_t;
typedef enum { HTTP_DELETE = 0, HTTP_GET = 1, HTTP_HEAD = 2, HTTP_POST = 3, HTTP_PUT = 4 } httpd_method_t;
typedef struct httpd_req { size_t content_len; void* user_ctx; void* aux; } httpd_req_t;
typedef struct { const char* uri; httpd_method_t method; esp_err_t (*handler)(httpd_req_t*); void* user_ctx; } httpd_uri_t;
typedef struct { size_t stack_size; int core_id; uint16_t server_port; uint16_t max_uri_handlers; bool lru_purge_enable; } httpd_config_t;
#define HTTPD_DEFAULT_CONFIG() { .stack_size = 4096, .core_id = 0x7fffffff, .server_port = 80, .max_uri_handlers = 8, .lru_purge_enable = false }
#define HTTPD_SOCK_ERR_TIMEOUT -3
typedef enum { HTTPD_400_BAD_REQUEST, HTTPD_404_NOT_FOUND, HTTPD_500_INTERNAL_SERVER_ERROR } httpd_err_code_t;
esp_err_t httpd_start(httpd_handle_t*, const httpd_config_t*);
esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t*);
int httpd_req_recv(httpd_req_t*, char*, size_t);
esp_err_t httpd_resp_set_status(httpd_req_t*, const char*);
esp_err_t httpd_resp_set_type(httpd_req_t*, const char*);
esp_err_t httpd_resp_set_hdr(httpd_req_t*, const char*, const char*);
esp_err_t httpd_resp_sendstr(httpd_req_t*, const char*);
esp_err_t httpd_resp_send(httpd_req_t*, const char*, ssize_t);
size_t httpd_req_get_url_query_len(httpd_req_t*);
esp_err_t httpd_req_get_url_query_str(httpd_req_t*, char*, size_t);
esp_err_t httpd_query_key_value(const char*, const char*, char*, size_t);
esp_err_t httpd_resp_send_err(httpd_req_t*, httpd_err_code_t, const char*);
