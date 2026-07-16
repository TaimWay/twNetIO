/* SPDX-License-Identifier: AGPL-3.0 */

/** @file netio.h
 *  @brief twNetIO public API header --- lightweight synchronous HTTP/HTTPS library wrapping libcurl.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* -------------------------------------------------------------------------- */
/* Version                                                                    */
/* -------------------------------------------------------------------------- */

#define NETIO_VERSION_MAJOR 0
#define NETIO_VERSION_MINOR 1
#define NETIO_VERSION_PATCH 0
#define NETIO_VERSION_STRING "0.1.0"

#define NETIO_MAX_RETRY_CODES 32

/* -------------------------------------------------------------------------- */
/* Error codes                                                                */
/* -------------------------------------------------------------------------- */

/** @brief Unified error codes used by all twNetIO functions.
 *
 *  NETIO_OK always indicates success.
 *  Negative values indicate failures; the calling code can obtain a
 *  human-readable description via netio_error_string().
 */
typedef enum {
    NETIO_OK              =  0,  /**< Success                                     */
    NETIO_E_INIT          = -1,  /**< Global init failure                        */
    NETIO_E_SESSION       = -2,  /**< Invalid or exhausted session               */
    NETIO_E_MEMORY        = -3,  /**< Out of memory                              */
    NETIO_E_INVALID_PARAM = -4,  /**< NULL pointer or out-of-range argument      */
    NETIO_E_CURL_ERROR    = -5,  /**< libcurl-internal error (details logged)    */
    NETIO_E_HTTP_ERROR    = -6,  /**< HTTP status code indicates client/server error */
    NETIO_E_TIMEOUT       = -7,  /**< Connect or transfer timeout hit            */
    NETIO_E_SSL           = -8,  /**< TLS/SSL handshake or certificate error     */
    NETIO_E_RETRY_EXHAUST = -9,  /**< All configured retry attempts exhausted    */
    NETIO_E_FILE_IO       = -10, /**< File open / read / write failure           */
    NETIO_E_COOKIE        = -11, /**< Cookie engine error                        */
    NETIO_E_PARSE         = -12, /**< Response parsing failure                   */
} netio_error_t;

/* -------------------------------------------------------------------------- */
/* Log level                                                                  */
/* -------------------------------------------------------------------------- */

/** @brief Verbosity level for debug / diagnostic output. */
typedef enum {
    NETIO_LOG_OFF     = 0,  /**< No output                                      */
    NETIO_LOG_ERROR   = 1,  /**< Fatal / request-breaking events only           */
    NETIO_LOG_WARN    = 2,  /**< Non-fatal anomalies                            */
    NETIO_LOG_INFO    = 3,  /**< High-level request summary                     */
    NETIO_LOG_DEBUG   = 4,  /**< Detailed internal state                        */
    NETIO_LOG_VERBOSE = 5,  /**< Maximum verbosity (includes libcurl trace)     */
} netio_log_level_t;

/* -------------------------------------------------------------------------- */
/* Authentication type                                                        */
/* -------------------------------------------------------------------------- */

/** @brief HTTP authentication scheme. */
typedef enum {
    NETIO_AUTH_NONE   = 0,  /**< No authentication                              */
    NETIO_AUTH_BASIC  = 1,  /**< HTTP Basic (RFC 7617)                          */
    NETIO_AUTH_BEARER = 2,  /**< Bearer token (RFC 6750)                        */
    NETIO_AUTH_DIGEST = 3,  /**< HTTP Digest (RFC 7616)                         */
} netio_auth_type_t;

/* -------------------------------------------------------------------------- */
/* Proxy type                                                                 */
/* -------------------------------------------------------------------------- */

/** @brief Proxy protocol. */
typedef enum {
    NETIO_PROXY_NONE   = 0,  /**< Direct connection (no proxy)                  */
    NETIO_PROXY_HTTP   = 1,  /**< HTTP proxy                                    */
    NETIO_PROXY_HTTPS  = 2,  /**< HTTPS proxy                                   */
    NETIO_PROXY_SOCKS5 = 3,  /**< SOCKS5 proxy                                  */
} netio_proxy_type_t;

