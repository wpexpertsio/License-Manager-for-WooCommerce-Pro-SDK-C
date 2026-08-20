#include "lmfwc/http_client.h"
#include "lmfwc/version.h"

#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct lmfwc_http_client {
  char* store_url;
  char* consumer_key;
  char* consumer_secret;
  char* api_namespace;
  long timeout_seconds;
};

typedef struct {
  char* data;
  size_t size;
} write_buffer;

static void curl_global_once(void) {
  static int initialized = 0;
  if (!initialized) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    initialized = 1;
  }
}

static size_t write_callback(char* ptr, size_t size, size_t nmemb, void* userdata) {
  size_t total = size * nmemb;
  write_buffer* buf = (write_buffer*)userdata;
  char* next = (char*)realloc(buf->data, buf->size + total + 1);
  if (!next) {
    return 0;
  }
  buf->data = next;
  memcpy(buf->data + buf->size, ptr, total);
  buf->size += total;
  buf->data[buf->size] = '\0';
  return total;
}

static char* trim_trailing_slash_strdup(const char* url) {
  if (!url) {
    return NULL;
  }
  size_t len = strlen(url);
  while (len > 0 && url[len - 1] == '/') {
    len--;
  }
  char* out = (char*)malloc(len + 1);
  if (!out) {
    return NULL;
  }
  memcpy(out, url, len);
  out[len] = '\0';
  return out;
}

static char* trim_slashes_strdup(const char* s) {
  if (!s) {
    return strdup("");
  }
  size_t start = 0;
  size_t end = strlen(s);
  while (start < end && s[start] == '/') {
    start++;
  }
  while (end > start && s[end - 1] == '/') {
    end--;
  }
  size_t len = end - start;
  char* out = (char*)malloc(len + 1);
  if (!out) {
    return NULL;
  }
  memcpy(out, s + start, len);
  out[len] = '\0';
  return out;
}

static char* url_encode(const char* value) {
  if (!value) {
    return strdup("");
  }
  CURL* curl = curl_easy_init();
  if (!curl) {
    return strdup(value);
  }
  char* encoded = curl_easy_escape(curl, value, (int)strlen(value));
  char* result = encoded ? strdup(encoded) : strdup(value);
  curl_free(encoded);
  curl_easy_cleanup(curl);
  return result;
}

static char* build_query_string(const lmfwc_query_params* params, const char* consumer_key,
                                const char* consumer_secret) {
  size_t cap = 256;
  char* qs = (char*)malloc(cap);
  if (!qs) {
    return NULL;
  }
  qs[0] = '\0';
  size_t len = 0;

  const struct { const char* k; const char* v; } fixed[] = {
      {"consumer_key", consumer_key},
      {"consumer_secret", consumer_secret},
  };

  for (size_t f = 0; f < 2; ++f) {
    char* ek = url_encode(fixed[f].k);
    char* ev = url_encode(fixed[f].v);
    if (!ek || !ev) {
      free(ek);
      free(ev);
      free(qs);
      return NULL;
    }
    size_t need = strlen(ek) + strlen(ev) + (len > 0 ? 2 : 1);
    if (len + need >= cap) {
      cap = (len + need) * 2;
      char* next = (char*)realloc(qs, cap);
      if (!next) {
        free(ek);
        free(ev);
        free(qs);
        return NULL;
      }
      qs = next;
    }
    if (len > 0) {
      strcat(qs, "&");
      len++;
    }
    strcat(qs, ek);
    strcat(qs, "=");
    strcat(qs, ev);
    len = strlen(qs);
    free(ek);
    free(ev);
  }

  if (params && params->items) {
    for (size_t i = 0; i < params->count; ++i) {
      if (!params->items[i].key || !params->items[i].value) {
        continue;
      }
      char* ek = url_encode(params->items[i].key);
      char* ev = url_encode(params->items[i].value);
      if (!ek || !ev) {
        free(ek);
        free(ev);
        continue;
      }
      size_t need = strlen(ek) + strlen(ev) + 2;
      if (len + need >= cap) {
        cap = (len + need) * 2;
        char* next = (char*)realloc(qs, cap);
        if (!next) {
          free(ek);
          free(ev);
          free(qs);
          return NULL;
        }
        qs = next;
      }
      strcat(qs, "&");
      strcat(qs, ek);
      strcat(qs, "=");
      strcat(qs, ev);
      len = strlen(qs);
      free(ek);
      free(ev);
    }
  }

  return qs;
}

