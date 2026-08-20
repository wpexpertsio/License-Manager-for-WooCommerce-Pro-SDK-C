#ifndef LMFWC_PUBLIC_CLIENT_H
#define LMFWC_PUBLIC_CLIENT_H

#include "lmfwc/error.h"

#include <cJSON.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lmfwc_public_client {
  char* store_url;
  long timeout_seconds;
} lmfwc_public_client;

lmfwc_public_client* lmfwc_public_client_create(const char* store_url, long timeout_seconds);
void lmfwc_public_client_destroy(lmfwc_public_client* client);

cJSON* lmfwc_public_activate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err);
cJSON* lmfwc_public_reactivate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err);
cJSON* lmfwc_public_deactivate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err);
cJSON* lmfwc_public_validate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err);
cJSON* lmfwc_public_installed(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err);

#ifdef __cplusplus
}
#endif

#endif
