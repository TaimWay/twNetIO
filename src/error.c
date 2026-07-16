/* SPDX-License-Identifier: AGPL-3.0 */

#include "internal.h"

/* -------------------------------------------------------------------------- */
/* Error code mapping: CURLcode -> netio_error_t                              */
/* -------------------------------------------------------------------------- */

netio_error_t netio_error_from_curl(CURLcode code)
{
    switch (code)
    {
    case CURLE_OK:
        return NETIO_OK;
    case CURLE_UNSUPPORTED_PROTOCOL:
    case CURLE_URL_MALFORMAT:
        return NETIO_E_INVALID_PARAM;
    case CURLE_COULDNT_RESOLVE_PROXY:
    case CURLE_COULDNT_RESOLVE_HOST:
    case CURLE_COULDNT_CONNECT:
    case CURLE_OPERATION_TIMEDOUT:
        return NETIO_E_TIMEOUT;
    case CURLE_SSL_CONNECT_ERROR:
    case CURLE_SSL_CERTPROBLEM:
    case CURLE_SSL_CIPHER:
    case CURLE_SSL_CACERT:
    case CURLE_SSL_CACERT_BADFILE:
    case CURLE_SSL_SHUTDOWN_FAILED:
    case CURLE_SSL_CRL_BADFILE:
    case CURLE_SSL_ISSUER_ERROR:
    case CURLE_SSL_PINNEDPUBKEYNOTMATCH:
    case CURLE_SSL_INVALIDCERTSTATUS:
        return NETIO_E_SSL;
    case CURLE_OUT_OF_MEMORY:
        return NETIO_E_MEMORY;
    case CURLE_TOO_MANY_REDIRECTS:
        return NETIO_E_HTTP_ERROR;
    case CURLE_GOT_NOTHING:
        return NETIO_E_HTTP_ERROR;
    case CURLE_SEND_ERROR:
    case CURLE_RECV_ERROR:
    case CURLE_READ_ERROR:
    case CURLE_WRITE_ERROR:
        return NETIO_E_FILE_IO;
    default:
        return NETIO_E_CURL_ERROR;
    }
}

/* -------------------------------------------------------------------------- */
/* Human-readable error descriptions                                          */
/* -------------------------------------------------------------------------- */

static const char *netio_error_msgs[] = {
    [0]                      = "Success",
    [-NETIO_E_INIT]          = "Global initialisation failed",
    [-NETIO_E_SESSION]       = "Invalid or exhausted session",
    [-NETIO_E_MEMORY]        = "Out of memory",
    [-NETIO_E_INVALID_PARAM] = "Invalid parameter",
    [-NETIO_E_CURL_ERROR]    = "libcurl internal error",
    [-NETIO_E_HTTP_ERROR]    = "HTTP client or server error",
    [-NETIO_E_TIMEOUT]       = "Connection or transfer timeout",
    [-NETIO_E_SSL]           = "TLS/SSL handshake or certificate error",
    [-NETIO_E_RETRY_EXHAUST] = "All retry attempts exhausted",
    [-NETIO_E_FILE_IO]       = "File I/O error",
    [-NETIO_E_COOKIE]        = "Cookie engine error",
    [-NETIO_E_PARSE]         = "Response parsing failure",
};

#define NETIO_ERROR_MSG_COUNT (sizeof(netio_error_msgs) / sizeof(netio_error_msgs[0]))

const char *netio_error_string(netio_error_t error)
{
    if (error == NETIO_OK)
    {
        return netio_error_msgs[0];
    }
    int idx = -error;
    if (idx > 0 && (size_t)idx < NETIO_ERROR_MSG_COUNT && netio_error_msgs[idx] != NULL)
    {
        return netio_error_msgs[idx];
    }
    return "Unknown error";
}