/* -------------------------------------------------------------------------- */
/* Callback types                                                             */
/* -------------------------------------------------------------------------- */

/** @brief User-provided write callback for streaming response data.
 *
 *  @param data     Pointer to received chunk.
 *  @param size     Element size (always 1).
 *  @param nmemb    Number of elements in this chunk.
 *  @param userdata Opaque pointer set in session config.
 *  @returns        Number of bytes actually consumed (must equal @p size * @p nmemb,
 *                  otherwise the transfer is aborted).
 */
typedef size_t (*netio_write_cb)(void *data, size_t size, size_t nmemb, void *userdata);

/** @brief User-provided log callback.
 *
 *  @param level    Severity level of the message.
 *  @param msg      Null-terminated log line (UTF-8).
 *  @param userdata Opaque pointer set in session config.
 */
typedef void (*netio_log_cb)(netio_log_level_t level, const char *msg, void *userdata);

/* -------------------------------------------------------------------------- */
/* Opaque types (implementation hidden in src/)                               */
/* -------------------------------------------------------------------------- */

/** @brief Opaque session handle. Created by netio_session_create(). */
typedef struct netio_session netio_session_t;

/** @brief Opaque response handle. Returned by all request functions. */
typedef struct netio_response netio_response_t;

/* -------------------------------------------------------------------------- */
/* Response structure (public fields, read-only for the caller)               */
/* -------------------------------------------------------------------------- */

/** @brief HTTP response container.
 *
 *  The caller obtains a pointer from any request function and must release it
 *  via netio_response_free().  All pointer fields are owned by the response
 *  object and must not be freed separately.
 */
struct netio_response {
    int32_t        status_code;  /**< HTTP status code (0 if a network-level error occurred) */
    netio_error_t  error;        /**< Library error code; NETIO_OK on success                */
    char          *final_url;    /**< Final URL after redirects (NULL if unavailable)        */
    char          *content_type; /**< Content-Type header value (NULL if unavailable)        */
    unsigned char *body;         /**< Response body (NULL for file downloads or errors)      */
    size_t         body_len;     /**< Response body length in bytes                          */
    char          *file_path;    /**< Path of downloaded file (NULL otherwise)               */
    void          *internal;     /**< Reserved for library internal use (do not touch)       */
};

/* -------------------------------------------------------------------------- */
/* Session configuration                                                      */
/* -------------------------------------------------------------------------- */

/** @brief Session configuration passed to netio_session_create().
 *
 *  Use netio_config_defaults() to initialise with safe defaults, then
 *  override only the fields you need.  The session will deep-copy all
 *  string and array fields, so the caller may free or reuse this struct
 *  immediately after netio_session_create() returns.
 */
