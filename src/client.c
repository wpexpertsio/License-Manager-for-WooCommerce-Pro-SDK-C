#include "lmfwc/client.h"
#include "lmfwc/encoding.h"
#include "lmfwc/version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* endpoint_with_encoded_key(const char* prefix, const char* license_key) {
  char* enc = lmfwc_encode_path_component(license_key);
  if (!enc) {
    return NULL;
  }
  size_t len = strlen(prefix) + strlen(enc) + 1;
  char* path = (char*)malloc(len);
  if (!path) {
    free(enc);
    return NULL;
  }
  snprintf(path, len, "%s%s", prefix, enc);
  free(enc);
  return path;
}

lmfwc_client* lmfwc_client_create(const char* store_url, const char* consumer_key, const char* consumer_secret,
                                  long timeout_seconds) {
  if (!store_url || !consumer_key || !consumer_secret) {
    return NULL;
  }
  lmfwc_client* client = (lmfwc_client*)calloc(1, sizeof(lmfwc_client));
  if (!client) {
    return NULL;
  }
  client->store_url = strdup(store_url);
  client->http = lmfwc_http_client_create(store_url, consumer_key, consumer_secret, LMFWC_DEFAULT_API_NAMESPACE,
                                          timeout_seconds);
  if (!client->http) {
    free(client->store_url);
    free(client);
    return NULL;
  }
  return client;
}

void lmfwc_client_destroy(lmfwc_client* client) {
  if (!client) {
    return;
  }
  lmfwc_http_client_destroy(client->http);
  free(client->store_url);
  free(client);
}

const char* lmfwc_client_store_url(const lmfwc_client* client) {
  return client ? client->store_url : NULL;
}

cJSON* lmfwc_licenses_list(lmfwc_client* c, const lmfwc_query_params* params, lmfwc_error* err) {
  return lmfwc_http_client_get(c->http, "licenses", params, err);
}

cJSON* lmfwc_licenses_get(lmfwc_client* c, const char* license_key, lmfwc_error* err) {
  char* path = endpoint_with_encoded_key("licenses/", license_key);
  if (!path) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }
  cJSON* result = lmfwc_http_client_get(c->http, path, NULL, err);
  free(path);
  return result;
}

cJSON* lmfwc_licenses_create(lmfwc_client* c, const cJSON* data, lmfwc_error* err) {
  return lmfwc_http_client_post(c->http, "licenses", data, err);
}

cJSON* lmfwc_licenses_update(lmfwc_client* c, const char* license_key, const cJSON* data, lmfwc_error* err) {
  char* path = endpoint_with_encoded_key("licenses/", license_key);
  if (!path) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }
  cJSON* result = lmfwc_http_client_put(c->http, path, data, err);
  free(path);
  return result;
}

cJSON* lmfwc_licenses_delete(lmfwc_client* c, const char* license_key, lmfwc_error* err) {
  char* path = endpoint_with_encoded_key("licenses/", license_key);
  if (!path) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }
  cJSON* result = lmfwc_http_client_delete(c->http, path, err);
  free(path);
  return result;
}

cJSON* lmfwc_licenses_activate(lmfwc_client* c, const char* license_key, const lmfwc_query_params* params,
                               lmfwc_error* err) {
  char* path = endpoint_with_encoded_key("licenses/activate/", license_key);
  if (!path) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }
  cJSON* result = lmfwc_http_client_get(c->http, path, params, err);
  free(path);
  return result;
}

cJSON* lmfwc_licenses_deactivate(lmfwc_client* c, const char* license_key, const lmfwc_query_params* params,
                                 lmfwc_error* err) {
  char* path = endpoint_with_encoded_key("licenses/deactivate/", license_key);
  if (!path) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }
  cJSON* result = lmfwc_http_client_get(c->http, path, params, err);
  free(path);
  return result;
}

