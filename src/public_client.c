#include "lmfwc/public_client.h"
#include "lmfwc/http_client.h"

#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char* data;
  size_t size;
} write_buffer;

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

static char* build_public_url(const char* store_url, const char* path) {
  const char* p = path;
  while (*p == '/') {
    p++;
  }
  size_t len = strlen(store_url) + strlen(p) + 32;
  char* url = (char*)malloc(len);
  if (!url) {
    return NULL;
  }
  snprintf(url, len, "%s/wp-json/lmfwc/v1/%s", store_url, p);
  return url;
}

static cJSON* public_post(lmfwc_public_client* client, const char* path, const cJSON* body, lmfwc_error* err) {
  if (err) {
    lmfwc_error_clear(err);
  }

  char* url = build_public_url(client->store_url, path);
  if (!url) {
    lmfwc_error_set(err, "Out of memory.", "internal_error", NULL, 0, NULL);
    return NULL;
  }

  char* payload = body ? cJSON_PrintUnformatted(body) : strdup("{}");
  CURL* curl = curl_easy_init();
  if (!curl) {
    free(url);
    free(payload);
    lmfwc_error_set(err, "Failed to initialize libcurl.", "curl_error", NULL, 0, NULL);
    return NULL;
  }

  write_buffer buf = {NULL, 0};
  struct curl_slist* headers = NULL;
  headers = curl_slist_append(headers, "Accept: application/json");
  headers = curl_slist_append(headers, "Content-Type: application/json");

  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_POST, 1L);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, client->timeout_seconds);
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  CURLcode res = curl_easy_perform(curl);
  if (res != CURLE_OK) {
    char msg[256];
    snprintf(msg, sizeof(msg), "cURL Error: %s", curl_easy_strerror(res));
    lmfwc_error_set(err, msg, "curl_error", NULL, 0, NULL);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    free(url);
    free(payload);
    free(buf.data);
    return NULL;
  }

  long http_code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

  curl_slist_free_all(headers);
  curl_easy_cleanup(curl);
  free(url);
  free(payload);

  cJSON* result = lmfwc_response_handle_body(buf.data ? buf.data : "", (int)http_code, err);
  free(buf.data);
  return result;
}

lmfwc_public_client* lmfwc_public_client_create(const char* store_url, long timeout_seconds) {
  lmfwc_public_client* client = (lmfwc_public_client*)calloc(1, sizeof(lmfwc_public_client));
  if (!client) {
    return NULL;
  }
  client->store_url = trim_trailing_slash_strdup(store_url);
  client->timeout_seconds = timeout_seconds > 0 ? timeout_seconds : 30;
  return client;
}

void lmfwc_public_client_destroy(lmfwc_public_client* client) {
  if (!client) {
    return;
  }
  free(client->store_url);
  free(client);
}

cJSON* lmfwc_public_activate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err) {
  return public_post(c, "public/activate", body, err);
}

cJSON* lmfwc_public_reactivate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err) {
  return public_post(c, "public/reactivate", body, err);
}

cJSON* lmfwc_public_deactivate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err) {
  return public_post(c, "public/deactivate", body, err);
}

cJSON* lmfwc_public_validate(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err) {
  return public_post(c, "public/validate", body, err);
}

cJSON* lmfwc_public_installed(lmfwc_public_client* c, const cJSON* body, lmfwc_error* err) {
  return public_post(c, "public/installed", body, err);
}