typedef struct {
    /* -- Timeout ---------------------------------------------------------- */
    long connect_timeout;   /**< Maximum seconds to establish TCP + TLS connection (0 = none) */
    long transfer_timeout;  /**< Maximum seconds for the entire transfer (0 = none)           */

    /* -- Proxy ------------------------------------------------------------ */
    netio_proxy_type_t proxy_type; /**< Proxy protocol                                       */
    char              *proxy_host; /**< Proxy hostname or IP (NULL = unused)                 */
    long               proxy_port; /**< Proxy port (0 = default for protocol)                */
    char              *proxy_user; /**< Proxy username (NULL = none)                         */
    char              *proxy_pass; /**< Proxy password (NULL = none)                         */

    /* -- SSL/TLS ---------------------------------------------------------- */
    char *ca_cert_path; /**< Path to CA certificate bundle (NULL = system default) */
    bool  ssl_verify;   /**< false to skip server certificate verification (insecure!) */

    /* -- Retry ------------------------------------------------------------ */
    int32_t max_retries;        /**< Maximum retry count (0 = no retry)                 */
    int32_t retry_backoff_ms;   /**< Initial backoff interval in milliseconds           */
    int32_t retry_backoff_scale; /**< Backoff multiplier (2 = exponential, 1 = constant) */
    int32_t retry_status_codes[NETIO_MAX_RETRY_CODES];
                                /**< HTTP status codes that trigger a retry             */
    int32_t retry_status_count; /**< Number of entries in retry_status_codes[]           */

    /* -- Authentication --------------------------------------------------- */
    netio_auth_type_t auth_type; /**< Authentication scheme                              */
    char             *auth_user; /**< Username (Basic/Digest) or ignored (Bearer)        */
    char             *auth_pass; /**< Password (Basic/Digest) or token value (Bearer)    */

    /* -- Custom headers --------------------------------------------------- */
    char  **custom_headers; /**< Array of "Key: Value" strings                              */
    int32_t header_count;   /**< Number of entries in custom_headers[]                      */

    /* -- Cookie engine ---------------------------------------------------- */
    char *cookie_file; /**< Path to Netscape-format cookie jar (NULL = in-memory only) */

    /* -- Streaming / file I/O --------------------------------------------- */
    netio_write_cb write_callback;      /**< Streaming write callback (NULL = buffer into body) */
    void          *write_callback_data;  /**< Opaque pointer passed to write_callback           */

    char *download_file; /**< Path to save response body directly (NULL = buffer into body)   */
    bool  upload_is_file; /**< true: body/bod_len passed to POST/PUT is a file path            */

    /* -- Logging ---------------------------------------------------------- */
    netio_log_level_t log_level;      /**< Minimum severity to emit                      */
    netio_log_cb      log_callback;   /**< User callback (NULL = fprintf to stderr)      */
    void             *log_callback_data; /**< Opaque pointer passed to log_callback      */

    /* -- Reserved --------------------------------------------------------- */
    void *reserved[8]; /**< Reserved for future extensions (must be NULL) */
} netio_session_config_t;

/* ========================================================================== */
/*                        Public API functions                                */
/* ========================================================================== */

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Global init / cleanup                                                      */
/* -------------------------------------------------------------------------- */

/** @brief Initialise the library globally (reference-counted, thread-safe).
 *
 *  Must be called at least once before any session is created.
 *  Each call increments an internal counter; matching netio_global_cleanup()
 *  calls decrement it until the counter reaches zero, at which point the
 *  underlying libcurl global state is actually torn down.
 *
 *  @returns NETIO_OK on success, or NETIO_E_INIT if libcurl init failed.
 */
netio_error_t netio_global_init(void);

/** @brief Counterpart to netio_global_init().  Safe to call at any time. */
void netio_global_cleanup(void);

/** @brief Return the library version string (e.g. "0.1.0"). */
const char *netio_version(void);

/* -------------------------------------------------------------------------- */
/* Error description                                                          */
/* -------------------------------------------------------------------------- */

/** @brief Return a human-readable description of an error code.
 *
 *  @param error A netio_error_t value.
 *  @returns     Statically-allocated string (never NULL).
 */
const char *netio_error_string(netio_error_t error);

/* -------------------------------------------------------------------------- */
/* Session configuration defaults                                             */
/* -------------------------------------------------------------------------- */

/** @brief Populate @p config with safe defaults.
 *
 *  - All timeouts: 0 (no limit)
 *  - Proxy: disabled
 *  - SSL verify: enabled
 *  - Retry: disabled
 *  - Auth: none
 *  - Log: OFF
 *  - reserved[]: zeroed
 *
 *  @param config Pointer to a caller-allocated netio_session_config_t.
 */
void netio_config_defaults(netio_session_config_t *config);

/* -------------------------------------------------------------------------- */
/* Session lifecycle                                                          */
/* -------------------------------------------------------------------------- */

/** @brief Create a new HTTP session with the given configuration.
 *
 *  The session deep-copies @p config so the caller may free or reuse it
 *  immediately.
 *
 *  @param config Pointer to configuration struct (NULL = defaults).
 *  @returns      A new session handle, or NULL on memory allocation failure.
 */
netio_session_t *netio_session_create(const netio_session_config_t *config);

