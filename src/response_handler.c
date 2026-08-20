#include "lmfwc/error.h"

#include <cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* json_get_string_dup(cJSON* obj, const char* key) {
  cJSON* item = cJSON_GetObjectItemCaseSensitive(obj, key);
  if (!item) {
    return NULL;
  }
  if (cJSON_IsString(item) && item->valuestring) {
    return strdup(item->valuestring);
  }
  if (cJSON_IsNumber(item)) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", item->valueint);
    return strdup(buf);
  }
  return NULL;
}

static cJSON* handle_decoded(cJSON* decoded, int http_code, lmfwc_error* err) {
  if (http_code < 200 || http_code >= 300) {
    char* code = json_get_string_dup(decoded, "code");
    char* message = json_get_string_dup(decoded, "message");
    char msg_buf[128];
    snprintf(msg_buf, sizeof(msg_buf), "API request failed with HTTP %d.", http_code);
    lmfwc_error_set(err, msg_buf, code ? code : "http_error", message ? message : "Unknown HTTP error.",
                    http_code, cJSON_Duplicate(decoded, 1));
    free(code);
    free(message);
    return NULL;
  }

  cJSON* success = cJSON_GetObjectItemCaseSensitive(decoded, "success");
  if (cJSON_IsBool(success) && cJSON_IsFalse(success)) {
    const char* inner_code = "api_error";
    const char* inner_message = "Unknown API error.";
    char* ic = NULL;
    char* im = NULL;
    cJSON* data = cJSON_GetObjectItemCaseSensitive(decoded, "data");
    if (cJSON_IsObject(data)) {
      ic = json_get_string_dup(data, "code");
      im = json_get_string_dup(data, "message");
    }
    lmfwc_error_set(err, "API returned success=false.", ic ? ic : inner_code, im ? im : inner_message, http_code,
                    cJSON_Duplicate(decoded, 1));
    free(ic);
    free(im);
    return NULL;
  }

  cJSON* data = cJSON_GetObjectItemCaseSensitive(decoded, "data");
  if (data) {
    return cJSON_Duplicate(data, 1);
  }
  return cJSON_Duplicate(decoded, 1);
}

cJSON* lmfwc_response_handle_body(const char* response_body, int http_code, lmfwc_error* err) {
  const char* body = response_body;
  char empty[] = "{}";
  if (!body || body[0] == '\0' || strspn(body, " \t\r\n") == strlen(body)) {
    body = empty;
  }

  cJSON* decoded = cJSON_Parse(body);
  if (!decoded) {
    char preview[128];
    size_t blen = strlen(body);
    if (blen > 100) {
      blen = 100;
    }
    memcpy(preview, body, blen);
    preview[blen] = '\0';
    char msg[256];
    snprintf(msg, sizeof(msg), "Invalid response from API (Status %d). Expected JSON, received: %s", http_code,
             preview);
    lmfwc_error_set(err, msg, "invalid_json", NULL, http_code, NULL);
    return NULL;
  }

  cJSON* result = handle_decoded(decoded, http_code, err);
  cJSON_Delete(decoded);
  return result;
}
