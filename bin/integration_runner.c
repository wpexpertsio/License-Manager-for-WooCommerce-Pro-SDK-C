/**
 * Integration runner for all LMW C SDK endpoints (mirrors lmw-sdk-ruby / lmw-sdk-cpp).
 * Run (either):
 *   copy .env.example .env  (edit .env — gitignored)
 *   build\lmw_integration_runner.exe
 * Or: call run-local-env.bat && build\lmw_integration_runner.exe
 */

#include "lmfwc/lmfwc.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#pragma comment(lib, "ws2_32.lib")
#endif

typedef struct {
  int passed;
  int failed;
  int skipped;
} stats_t;

static void trim_inplace(char* s) {
  if (!s) {
    return;
  }
  char* start = s;
  while (*start && isspace((unsigned char)*start)) {
    start++;
  }
  if (start != s) {
    memmove(s, start, strlen(start) + 1);
  }
  size_t len = strlen(s);
  while (len > 0 && isspace((unsigned char)s[len - 1])) {
    s[--len] = '\0';
  }
}

static void set_env_var(const char* key, const char* value) {
  if (!key || !*key || !value) {
    return;
  }
#ifdef _WIN32
  SetEnvironmentVariableA(key, value);
#else
  setenv(key, value, 1);
#endif
}

/** Load .env from cwd; does not override variables already set (e.g. by run-local-env.bat). */
static void load_dotenv_file(const char* path) {
  FILE* f = fopen(path, "r");
  if (!f) {
    return;
  }

  char line[4096];
  while (fgets(line, sizeof(line), f)) {
    trim_inplace(line);
    if (!line[0] || line[0] == '#') {
      continue;
    }
    char* eq = strchr(line, '=');
    if (!eq) {
      continue;
    }
    *eq = '\0';
    char* key = line;
    char* value = eq + 1;
    trim_inplace(key);
    trim_inplace(value);
    /* Accept Windows CMD "set KEY=value" mistakenly pasted into .env */
    if (_strnicmp(key, "set ", 4) == 0) {
      key += 4;
      trim_inplace(key);
    } else if (strncmp(key, "export ", 7) == 0) {
      key += 7;
      trim_inplace(key);
    }
    if (!key[0]) {
      continue;
    }
    /* Strip optional surrounding quotes */
    size_t vlen = strlen(value);
    if (vlen >= 2 &&
        ((value[0] == '"' && value[vlen - 1] == '"') || (value[0] == '\'' && value[vlen - 1] == '\''))) {
      value[vlen - 1] = '\0';
      value++;
    }
    if (getenv(key) != NULL) {
      continue;
    }
    set_env_var(key, value);
  }
  fclose(f);
}

static const char* env_get(const char* name) {
  const char* v = getenv(name);
  if (!v || !*v) {
    return NULL;
  }
  return v;
}

static int env_truthy(const char* name) {
  const char* v = env_get(name);
  if (!v) {
    return 0;
  }
  return (strcmp(v, "1") == 0 || strcmp(v, "true") == 0 || strcmp(v, "TRUE") == 0 ||
          strcmp(v, "yes") == 0 || strcmp(v, "YES") == 0);
}

static char* hostname_str(void) {
  static char buf[256];
#ifdef _WIN32
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0 && gethostname(buf, sizeof(buf) - 1) == 0) {
    WSACleanup();
    return buf;
  }
#endif
  strncpy(buf, "localhost", sizeof(buf) - 1);
  return buf;
}

static int is_placeholder_key(const char* ck, const char* cs) {
  const char* bad[] = {"ck_your_key", "cs_your_secret", "ck_CHANGE_ME", "cs_CHANGE_ME", NULL};
  for (int i = 0; bad[i]; ++i) {
    if (strcmp(ck, bad[i]) == 0 || strcmp(cs, bad[i]) == 0) {
      return 1;
    }
  }
  return (strstr(ck, "CHANGE_ME") != NULL || strstr(cs, "CHANGE_ME") != NULL);
}

