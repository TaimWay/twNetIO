# twNetIO

A lightweight C networking library that wraps libcurl into a clean, safe, synchronous HTTP/HTTPS API. One header, one shared library, zero hassle.

---

## Table of Contents

- Quick Start
- Building from Source
  - Prerequisites
  - Makefile Targets
  - Install & Uninstall
  - CMake
  - Linking User Code
- Architecture
- API Reference
  - Global Init
  - One-Shot Requests
  - Session & Configuration
  - Session-Based Requests
  - Response Handling
  - Auth
  - Proxy
  - TLS / SSL
  - Retry
  - File Download
  - File Upload
  - Streaming Write Callback
  - Cookie Management
  - Debug Logging
- Error Codes
- Examples
- Testing
- Documentation
- License

---

## Quick Start

```sh
# Install libcurl (once)
pacman -S mingw-w64-x86_64-curl

# Build the static library and install to your MinGW sysroot (once)
make build && make install
```

Write `myapp.c`:

```c
#include <netio.h>

int main(void)
{
    netio_global_init();

    netio_response_t *r = netio_get("https://httpbin.org/get");
    if (r->error == NETIO_OK)
        printf("Status: %d\n%s\n", r->status_code, netio_response_body(r));
    else
        printf("Error: %s\n", netio_error_string(r->error));

    netio_response_free(r);
    netio_global_cleanup();
}
```

Compile & run:

```sh
gcc -std=c99 myapp.c -ltwnetio -lcurl -o myapp && ./myapp
```

After `make install`, `-ltwnetio` works from any directory — no DLL needed, the library is linked directly into your binary (static).
Standard MinGW also pulls in Windows socket/crypto deps automatically; if not, add `-lws2_32 -lwldap32 -lcrypt32`.

> For a shared library (DLL) instead, use `make build.dll && make install-dll`. The DLL approach avoids re-linking curl into every binary but requires `twnetio.dll` at runtime.

---

## Building from Source

### Prerequisites

| Platform | libcurl Installation |
|----------|---------------------|
| **Windows (MinGW)** | `pacman -S mingw-w64-x86_64-curl` |
| **Windows (VCPKG)** | `vcpkg install curl:x64-windows` — set `VCPKG_ROOT` env var |
| **macOS** | `brew install curl` or Xcode CLT |
| **Linux** | `apt install libcurl4-openssl-dev` / `dnf install libcurl-devel` |

Compiler: GCC or Clang, C99 (`-std=c99`). The Makefile auto-detects the platform and finds libcurl via `VCPKG_ROOT` (Windows) or `pkg-config` (macOS/Linux).

### Makefile Targets

Targets follow the CPS standard:

| Target | Description |
|--------|-------------|
| `make build` | Build static library (`libtwnetio.a`) — **default for system install** |
| `make build.dll` | Build shared library (`twnetio.dll` / `libtwnetio.so`) + import lib |
| `make build.debug` | Alias for `make build` |
| `make build.release` | Release build with `-O3 -DNDEBUG` |
| `make check` | Fast syntax/type check (no linking) |
| `make format` | Run `clang-format` on all source files |
| `make tests` | Build and run cmocka test suite |
| `make examples name=<name>` | Build and run an example from `examples/` |
| `make clean` | Remove `target/` build directory |
| `make install` | Install **static** library + header to system paths |
| `make install-dll` | Install **shared** library (DLL) + header to system paths |
| `make uninstall` | Remove installed files |
| `make` / `make help` | Print help (default target) |

### Install & Uninstall

`make install` auto-detects your compiler prefix and installs the **static** library:

- **Header**: `<prefix>/<target>/include/netio.h`
- **Static lib**: `<prefix>/<target>/lib/libtwnetio.a`

For the shared library (DLL), use `make install-dll`:

Override the prefix if needed:

```sh
make install INSTALL_PREFIX=/custom/mingw64
```

This also sets `INSTALL_INCDIR` automatically; override it independently:

```sh
make install INSTALL_INCDIR=/usr/local/include
```

Remove everything:

```sh
make uninstall
```

### CMake

```sh
cmake -B build && cmake --build build
```

CMake produces a static library and also generates `netio.pc` for `pkg-config`.

### Linking User Code

After install, link with `-ltwnetio -lcurl`:

```sh
gcc -std=c99 myapp.c -ltwnetio -lcurl -o myapp
```

Without system install, link manually:

```sh
# Static (recommended — no runtime DLL dependency)
gcc -std=c99 -I include myapp.c target/lib/libtwnetio.a -lcurl -o myapp

# Shared (DLL)
gcc -std=c99 -I include myapp.c target/lib/libtwnetio.dll.a -o myapp
```

Add `-lws2_32 -lwldap32 -lcrypt32` on Windows if those are not pulled in automatically.

---

## Architecture

```
include/netio.h          Public API — single header, 47 functions

src/
  internal.h             Private types, platform macros, internal helpers
  global.c               Reference-counted global init/cleanup (thread-safe)
  error.c                CURLcode → netio_error_t mapping, error descriptions
  log.c                  Internal log dispatch (level filter → callback or stderr)
  session.c              Session lifecycle, config deep-copy, 12 runtime setters,
                         curl_easy_setopt orchestration
  request.c              Core HTTP executor: retry loop, curl callback adapters,
                         write context, all HTTP method wrappers, one-shot helpers
  response.c             Response lifecycle, header parsing, accessor functions
```

Layered design:

| Layer | Files | Responsibility |
|-------|-------|---------------|
| **Core** | _(libcurl)_ | CURL handles, protocol engines |
| **Basic abstraction** | `error.c`, `log.c` | Error mapping, log dispatch |
| **Model** | `session.c`, `response.c`, `internal.h` | Opaque types, lifecycle, data structures |
| **Control** | `request.c` | Retry engine, callback adapters, HTTP method orchestration |
| **Interface** | `netio.h` | Public API — the only file users include |

---

## API Reference

The public API has 47 functions. Everything is prefixed `netio_`.

### Global Init

```c
netio_error_t netio_global_init(void);   // call once before any request
void          netio_global_cleanup(void); // call when done
const char   *netio_version(void);        // returns "0.1.0"
```

`netio_global_init` is reference-counted and thread-safe — you may call it multiple times; each call must be balanced by a matching `netio_global_cleanup`. Only when the internal counter reaches zero is libcurl's global state actually torn down.

### One-Shot Requests

No session needed. Creates a temporary session internally, performs the request, returns the response.

```c
netio_response_t *netio_get(const char *url);
netio_response_t *netio_post(const char *url, const unsigned char *body, size_t body_len);
netio_response_t *netio_put(const char *url, const unsigned char *body, size_t body_len);
netio_response_t *netio_delete(const char *url);
netio_response_t *netio_head(const char *url);
```

### Session & Configuration

For repeated requests with shared settings, create a persistent session:

```c
// 1. Initialise config with safe defaults
netio_session_config_t cfg;
netio_config_defaults(&cfg);

// 2. Override only what you need
cfg.connect_timeout  = 10;   // seconds, 0 = no limit
cfg.transfer_timeout = 30;
cfg.max_retries      = 3;
cfg.log_level        = NETIO_LOG_INFO;

// 3. Create session (deep-copies cfg, you may free/reuse cfg now)
netio_session_t *s = netio_session_create(&cfg);

// 4. Use the session ...

// 5. Tear down
netio_session_destroy(s);
```

**Full `netio_session_config_t` fields:**

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `connect_timeout` | `long` | 0 | Seconds to establish TCP + TLS (0 = none) |
| `transfer_timeout` | `long` | 0 | Seconds for the entire transfer (0 = none) |
| `proxy_type` | `netio_proxy_type_t` | `NETIO_PROXY_NONE` | `NONE`, `HTTP`, `HTTPS`, or `SOCKS5` |
| `proxy_host` | `char *` | NULL | Proxy hostname or IP |
| `proxy_port` | `long` | 0 | Proxy port (0 = default for protocol) |
| `proxy_user` | `char *` | NULL | Proxy username |
| `proxy_pass` | `char *` | NULL | Proxy password |
| `ca_cert_path` | `char *` | NULL | Path to CA bundle (NULL = system default) |
| `ssl_verify` | `bool` | `true` | `false` to skip certificate verification |
| `max_retries` | `int32_t` | 0 | Maximum retry attempts (0 = no retry) |
| `retry_backoff_ms` | `int32_t` | 0 | Initial backoff in milliseconds |
| `retry_backoff_scale` | `int32_t` | 2 | Multiplier (2 = exponential, 1 = constant) |
| `retry_status_codes` | `int32_t[32]` | — | HTTP status codes that trigger a retry |
| `retry_status_count` | `int32_t` | 0 | Number of entries in the above array |
| `auth_type` | `netio_auth_type_t` | `NETIO_AUTH_NONE` | `NONE`, `BASIC`, `BEARER`, or `DIGEST` |
| `auth_user` | `char *` | NULL | Username (Basic/Digest), ignored for Bearer |
| `auth_pass` | `char *` | NULL | Password (Basic/Digest) or token value (Bearer) |
| `custom_headers` | `char **` | NULL | Array of `"Key: Value"` strings |
| `header_count` | `int32_t` | 0 | Number of entries in `custom_headers` |
| `cookie_file` | `char *` | NULL | Path to Netscape-format cookie jar file |
| `write_callback` | `netio_write_cb` | NULL | Streaming write callback (see below) |
| `write_callback_data` | `void *` | NULL | Opaque user data for the callback |
| `download_file` | `char *` | NULL | Path to save response body directly to disk |
| `upload_is_file` | `bool` | `false` | `true` to treat POST/PUT body ptr as a file path |
| `log_level` | `netio_log_level_t` | `NETIO_LOG_OFF` | Minimum severity to emit |
| `log_callback` | `netio_log_cb` | NULL | Custom log handler (NULL = fprintf to stderr) |
| `log_callback_data` | `void *` | NULL | Opaque user data for the log callback |
| `reserved` | `void *[8]` | all NULL | Reserved for ABI forward-compatibility |

