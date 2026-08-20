#ifndef LMFWC_HTTP_CLIENT_H
#define LMFWC_HTTP_CLIENT_H

#include "lmfwc/error.h"
#include "lmfwc/query_params.h"

#include <cJSON.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lmfwc_http_client lmfwc_http_client;

lmfwc_http_client* lmfwc_http_client_create(const char* store_url, const char* consumer_key,
                                            const char* consumer_secret, const char* api_namespace,
                                            long timeout_seconds);
void lmfwc_http_client_destroy(lmfwc_http_client* http);

/** Caller frees returned string with free(). */
char* lmfwc_http_client_build_url(lmfwc_http_client* http, const char* endpoint,
                                  const lmfwc_query_params* params);

cJSON* lmfwc_http_client_get(lmfwc_http_client* http, const char* endpoint, const lmfwc_query_params* params,
                             lmfwc_error* err);
cJSON* lmfwc_http_client_post(lmfwc_http_client* http, const char* endpoint, const cJSON* body,
                              lmfwc_error* err);
cJSON* lmfwc_http_client_put(lmfwc_http_client* http, const char* endpoint, const cJSON* body,
                             lmfwc_error* err);
cJSON* lmfwc_http_client_delete(lmfwc_http_client* http, const char* endpoint, lmfwc_error* err);

cJSON* lmfwc_response_handle_body(const char* response_body, int http_code, lmfwc_error* err);

#ifdef __cplusplus
}
#endif

#endif