static char* extract_activation_token(cJSON* data) {
  if (!cJSON_IsObject(data)) {
    return NULL;
  }
  const char* keys[] = {"activationData", "activation_data", NULL};
  for (int i = 0; keys[i]; ++i) {
    cJSON* ad = cJSON_GetObjectItemCaseSensitive(data, keys[i]);
    if (cJSON_IsObject(ad)) {
      cJSON* tok = cJSON_GetObjectItemCaseSensitive(ad, "token");
      if (cJSON_IsString(tok) && tok->valuestring && tok->valuestring[0]) {
        return strdup(tok->valuestring);
      }
    }
  }
  cJSON* tok = cJSON_GetObjectItemCaseSensitive(data, "token");
  if (cJSON_IsString(tok) && tok->valuestring && tok->valuestring[0]) {
    return strdup(tok->valuestring);
  }
  return NULL;
}

static void print_error(const lmfwc_error* err) {
  if (err->message) {
    printf("    %s\n", err->message);
  }
  if (err->api_error_code) {
    printf("    ApiErrorCode: %s\n", err->api_error_code);
  }
  if (err->api_error_message) {
    printf("    ApiErrorMessage: %s\n", err->api_error_message);
  }
  if (err->http_status_code > 0) {
    printf("    HttpStatusCode: %d\n", err->http_status_code);
  }
}

static void test_ok(stats_t* s, const char* name, clock_t start) {
  double ms = (double)(clock() - start) * 1000.0 / CLOCKS_PER_SEC;
  printf("OK (%.0f ms)\n", ms);
  s->passed++;
}

static void test_fail(stats_t* s, const char* name, clock_t start, const lmfwc_error* err) {
  double ms = (double)(clock() - start) * 1000.0 / CLOCKS_PER_SEC;
  printf("FAIL (%.0f ms)\n", ms);
  print_error(err);
  s->failed++;
}

static void test_skip(stats_t* s, clock_t start, const char* hint) {
  double ms = (double)(clock() - start) * 1000.0 / CLOCKS_PER_SEC;
  printf("SKIP (%.0f ms) - HTTP 404.\n", ms);
  if (hint) {
    printf("    %s\n", hint);
  }
  s->skipped++;
}

static cJSON* parse_json_env(const char* name) {
  const char* raw = env_get(name);
  if (!raw) {
    return NULL;
  }
  return cJSON_Parse(raw);
}

static const char* json_string_field(cJSON* obj, const char* key) {
  cJSON* item = cJSON_GetObjectItemCaseSensitive(obj, key);
  if (cJSON_IsString(item) && item->valuestring) {
    return item->valuestring;
  }
  return NULL;
}