**Runtime setters** — call between requests on the same session:

```c
netio_session_set_header(s, "Content-Type", "application/json");
netio_session_clear_headers(s);
netio_session_set_auth_basic  (s, "user", "pass");
netio_session_set_auth_bearer (s, "token");
netio_session_set_auth_digest (s, "user", "pass");
netio_session_set_timeout     (s, 10, 30);
netio_session_set_proxy       (s, NETIO_PROXY_HTTP, "proxy.example.com", 8080);
netio_session_set_proxy_auth  (s, "user", "pass");
netio_session_set_ssl_verify  (s, false);   // testing only!
netio_session_set_ca_cert     (s, "/path/to/ca-bundle.crt");
netio_session_set_cookie_file (s, "/tmp/cookies.txt");
netio_session_set_log_level   (s, NETIO_LOG_DEBUG);
```

### Session-Based Requests

```c
netio_response_t *netio_session_get   (s, url);
netio_response_t *netio_session_post  (s, url, body, body_len);
netio_response_t *netio_session_put   (s, url, body, body_len);
netio_response_t *netio_session_delete(s, url);
netio_response_t *netio_session_head  (s, url);
```

All return a newly-allocated `netio_response_t *`. The caller **must** eventually call `netio_response_free()` to release it.

### Response Handling

```c
struct netio_response {
    int32_t        status_code;   // HTTP status code (0 if network error)
    netio_error_t  error;         // NETIO_OK on success
    char          *final_url;     // URL after redirects
    char          *content_type;  // Content-Type header value
    unsigned char *body;          // Response body (NULL for file downloads)
    size_t         body_len;      // Body length in bytes
    char          *file_path;     // Output file path (file download mode)
};
```

Accessor functions (safe wrappers with NULL checks):

```c
void                netio_response_free(r);
int32_t             netio_response_status_code(r);
const char         *netio_response_body(r);         // body as C string, NULL if not text
const unsigned char *netio_response_data(r);         // raw body bytes
size_t              netio_response_body_len(r);
const char         *netio_response_header(r, key);  // case-insensitive header lookup
```

### Auth

```c
// Basic
netio_session_set_auth_basic(s, "alice", "s3cret");

// Bearer token
netio_session_set_auth_bearer(s, "gho_xxxx...");

// Digest
netio_session_set_auth_digest(s, "alice", "s3cret");
```

### Proxy

```c
netio_session_set_proxy(s, NETIO_PROXY_SOCKS5, "127.0.0.1", 1080);
netio_session_set_proxy_auth(s, "proxyuser", "proxypass");
```

Set `proxy_type` to `NETIO_PROXY_NONE` to disable.

### TLS / SSL

```c
// Skip verification (insecure — testing only!)
netio_session_set_ssl_verify(s, false);

// Custom CA certificate bundle
netio_session_set_ca_cert(s, "/etc/ssl/certs/ca-certificates.crt");
```

### Retry

```c
cfg.max_retries = 3;
cfg.retry_backoff_ms   = 1000;   // 1 second initial wait
cfg.retry_backoff_scale = 2;     // exponential: 1s → 2s → 4s
cfg.retry_status_codes[0] = 429; // Too Many Requests
cfg.retry_status_codes[1] = 503; // Service Unavailable
cfg.retry_status_count    = 2;
```

