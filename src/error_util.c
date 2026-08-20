#include "lmfwc/error.h"

#include <stdlib.h>
#include <string.h>
#include <string.h>

static void free_str(char** s) {
  if (s && *s) {
    free(*s);
    *s = NULL;
  }
}

void lmfwc_error_init(lmfwc_error* err) {
  if (!err) {
    return;
  }
  err->message = NULL;
  err->api_error_code = NULL;
  err->api_error_message = NULL;
  err->http_status_code = 0;
  err->response_data = NULL;
}

void lmfwc_error_clear(lmfwc_error* err) {
  if (!err) {
    return;
  }
  free_str(&err->message);
  free_str(&err->api_error_code);
  free_str(&err->api_error_message);
  if (err->response_data) {
    cJSON_Delete(err->response_data);
    err->response_data = NULL;
  }
  err->http_status_code = 0;
}

void lmfwc_error_set(lmfwc_error* err, const char* message, const char* code, const char* api_message,
                     int http_status, cJSON* response_data) {
  if (!err) {
    if (response_data) {
      cJSON_Delete(response_data);
    }
    return;
  }
  lmfwc_error_clear(err);
  if (message) {
    err->message = strdup(message);
  }
  if (code) {
    err->api_error_code = strdup(code);
  }
  if (api_message) {
    err->api_error_message = strdup(api_message);
  }
  err->http_status_code = http_status;
  err->response_data = response_data;
}