/** @brief Destroy a session and release all associated resources.
 *
 *  @param session Session handle returned by netio_session_create().
 */
void netio_session_destroy(netio_session_t *session);

/* -------------------------------------------------------------------------- */
/* Runtime setters (may be called between requests on the same session)       */
/* -------------------------------------------------------------------------- */

/** @brief Add or replace a custom HTTP header.
 *
 *  @param s     Session handle.
 *  @param key   Header name (e.g. "Content-Type").
 *  @param value Header value (e.g. "application/json").
 *  @returns     NETIO_OK or NETIO_E_INVALID_PARAM / NETIO_E_MEMORY.
 */
netio_error_t netio_session_set_header(netio_session_t *s, const char *key, const char *value);

/** @brief Remove all custom headers from the session.
 *
 *  @param s Session handle.
 *  @returns NETIO_OK.
 */
netio_error_t netio_session_clear_headers(netio_session_t *s);

/** @brief Enable HTTP Basic authentication.
 *
 *  @param s    Session handle.
 *  @param user Username.
 *  @param pass Password.
 *  @returns    NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_auth_basic(netio_session_t *s, const char *user, const char *pass);

/** @brief Enable Bearer token authentication.
 *
 *  @param s     Session handle.
 *  @param token Bearer token string.
 *  @returns     NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_auth_bearer(netio_session_t *s, const char *token);

/** @brief Enable HTTP Digest authentication.
 *
 *  @param s    Session handle.
 *  @param user Username.
 *  @param pass Password.
 *  @returns    NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_auth_digest(netio_session_t *s, const char *user, const char *pass);

/** @brief Set connection and transfer timeouts.
 *
 *  @param s     Session handle.
 *  @param conn  Connect timeout in seconds (0 = none).
 *  @param trans Transfer timeout in seconds (0 = none).
 *  @returns     NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_timeout(netio_session_t *s, long conn, long trans);

/** @brief Configure proxy settings.
 *
 *  @param s    Session handle.
 *  @param type Proxy protocol (NETIO_PROXY_NONE to disable).
 *  @param host Proxy hostname or IP.
 *  @param port Proxy port.
 *  @returns    NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_proxy(netio_session_t *s, netio_proxy_type_t type,
                                      const char *host, long port);

/** @brief Set proxy credentials.
 *
 *  @param s    Session handle.
 *  @param user Proxy username.
 *  @param pass Proxy password.
 *  @returns    NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_proxy_auth(netio_session_t *s, const char *user, const char *pass);

/** @brief Enable or disable SSL certificate verification.
 *
 *  @param s      Session handle.
 *  @param verify true to verify, false to skip (INSECURE).
 *  @returns      NETIO_OK.
 */
netio_error_t netio_session_set_ssl_verify(netio_session_t *s, bool verify);

/** @brief Set a custom CA certificate bundle path.
 *
 *  @param s    Session handle.
 *  @param path Path to CA bundle (NULL = system default).
 *  @returns    NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_ca_cert(netio_session_t *s, const char *path);

/** @brief Enable cookie engine and specify a cookie jar file.
 *
 *  @param s    Session handle.
 *  @param path Path to cookie jar (NULL = in-memory only).
 *  @returns    NETIO_OK or NETIO_E_INVALID_PARAM.
 */
netio_error_t netio_session_set_cookie_file(netio_session_t *s, const char *path);

/** @brief Set minimum log verbosity level.
 *
 *  @param s     Session handle.
 *  @param level Desired level.
 *  @returns     NETIO_OK.
 */
netio_error_t netio_session_set_log_level(netio_session_t *s, netio_log_level_t level);

/* -------------------------------------------------------------------------- */
/* HTTP requests                                                              */
/* -------------------------------------------------------------------------- */