Retries are triggered when the server returns a matching HTTP status code **or** when libcurl encounters a network-level error (timeout, connection refused, etc.).

### File Download

```c
cfg.download_file = "output.bin";
// response->file_path will be "output.bin"
// response->body will be NULL
```

### File Upload

```c
cfg.upload_is_file = true;

// The body parameter is treated as a file path; body_len is (size_t)-1
netio_response_t *r = netio_session_put(s, upload_url,
    (unsigned char *)"local_file.dat", (size_t)-1);
```

### Streaming Write Callback

For real-time processing or memory-constrained environments, provide a custom write callback:

```c
size_t my_write(void *data, size_t size, size_t nmemb, void *userdata)
{
    size_t total = size * nmemb;
    fwrite(data, 1, total, (FILE *)userdata);
    return total;
}

cfg.write_callback      = my_write;
cfg.write_callback_data = stdout;
```

When a callback is set, `response->body` will be NULL. The callback must return the number of bytes consumed; returning a smaller value aborts the transfer.

### Cookie Management

```c
cfg.cookie_file = "/tmp/cookies.txt";
```

The same file is used for both loading (CURLOPT_COOKIEFILE) and saving (CURLOPT_COOKIEJAR). Set to NULL for in-memory-only cookies (not persisted between sessions).

### Debug Logging

```c
cfg.log_level = NETIO_LOG_DEBUG;
```

Levels: `NETIO_LOG_OFF`, `NETIO_LOG_ERROR`, `NETIO_LOG_WARN`, `NETIO_LOG_INFO`, `NETIO_LOG_DEBUG`, `NETIO_LOG_VERBOSE`.

`NETIO_LOG_VERBOSE` additionally enables libcurl's `CURLOPT_VERBOSE` output.

Custom log callback:

```c
void my_log(netio_log_level_t level, const char *msg, void *userdata)
{
    fprintf((FILE *)userdata, "[%d] %s\n", level, msg);
}

cfg.log_callback      = my_log;
cfg.log_callback_data = stderr;
```

---

## Error Codes

Every request function returns a `netio_response_t` where `r->error` indicates success or failure.

| Constant | Value | Meaning |
|----------|-------|---------|
| `NETIO_OK` | 0 | Success |
| `NETIO_E_INIT` | -1 | Global initialisation failed (likely curl init error) |
| `NETIO_E_SESSION` | -2 | Session is NULL or in an invalid state |
| `NETIO_E_MEMORY` | -3 | Memory allocation failed |
| `NETIO_E_INVALID_PARAM` | -4 | NULL pointer or out-of-range argument |
| `NETIO_E_CURL_ERROR` | -5 | libcurl internal error (see log for details) |
| `NETIO_E_HTTP_ERROR` | -6 | Server returned HTTP status >= 400 |
| `NETIO_E_TIMEOUT` | -7 | Connect or transfer timeout reached |
| `NETIO_E_SSL` | -8 | TLS/SSL handshake or certificate verification failed |
| `NETIO_E_RETRY_EXHAUST` | -9 | All configured retries exhausted without success |
| `NETIO_E_FILE_IO` | -10 | File open, read, or write error |
| `NETIO_E_COOKIE` | -11 | Cookie engine error |
| `NETIO_E_PARSE` | -12 | Response parsing failure |

Get a human-readable description:

```c
printf("Error: %s\n", netio_error_string(r->error));
```

---

## Examples

Runnable examples live in `examples/`:

| File | Description |
|------|-------------|
| `simple_get.c` | Minimal one-shot GET |
| `session_post.c` | POST JSON with a configured session |
| `file_upload.c` | Upload a file via HTTP PUT |
| `ssl_config.c` | SSL verification and custom CA bundle |

Build and run an example:

```sh
make examples name=simple_get
```

---

## Testing

```sh
make tests
```

Requires [cmocka](https://cmocka.org/) and an internet connection (integration tests hit `https://httpbin.org`).

---

## Documentation

Generate HTML API docs with Doxygen:

```sh
doxygen Doxyfile
# opens doc/html/index.html
```

The public header `include/netio.h` is fully annotated with Doxygen comments — every struct field, enum value, and function has `@brief`, `@param`, and `@returns`.

---

## License

AGPL-3.0 — see [LICENSE](LICENSE) for the full text.