cJSON* lmfwc_licenses_reactivate(lmfwc_client* c, const char* license_key, const lmfwc_query_params* params,
                                 lmfwc_error* err) {
  return lmfwc_licenses_activate(c, license_key, params, err);
}

cJSON* lmfwc_licenses_validate(lmfwc_client* c, const char* license_key, lmfwc_error* err) {
  char* path = endpoint_with_encoded_key("licenses/validate/", license_key);
  if (!path) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }
  cJSON* result = lmfwc_http_client_get(c->http, path, NULL, err);
  free(path);
  return result;
}

cJSON* lmfwc_generators_list(lmfwc_client* c, lmfwc_error* err) {
  return lmfwc_http_client_get(c->http, "generators", NULL, err);
}

cJSON* lmfwc_generators_get(lmfwc_client* c, int generator_id, lmfwc_error* err) {
  char path[64];
  snprintf(path, sizeof(path), "generators/%d", generator_id);
  return lmfwc_http_client_get(c->http, path, NULL, err);
}

cJSON* lmfwc_generators_create(lmfwc_client* c, const cJSON* data, lmfwc_error* err) {
  return lmfwc_http_client_post(c->http, "generators", data, err);
}

cJSON* lmfwc_generators_update(lmfwc_client* c, int generator_id, const cJSON* data, lmfwc_error* err) {
  char path[64];
  snprintf(path, sizeof(path), "generators/%d", generator_id);
  return lmfwc_http_client_put(c->http, path, data, err);
}

cJSON* lmfwc_generators_delete(lmfwc_client* c, int generator_id, lmfwc_error* err) {
  char path[64];
  snprintf(path, sizeof(path), "generators/%d", generator_id);
  return lmfwc_http_client_delete(c->http, path, err);
}

cJSON* lmfwc_generators_generate(lmfwc_client* c, int generator_id, const cJSON* data, lmfwc_error* err) {
  char path[80];
  snprintf(path, sizeof(path), "generators/%d/generate", generator_id);
  return lmfwc_http_client_post(c->http, path, data, err);
}

cJSON* lmfwc_products_ping(lmfwc_client* c, const cJSON* data, lmfwc_error* err) {
  return lmfwc_http_client_post(c->http, "products/ping", data, err);
}

cJSON* lmfwc_products_update(lmfwc_client* c, const char* license_key, lmfwc_error* err) {
  char* path = endpoint_with_encoded_key("products/update/", license_key);
  if (!path) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }
  cJSON* result = lmfwc_http_client_get(c->http, path, NULL, err);
  free(path);
  return result;
}

char* lmfwc_products_download_url(lmfwc_client* c, const char* license_key) {
  char* path = endpoint_with_encoded_key("products/download/latest/", license_key);
  if (!path) {
    return NULL;
  }
  char* url = lmfwc_http_client_build_url(c->http, path, NULL);
  free(path);
  return url;
}

cJSON* lmfwc_customers_get_licenses(lmfwc_client* c, int customer_id, lmfwc_error* err) {
  char path[80];
  snprintf(path, sizeof(path), "customers/%d/licenses", customer_id);
  return lmfwc_http_client_get(c->http, path, NULL, err);
}

cJSON* lmfwc_applications_get(lmfwc_client* c, int application_id, const lmfwc_query_params* params,
                              lmfwc_error* err) {
  char path[64];
  snprintf(path, sizeof(path), "application/%d", application_id);
  return lmfwc_http_client_get(c->http, path, params, err);
}

char* lmfwc_applications_download_url(lmfwc_client* c, int application_id, const char* access_token) {
  (void)application_id;
  char* enc = lmfwc_encode_path_component(access_token);
  if (!enc) {
    return NULL;
  }
  size_t len = strlen("application/download/") + strlen(enc) + 1;
  char* path = (char*)malloc(len);
  if (!path) {
    free(enc);
    return NULL;
  }
  snprintf(path, len, "application/download/%s", enc);
  free(enc);
  char* url = lmfwc_http_client_build_url(c->http, path, NULL);
  free(path);
  return url;
}
