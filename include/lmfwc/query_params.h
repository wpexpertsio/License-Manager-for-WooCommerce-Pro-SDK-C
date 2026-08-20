#ifndef LMFWC_QUERY_PARAMS_H
#define LMFWC_QUERY_PARAMS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lmfwc_query_param {
  const char* key;
  const char* value;
} lmfwc_query_param;

typedef struct lmfwc_query_params {
  const lmfwc_query_param* items;
  size_t count;
} lmfwc_query_params;

#ifdef __cplusplus
}
#endif

#endif
