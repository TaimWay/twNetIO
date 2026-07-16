/* SPDX-License-Identifier: AGPL-3.0 */

/** @file internal.h
 *  @brief Internal types and helpers --- not part of the public API.
 */

#pragma once

#include "netio.h"
#include <curl/curl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Platform abstractions                                                      */
/* -------------------------------------------------------------------------- */

#if defined(_WIN32)
  #include <windows.h>
  #define netio_strdup(s)      _strdup(s)
  #define netio_strcasecmp(a,b) _stricmp(a,b)
  #define netio_sleep_ms(ms)   Sleep((DWORD)(ms))
#else
  #include <unistd.h>
  #define netio_strcasecmp(a,b) strcasecmp(a,b)
  #define netio_sleep_ms(ms) \
    do { \
        unsigned int _ms = (unsigned int)(ms); \
        usleep(_ms * 1000); \
    } while (0)
  static inline char *netio_strdup(const char *s)
  {
      if (!s) return NULL;
      size_t len = strlen(s) + 1;
      char *dst = malloc(len);
      if (dst) memcpy(dst, s, len);
      return dst;
  }
#endif

/* -------------------------------------------------------------------------- */
/* Response header storage                                                    */
/* -------------------------------------------------------------------------- */

struct netio_header_entry {
    char *name;
    char *value;
};

struct netio_header_list {
    struct netio_header_entry *entries;
    int32_t count;
    int32_t capacity;
};

struct netio_response_internal {
    struct netio_header_list resp_headers;
};

/* -------------------------------------------------------------------------- */
/* Write context (passed as CURLOPT_WRITEDATA / CURLOPT_HEADERDATA)           */
/* -------------------------------------------------------------------------- */

struct netio_write_ctx {
    netio_session_t   *session;
    netio_response_t  *response;
    unsigned char     *body_buf;
    size_t             body_len;
    size_t             body_cap;
    netio_write_cb     user_cb;
    void              *user_data;
    FILE              *file;
};

/* -------------------------------------------------------------------------- */
/* Session private definition                                                 */
/* -------------------------------------------------------------------------- */

struct netio_session {
    CURL             *curl;
    struct curl_slist *req_headers;

    netio_session_config_t config;

    netio_log_level_t log_level;
    netio_log_cb      log_callback;
    void             *log_callback_data;
};

/* -------------------------------------------------------------------------- */
/* Global init reference count                                                */
/* -------------------------------------------------------------------------- */

extern int netio_init_count;

/* -------------------------------------------------------------------------- */
/* Internal helpers                                                           */
/* -------------------------------------------------------------------------- */

netio_error_t  netio_error_from_curl(CURLcode code);
void           netio_log(const netio_session_t *s, netio_log_level_t level, const char *fmt, ...);
void           netio_response_add_header(netio_response_t *r, const char *line, size_t len);
netio_error_t  netio_response_internal_init(netio_response_t *r);
void           netio_response_internal_free(netio_response_t *r);
size_t         netio_write_callback_adapter(void *data, size_t size, size_t nmemb, void *userdata);
size_t         netio_header_callback_adapter(void *data, size_t size, size_t nmemb, void *userdata);
void           netio_session_apply_curl_opts(netio_session_t *s);
void           netio_session_apply_auth(netio_session_t *s);
void           netio_session_apply_headers(netio_session_t *s);
void           netio_session_apply_proxy(netio_session_t *s);
netio_response_t *netio_request_execute(netio_session_t *s, const char *url,
                                        const unsigned char *body, size_t body_len,
                                        const char *method);