lmfwc_http_client* lmfwc_http_client_create(const char* store_url, const char* consumer_key,
                                            const char* consumer_secret, const char* api_namespace,
                                            long timeout_seconds) {
  curl_global_once();
  lmfwc_http_client* http = (lmfwc_http_client*)calloc(1, sizeof(lmfwc_http_client));
  if (!http) {
    return NULL;
  }
  http->store_url = trim_trailing_slash_strdup(store_url);
  http->consumer_key = consumer_key ? strdup(consumer_key) : NULL;
  http->consumer_secret = consumer_secret ? strdup(consumer_secret) : NULL;
  http->api_namespace = trim_slashes_strdup(api_namespace ? api_namespace : LMFWC_DEFAULT_API_NAMESPACE);
  http->timeout_seconds = timeout_seconds > 0 ? timeout_seconds : 30;
  return http;
}

void lmfwc_http_client_destroy(lmfwc_http_client* http) {
  if (!http) {
    return;
  }
  free(http->store_url);
  free(http->consumer_key);
  free(http->consumer_secret);
  free(http->api_namespace);
  free(http);
}

char* lmfwc_http_client_build_url(lmfwc_http_client* http, const char* endpoint,
                                  const lmfwc_query_params* params) {
  if (!http || !endpoint) {
    return NULL;
  }

  const char* ep = endpoint;
  while (*ep == '/') {
    ep++;
  }

  char* qs = build_query_string(params, http->consumer_key, http->consumer_secret);
  if (!qs) {
    return NULL;
  }

  size_t url_len = strlen(http->store_url) + strlen(http->api_namespace) + strlen(ep) + strlen(qs) + 32;
  char* url = (char*)malloc(url_len);
  if (!url) {
    free(qs);
    return NULL;
  }

  snprintf(url, url_len, "%s/wp-json/%s/%s?%s", http->store_url, http->api_namespace, ep, qs);
  free(qs);
  return url;
}

static cJSON* request(lmfwc_http_client* http, const char* method, const char* endpoint,
                      const lmfwc_query_params* params, const cJSON* body, lmfwc_error* err) {
  if (err) {
    lmfwc_error_clear(err);
  }

  char* url = lmfwc_http_client_build_url(http, endpoint, params);
  if (!url) {
    lmfwc_error_set(err, "Failed to build URL.", "internal_error", NULL, 0, NULL);
    return NULL;
  }

  CURL* curl = curl_easy_init();
  if (!curl) {
    free(url);
    lmfwc_error_set(err, "Failed to initialize libcurl.", "curl_error", NULL, 0, NULL);
    return NULL;
  }

  write_buffer buf = {NULL, 0};
  struct curl_slist* headers = NULL;
  char* body_str = NULL;

  headers = curl_slist_append(headers, "Accept: application/json");
  headers = curl_slist_append(headers, "Content-Type: application/json");

  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, http->timeout_seconds);
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  if (body && (strcmp(method, "POST") == 0 || strcmp(method, "PUT") == 0)) {
    if (!cJSON_IsNull(body) && !(cJSON_IsObject(body) && body->child == NULL)) {
      body_str = cJSON_PrintUnformatted(body);
      if (body_str) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body_str);
      }
    }
  }

  CURLcode res = curl_easy_perform(curl);
  if (res != CURLE_OK) {
    char msg[256];
    snprintf(msg, sizeof(msg), "cURL Error: %s", curl_easy_strerror(res));
    lmfwc_error_set(err, msg, "curl_error", NULL, 0, NULL);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    free(url);
    free(body_str);
    free(buf.data);
    return NULL;
  }

  long http_code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

  curl_slist_free_all(headers);
  curl_easy_cleanup(curl);
  free(url);
  free(body_str);

  cJSON* result = lmfwc_response_handle_body(buf.data ? buf.data : "", (int)http_code, err);
  free(buf.data);
  return result;
}

cJSON* lmfwc_http_client_get(lmfwc_http_client* http, const char* endpoint, const lmfwc_query_params* params,
                             lmfwc_error* err) {
  return request(http, "GET", endpoint, params, NULL, err);
}

cJSON* lmfwc_http_client_post(lmfwc_http_client* http, const char* endpoint, const cJSON* body,
                              lmfwc_error* err) {
  return request(http, "POST", endpoint, NULL, body, err);
}

cJSON* lmfwc_http_client_put(lmfwc_http_client* http, const char* endpoint, const cJSON* body,
                             lmfwc_error* err) {
  return request(http, "PUT", endpoint, NULL, body, err);
}

cJSON* lmfwc_http_client_delete(lmfwc_http_client* http, const char* endpoint, lmfwc_error* err) {
  return request(http, "DELETE", endpoint, NULL, NULL, err);
}
