/* SPDX-License-Identifier: AGPL-3.0 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include <curl/curl.h>
#include "netio.h"

/* Re-declare internal helper for testing */
netio_error_t netio_error_from_curl(CURLcode code);

void test_error_string_all(void **state)
{
    (void)state;

    assert_string_equal(netio_error_string(NETIO_OK), "Success");
    assert_string_equal(netio_error_string(NETIO_E_INIT), "Global initialisation failed");
    assert_string_equal(netio_error_string(NETIO_E_SESSION), "Invalid or exhausted session");
    assert_string_equal(netio_error_string(NETIO_E_MEMORY), "Out of memory");
    assert_string_equal(netio_error_string(NETIO_E_INVALID_PARAM), "Invalid parameter");
    assert_string_equal(netio_error_string(NETIO_E_CURL_ERROR), "libcurl internal error");
    assert_string_equal(netio_error_string(NETIO_E_HTTP_ERROR), "HTTP client or server error");
    assert_string_equal(netio_error_string(NETIO_E_TIMEOUT), "Connection or transfer timeout");
    assert_string_equal(netio_error_string(NETIO_E_SSL), "TLS/SSL handshake or certificate error");
    assert_string_equal(netio_error_string(NETIO_E_RETRY_EXHAUST), "All retry attempts exhausted");
    assert_string_equal(netio_error_string(NETIO_E_FILE_IO), "File I/O error");
    assert_string_equal(netio_error_string(NETIO_E_COOKIE), "Cookie engine error");
    assert_string_equal(netio_error_string(NETIO_E_PARSE), "Response parsing failure");
}

void test_error_from_curl_map(void **state)
{
    (void)state;

    assert_int_equal(netio_error_from_curl(CURLE_OK), NETIO_OK);
    assert_int_equal(netio_error_from_curl(CURLE_URL_MALFORMAT), NETIO_E_INVALID_PARAM);
    assert_int_equal(netio_error_from_curl(CURLE_UNSUPPORTED_PROTOCOL), NETIO_E_INVALID_PARAM);
    assert_int_equal(netio_error_from_curl(CURLE_COULDNT_CONNECT), NETIO_E_TIMEOUT);
    assert_int_equal(netio_error_from_curl(CURLE_OPERATION_TIMEDOUT), NETIO_E_TIMEOUT);
    assert_int_equal(netio_error_from_curl(CURLE_SSL_CONNECT_ERROR), NETIO_E_SSL);
    assert_int_equal(netio_error_from_curl(CURLE_SSL_CERTPROBLEM), NETIO_E_SSL);
    assert_int_equal(netio_error_from_curl(CURLE_OUT_OF_MEMORY), NETIO_E_MEMORY);
    assert_int_equal(netio_error_from_curl(CURLE_TOO_MANY_REDIRECTS), NETIO_E_HTTP_ERROR);
    assert_int_equal(netio_error_from_curl(CURLE_WRITE_ERROR), NETIO_E_FILE_IO);
    assert_int_equal(netio_error_from_curl(CURLE_COOKIE_NOT_FOUND), NETIO_E_COOKIE);
}