/** @brief Perform an HTTP GET request.
 *
 *  @param s   Session handle.
 *  @param url Fully-qualified URL (including scheme).
 *  @returns   Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_session_get(netio_session_t *s, const char *url);

/** @brief Perform an HTTP POST request.
 *
 *  @param s        Session handle.
 *  @param url      Fully-qualified URL.
 *  @param body     Request body buffer (NULL for empty body).  If the session
 *                  was configured with upload_is_file=true this is interpreted
 *                  as a file path instead.
 *  @param body_len Length of @p body in bytes; (size_t)-1 if body is a file path.
 *  @returns        Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_session_post(netio_session_t *s, const char *url,
                                     const unsigned char *body, size_t body_len);

/** @brief Perform an HTTP PUT request.
 *
 *  @param s        Session handle.
 *  @param url      Fully-qualified URL.
 *  @param body     Request body buffer (NULL for empty body).  If the session
 *                  was configured with upload_is_file=true this is interpreted
 *                  as a file path instead.
 *  @param body_len Length of @p body in bytes; (size_t)-1 if body is a file path.
 *  @returns        Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_session_put(netio_session_t *s, const char *url,
                                    const unsigned char *body, size_t body_len);

/** @brief Perform an HTTP DELETE request.
 *
 *  @param s   Session handle.
 *  @param url Fully-qualified URL.
 *  @returns   Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_session_delete(netio_session_t *s, const char *url);

/** @brief Perform an HTTP HEAD request (no response body).
 *
 *  @param s   Session handle.
 *  @param url Fully-qualified URL.
 *  @returns   Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_session_head(netio_session_t *s, const char *url);

/* -------------------------------------------------------------------------- */
/* Response accessors                                                         */
/* -------------------------------------------------------------------------- */

/** @brief Free a response and all associated memory.
 *
 *  @param r Response handle returned by any request function.
 */
void netio_response_free(netio_response_t *r);

/** @brief Return the response body as a null-terminated C string.
 *
 *  @param r Response handle.
 *  @returns Null-terminated string, or NULL if body is NULL or not text.
 */
const char *netio_response_body(const netio_response_t *r);

/** @brief Return raw response body bytes.
 *
 *  @param r Response handle.
 *  @returns Pointer to body buffer, or NULL.
 */
const unsigned char *netio_response_data(const netio_response_t *r);

/** @brief Return response body length.
 *
 *  @param r Response handle.
 *  @returns Body length in bytes.
 */
size_t netio_response_body_len(const netio_response_t *r);

/** @brief Look up a response header value by name (case-insensitive).
 *
 *  @param r   Response handle.
 *  @param key Header name.
 *  @returns   Header value string (owned by response), or NULL if not found.
 */
const char *netio_response_header(const netio_response_t *r, const char *key);

/** @brief Return the HTTP status code.
 *
 *  @param r Response handle.
 *  @returns HTTP status code (0 if a network error occurred).
 */
int32_t netio_response_status_code(const netio_response_t *r);

/* -------------------------------------------------------------------------- */
/* Convenience functions (one-shot, no session needed)                        */
/* -------------------------------------------------------------------------- */

/** @brief Convenience: perform a one-shot HTTP GET request.
 *
 *  @param url Fully-qualified URL.
 *  @returns   Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_get(const char *url);

/** @brief Convenience: perform a one-shot HTTP POST request.
 *
 *  @param url      Fully-qualified URL.
 *  @param body     Request body buffer (NULL for empty body).
 *  @param body_len Length of @p body in bytes.
 *  @returns        Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_post(const char *url, const unsigned char *body, size_t body_len);

/** @brief Convenience: perform a one-shot HTTP PUT request.
 *
 *  @param url      Fully-qualified URL.
 *  @param body     Request body buffer (NULL for empty body).
 *  @param body_len Length of @p body in bytes.
 *  @returns        Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_put(const char *url, const unsigned char *body, size_t body_len);

/** @brief Convenience: perform a one-shot HTTP DELETE request.
 *
 *  @param url Fully-qualified URL.
 *  @returns   Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_delete(const char *url);

/** @brief Convenience: perform a one-shot HTTP HEAD request.
 *
 *  @param url Fully-qualified URL.
 *  @returns   Newly-allocated response; caller must call netio_response_free().
 */
netio_response_t *netio_head(const char *url);

#ifdef __cplusplus
}
#endif
