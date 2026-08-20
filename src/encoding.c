#include "lmfwc/encoding.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char* lmfwc_encode_path_component(const char* value) {
  if (!value) {
    return NULL;
  }

  size_t len = strlen(value);
  char* out = (char*)malloc(len * 3 + 1);
  if (!out) {
    return NULL;
  }

  char* p = out;
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = (unsigned char)value[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      *p++ = (char)c;
    } else {
      sprintf(p, "%%%02X", c);
      p += 3;
    }
  }
  *p = '\0';
  return out;
}
