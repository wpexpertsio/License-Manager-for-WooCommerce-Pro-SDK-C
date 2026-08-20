#ifndef LMFWC_ERROR_H
#define LMFWC_ERROR_H

#include <cJSON.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lmfwc_error {
  char* message;
  char* api_error_code;
  char* api_error_message;
  int http_status_code;
  cJSON* response_data;
} lmfwc_error;

void lmfwc_error_init(lmfwc_error* err);
void lmfwc_error_clear(lmfwc_error* err);

/** Internal helper used by the SDK to populate errors. */
void lmfwc_error_set(lmfwc_error* err, const char* message, const char* code, const char* api_message,
                     int http_status, cJSON* response_data);

#ifdef __cplusplus
}
#endif

#endif
