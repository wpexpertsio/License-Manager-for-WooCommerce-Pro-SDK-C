#ifndef LMFWC_CLIENT_H
#define LMFWC_CLIENT_H

#include "lmfwc/error.h"
#include "lmfwc/http_client.h"
#include "lmfwc/query_params.h"

#include <cJSON.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lmfwc_client {
  char* store_url;
  lmfwc_http_client* http;
} lmfwc_client;

lmfwc_client* lmfwc_client_create(const char* store_url, const char* consumer_key, const char* consumer_secret,
                                  long timeout_seconds);
void lmfwc_client_destroy(lmfwc_client* client);
const char* lmfwc_client_store_url(const lmfwc_client* client);

/* --- Licenses --- */
cJSON* lmfwc_licenses_list(lmfwc_client* c, const lmfwc_query_params* params, lmfwc_error* err);
cJSON* lmfwc_licenses_get(lmfwc_client* c, const char* license_key, lmfwc_error* err);
cJSON* lmfwc_licenses_create(lmfwc_client* c, const cJSON* data, lmfwc_error* err);
cJSON* lmfwc_licenses_update(lmfwc_client* c, const char* license_key, const cJSON* data, lmfwc_error* err);
cJSON* lmfwc_licenses_delete(lmfwc_client* c, const char* license_key, lmfwc_error* err);
cJSON* lmfwc_licenses_activate(lmfwc_client* c, const char* license_key, const lmfwc_query_params* params,
                               lmfwc_error* err);
cJSON* lmfwc_licenses_deactivate(lmfwc_client* c, const char* license_key, const lmfwc_query_params* params,
                                 lmfwc_error* err);
cJSON* lmfwc_licenses_reactivate(lmfwc_client* c, const char* license_key, const lmfwc_query_params* params,
                                 lmfwc_error* err);
cJSON* lmfwc_licenses_validate(lmfwc_client* c, const char* license_key, lmfwc_error* err);

/* --- Generators --- */
cJSON* lmfwc_generators_list(lmfwc_client* c, lmfwc_error* err);
cJSON* lmfwc_generators_get(lmfwc_client* c, int generator_id, lmfwc_error* err);
cJSON* lmfwc_generators_create(lmfwc_client* c, const cJSON* data, lmfwc_error* err);
cJSON* lmfwc_generators_update(lmfwc_client* c, int generator_id, const cJSON* data, lmfwc_error* err);
cJSON* lmfwc_generators_delete(lmfwc_client* c, int generator_id, lmfwc_error* err);
cJSON* lmfwc_generators_generate(lmfwc_client* c, int generator_id, const cJSON* data, lmfwc_error* err);

/* --- Products --- */
cJSON* lmfwc_products_ping(lmfwc_client* c, const cJSON* data, lmfwc_error* err);
cJSON* lmfwc_products_update(lmfwc_client* c, const char* license_key, lmfwc_error* err);
/** Caller frees with free(). */
char* lmfwc_products_download_url(lmfwc_client* c, const char* license_key);

/* --- Customers --- */
cJSON* lmfwc_customers_get_licenses(lmfwc_client* c, int customer_id, lmfwc_error* err);

/* --- Applications --- */
cJSON* lmfwc_applications_get(lmfwc_client* c, int application_id, const lmfwc_query_params* params,
                              lmfwc_error* err);
/** Caller frees with free(). application_id kept for API parity. */
char* lmfwc_applications_download_url(lmfwc_client* c, int application_id, const char* access_token);

#ifdef __cplusplus
}
#endif

#endif
