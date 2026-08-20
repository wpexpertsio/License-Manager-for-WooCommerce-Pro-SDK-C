#ifndef LMFWC_ENCODING_H
#define LMFWC_ENCODING_H

#ifdef __cplusplus
extern "C" {
#endif

/** Percent-encode for URL path segments (PHP rawurlencode). Caller frees with free(). */
char* lmfwc_encode_path_component(const char* value);

#ifdef __cplusplus
}
#endif

#endif