int main(void) {
  load_dotenv_file(".env");

  const char* store = env_get("LMW_STORE_URL");
  const char* ck = env_get("LMW_CONSUMER_KEY");
  const char* cs = env_get("LMW_CONSUMER_SECRET");

  if (!store || !ck || !cs) {
    fprintf(stderr,
            "Missing LMW_STORE_URL, LMW_CONSUMER_KEY, or LMW_CONSUMER_SECRET.\n"
            "Copy .env.example to .env (format: KEY=value, no 'set' prefix) or run: call run-local-env.bat\n");
    return 2;
  }
  if (is_placeholder_key(ck, cs)) {
    fprintf(stderr, "ERROR: Placeholder REST keys. Edit .env or run-local-env.bat.\n");
    return 2;
  }

  const char* license_key = env_get("LMW_LICENSE_KEY");
  const char* gen_id_str = env_get("LMW_GENERATOR_ID");
  const char* customer_id_str = env_get("LMW_CUSTOMER_ID");
  const char* app_id_str = env_get("LMW_APPLICATION_ID");
  char* runtime_token = NULL;
  const char* env_token = env_get("LMW_ACTIVATION_TOKEN");
  if (env_token) {
    runtime_token = strdup(env_token);
  }
  const char* public_key = env_get("LMW_PUBLIC_KEY");
  const char* public_domain = env_get("LMW_PUBLIC_DOMAIN");
  if (!public_domain) {
    public_domain = hostname_str();
  }
  const int run_mutations = env_truthy("LMW_RUN_MUTATIONS");

  long timeout = 30;
  const char* timeout_str = env_get("LMW_HTTP_TIMEOUT_SECONDS");
  if (timeout_str) {
    timeout = atol(timeout_str);
    if (timeout < 1) {
      timeout = 30;
    }
  }

  stats_t stats = {0, 0, 0};
  lmfwc_error err;
  lmfwc_error_init(&err);

  lmfwc_client* client = lmfwc_client_create(store, ck, cs, timeout);
  if (!client) {
    fprintf(stderr, "Failed to create client.\n");
    return 2;
  }
  lmfwc_public_client* pub = lmfwc_public_client_create(store, timeout);

  printf("Store: %s\n", store);
  printf("Mutations: %s\n", run_mutations ? "true" : "false");
  printf("Http timeout: %ld s\n", timeout);
  printf("--- v2 (WooCommerce query-string auth) ---\n");

  clock_t t;
  cJSON* json;

  printf("[GET v2/licenses] ");
  fflush(stdout);
  t = clock();
  lmfwc_error_clear(&err);
  json = lmfwc_licenses_list(client, NULL, &err);
  if (json) {
    cJSON_Delete(json);
    test_ok(&stats, NULL, t);
  } else {
    test_fail(&stats, NULL, t, &err);
  }

  if (license_key) {
    printf("[GET v2/licenses/{license_key}] ");
    fflush(stdout);
    t = clock();
    lmfwc_error_clear(&err);
    json = lmfwc_licenses_get(client, license_key, &err);
    if (json) {
      cJSON_Delete(json);
      test_ok(&stats, NULL, t);
    } else {
      test_fail(&stats, NULL, t, &err);
    }

    printf("[GET v2/licenses/validate/{license_key}] ");
    fflush(stdout);
    t = clock();
    lmfwc_error_clear(&err);
    json = lmfwc_licenses_validate(client, license_key, &err);
    if (json) {
      cJSON_Delete(json);
      test_ok(&stats, NULL, t);
    } else {
      test_fail(&stats, NULL, t, &err);
    }

    if (run_mutations) {
      printf("[GET v2/licenses/activate/{license_key}] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_licenses_activate(client, license_key, NULL, &err);
      if (json) {
        char* new_tok = extract_activation_token(json);
        if (new_tok) {
          free(runtime_token);
          runtime_token = new_tok;
        }
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }
    }
  } else {
    printf("[skip] license routes need LMW_LICENSE_KEY\n");
  }

  if (run_mutations) {
    cJSON* body = parse_json_env("LMW_POST_LICENSE_JSON");
    if (body) {
      printf("[POST v2/licenses] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_licenses_create(client, body, &err);
      if (json) {
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }
      cJSON_Delete(body);
    } else {
      printf("[skip] POST v2/licenses - set LMW_POST_LICENSE_JSON\n");
    }

    if (license_key) {
      body = parse_json_env("LMW_PUT_LICENSE_JSON");
      if (body) {
        printf("[PUT v2/licenses/{license_key}] ");
        fflush(stdout);
        t = clock();
        lmfwc_error_clear(&err);
        json = lmfwc_licenses_update(client, license_key, body, &err);
        if (json) {
          cJSON_Delete(json);
          test_ok(&stats, NULL, t);
        } else {
          test_fail(&stats, NULL, t, &err);
        }
        cJSON_Delete(body);
      } else {
        printf("[skip] PUT v2/licenses - set LMW_PUT_LICENSE_JSON\n");
      }
    }

    const char* del_key = env_get("LMW_DELETE_LICENSE_KEY");
    if (del_key) {
      printf("[DELETE v2/licenses/{license_key}] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_licenses_delete(client, del_key, &err);
      if (json) {
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }
    } else {
      printf("[skip] DELETE v2/licenses - set LMW_DELETE_LICENSE_KEY\n");
    }
  }

  printf("[GET v2/generators] ");
  fflush(stdout);
  t = clock();
  lmfwc_error_clear(&err);
  json = lmfwc_generators_list(client, &err);
  if (json) {
    cJSON_Delete(json);
    test_ok(&stats, NULL, t);
  } else {
    test_fail(&stats, NULL, t, &err);
  }

  if (gen_id_str) {
    int gen_id = atoi(gen_id_str);
    if (gen_id > 0) {
      printf("[GET v2/generators/{id}] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_generators_get(client, gen_id, &err);
      if (json) {
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }

      if (run_mutations) {
        cJSON* gen_body = cJSON_CreateObject();
        cJSON_AddNumberToObject(gen_body, "amount", 1);
        cJSON_AddBoolToObject(gen_body, "save", 0);
        printf("[POST v2/generators/{id}/generate] ");
        fflush(stdout);
        t = clock();
        lmfwc_error_clear(&err);
        json = lmfwc_generators_generate(client, gen_id, gen_body, &err);
        if (json) {
          cJSON_Delete(json);
          test_ok(&stats, NULL, t);
        } else {
          test_fail(&stats, NULL, t, &err);
        }
        cJSON_Delete(gen_body);

        gen_body = parse_json_env("LMW_POST_GENERATOR_JSON");
        if (gen_body) {
          printf("[POST v2/generators] ");
          fflush(stdout);
          t = clock();
          lmfwc_error_clear(&err);
          json = lmfwc_generators_create(client, gen_body, &err);
          if (json) {
            cJSON_Delete(json);
            test_ok(&stats, NULL, t);
          } else {
            test_fail(&stats, NULL, t, &err);
          }
          cJSON_Delete(gen_body);
        } else {
          printf("[skip] POST v2/generators - set LMW_POST_GENERATOR_JSON\n");
        }

        gen_body = parse_json_env("LMW_PUT_GENERATOR_JSON");
        if (gen_body) {
          printf("[PUT v2/generators/{id}] ");
          fflush(stdout);
          t = clock();
          lmfwc_error_clear(&err);
          json = lmfwc_generators_update(client, gen_id, gen_body, &err);
          if (json) {
            cJSON_Delete(json);
            test_ok(&stats, NULL, t);
          } else {
            test_fail(&stats, NULL, t, &err);
          }
          cJSON_Delete(gen_body);
        } else {
          printf("[skip] PUT v2/generators/{id} - set LMW_PUT_GENERATOR_JSON\n");
        }

        const char* del_gen = env_get("LMW_DELETE_GENERATOR_ID");
        if (del_gen && atoi(del_gen) > 0) {
          printf("[DELETE v2/generators/{id}] ");
          fflush(stdout);
          t = clock();
          lmfwc_error_clear(&err);
          json = lmfwc_generators_delete(client, atoi(del_gen), &err);
          if (json) {
            cJSON_Delete(json);
            test_ok(&stats, NULL, t);
          } else {
            test_fail(&stats, NULL, t, &err);
          }
        } else {
          printf("[skip] DELETE v2/generators/{id} - set LMW_DELETE_GENERATOR_ID\n");
        }
      }
    }
  } else {
    printf("[skip] generator routes need LMW_GENERATOR_ID\n");
  }

  if (customer_id_str && atoi(customer_id_str) > 0) {
    printf("[GET v2/customers/{customer_id}/licenses] ");
    fflush(stdout);
    t = clock();
    lmfwc_error_clear(&err);
    json = lmfwc_customers_get_licenses(client, atoi(customer_id_str), &err);
    if (json) {
      cJSON_Delete(json);
      test_ok(&stats, NULL, t);
    } else {
      test_fail(&stats, NULL, t, &err);
    }
  } else {
    printf("[skip] GET v2/customers/{id}/licenses needs LMW_CUSTOMER_ID\n");
  }

  if (license_key) {
    printf("[GET v2/products/update/{license_key}] ");
    fflush(stdout);
    t = clock();
    lmfwc_error_clear(&err);
    json = lmfwc_products_update(client, license_key, &err);
    if (json) {
      cJSON_Delete(json);
      test_ok(&stats, NULL, t);
    } else if (err.http_status_code == 404) {
      test_skip(&stats, t, "404 = no update package configured.");
    } else {
      test_fail(&stats, NULL, t, &err);
    }

    printf("[GET v2/products/download/latest/{license_key}] ");
    fflush(stdout);
    t = clock();
    char* dl = lmfwc_products_download_url(client, license_key);
    if (dl) {
      free(dl);
      test_ok(&stats, NULL, t);
    } else {
      test_fail(&stats, NULL, t, &err);
    }

    if (run_mutations) {
      cJSON* ping = cJSON_CreateObject();
      cJSON_AddStringToObject(ping, "license_key", license_key);
      cJSON_AddStringToObject(ping, "product_name", "IntegrationRunner");
      cJSON_AddStringToObject(ping, "host", hostname_str());
      printf("[POST v2/products/ping] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_products_ping(client, ping, &err);
      if (json) {
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }
      cJSON_Delete(ping);
    }
  }

  if (app_id_str && atoi(app_id_str) > 0) {
    int app_id = atoi(app_id_str);
    printf("[GET v2/application/{application_id}] ");
    fflush(stdout);
    t = clock();
    lmfwc_error_clear(&err);
    json = lmfwc_applications_get(client, app_id, NULL, &err);
    if (json) {
      cJSON_Delete(json);
      test_ok(&stats, NULL, t);
    } else {
      test_fail(&stats, NULL, t, &err);
    }

    if (runtime_token) {
      printf("[GET v2/application/download/{activation_token}] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      lmfwc_query_param qp = {"activation_token", runtime_token};
      lmfwc_query_params qps = {&qp, 1};
      json = lmfwc_applications_get(client, app_id, &qps, &err);
      if (json) {
        const char* api_url = json_string_field(json, "download_url");
        if (!api_url) {
          api_url = json_string_field(json, "downloadUrl");
        }
        char* sdk_url = lmfwc_applications_download_url(client, app_id, runtime_token);
        if (!api_url || !sdk_url) {
          lmfwc_error_set(&err, "No download_url in application response.", "missing_download_url", NULL, 404,
                          NULL);
          free(sdk_url);
          cJSON_Delete(json);
          test_fail(&stats, NULL, t, &err);
        } else {
          free(sdk_url);
          cJSON_Delete(json);
          test_ok(&stats, NULL, t);
        }
      } else {
        test_fail(&stats, NULL, t, &err);
      }
    } else {
      printf("[skip] application download - need activation token\n");
      stats.skipped++;
    }
  } else {
    printf("[skip] GET v2/application/{id} needs LMW_APPLICATION_ID\n");
  }

  if (run_mutations && license_key) {
    printf("[GET v2/licenses/deactivate/{license_key}] ");
    fflush(stdout);
    t = clock();
    lmfwc_error_clear(&err);
    json = lmfwc_licenses_deactivate(client, license_key, NULL, &err);
    if (json) {
      cJSON_Delete(json);
      test_ok(&stats, NULL, t);
    } else {
      test_fail(&stats, NULL, t, &err);
    }
  }

  printf("--- v1 public (lmfwc/v1/public/*) ---\n");

  if (!license_key) {
    printf("[skip] v1/public/* needs LMW_LICENSE_KEY\n");
  } else if (!public_key) {
    printf("[skip] v1/public/* needs LMW_PUBLIC_KEY\n");
    stats.skipped++;
  } else {
    cJSON* core = cJSON_CreateObject();
    cJSON_AddStringToObject(core, "public_key", public_key);
    cJSON_AddStringToObject(core, "license_key", license_key);
    cJSON_AddStringToObject(core, "domain", public_domain);

    printf("[POST v1/public/validate] ");
    fflush(stdout);
    t = clock();
    lmfwc_error_clear(&err);
    json = lmfwc_public_validate(pub, core, &err);
    if (json) {
      cJSON_Delete(json);
      test_ok(&stats, NULL, t);
    } else {
      test_fail(&stats, NULL, t, &err);
    }

    if (run_mutations) {
      printf("[POST v1/public/activate] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_public_activate(pub, core, &err);
      if (json) {
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }

      printf("[POST v1/public/deactivate] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_public_deactivate(pub, core, &err);
      if (json) {
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }

      if (runtime_token) {
        cJSON* react = cJSON_Duplicate(core, 1);
        cJSON_AddStringToObject(react, "token", runtime_token);
        printf("[POST v1/public/reactivate] ");
        fflush(stdout);
        t = clock();
        lmfwc_error_clear(&err);
        json = lmfwc_public_reactivate(pub, react, &err);
        if (json) {
          cJSON_Delete(json);
          test_ok(&stats, NULL, t);
        } else {
          test_fail(&stats, NULL, t, &err);
        }
        cJSON_Delete(react);
      } else {
        printf("[skip] POST v1/public/reactivate - need token\n");
        stats.skipped++;
      }

      cJSON* inst = cJSON_Duplicate(core, 1);
      cJSON_AddStringToObject(inst, "product_name", "IntegrationRunner");
      printf("[POST v1/public/installed] ");
      fflush(stdout);
      t = clock();
      lmfwc_error_clear(&err);
      json = lmfwc_public_installed(pub, inst, &err);
      if (json) {
        cJSON_Delete(json);
        test_ok(&stats, NULL, t);
      } else {
        test_fail(&stats, NULL, t, &err);
      }
      cJSON_Delete(inst);
    }
    cJSON_Delete(core);
  }

  printf("---\n");
  printf("Passed: %d, Failed: %d, Skipped: %d\n", stats.passed, stats.failed, stats.skipped);

  free(runtime_token);
  lmfwc_error_clear(&err);
  lmfwc_public_client_destroy(pub);
  lmfwc_client_destroy(client);
  return stats.failed > 0 ? 1 : 0;
}
