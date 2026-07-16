/* SPDX-License-Identifier: AGPL-3.0 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdlib.h>
#include "netio.h"

void test_config_defaults(void **state)
{
    (void)state;
    netio_session_config_t cfg;
    memset(&cfg, 0xFF, sizeof(cfg));
    netio_config_defaults(&cfg);

    assert_int_equal(cfg.connect_timeout, 0);
    assert_int_equal(cfg.transfer_timeout, 0);
    assert_int_equal(cfg.proxy_type, NETIO_PROXY_NONE);
    assert_null(cfg.proxy_host);
    assert_int_equal(cfg.proxy_port, 0);
    assert_true(cfg.ssl_verify);
    assert_null(cfg.ca_cert_path);
    assert_int_equal(cfg.max_retries, 0);
    assert_int_equal(cfg.retry_backoff_ms, 0);
    assert_int_equal(cfg.retry_backoff_scale, 2);
    assert_int_equal(cfg.auth_type, NETIO_AUTH_NONE);
    assert_null(cfg.auth_user);
    assert_null(cfg.auth_pass);
    assert_int_equal(cfg.header_count, 0);
    assert_null(cfg.custom_headers);
    assert_null(cfg.cookie_file);
    assert_null(cfg.write_callback);
    assert_null(cfg.download_file);
    assert_int_equal(cfg.log_level, NETIO_LOG_OFF);
    assert_null(cfg.log_callback);

    for (int i = 0; i < 8; i++)
    {
        assert_null(cfg.reserved[i]);
    }
}

void test_session_create_destroy(void **state)
{
    (void)state;

    netio_session_config_t cfg;
    netio_config_defaults(&cfg);

    netio_session_t *s = netio_session_create(&cfg);
    assert_non_null(s);
    netio_session_destroy(s);

    /* NULL config */
    s = netio_session_create(NULL);
    assert_non_null(s);
    netio_session_destroy(s);

    /* Double destroy is safe */
    netio_session_destroy(NULL);
}

void test_session_set_header(void **state)
{
    (void)state;

    netio_session_t *s = netio_session_create(NULL);
    assert_non_null(s);

    netio_error_t rc = netio_session_set_header(s, "X-Test", "value");
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_header(NULL, "X", "v");
    assert_int_equal(rc, NETIO_E_INVALID_PARAM);

    rc = netio_session_set_header(s, NULL, "v");
    assert_int_equal(rc, NETIO_E_INVALID_PARAM);

    netio_session_destroy(s);
}

void test_session_clear_headers(void **state)
{
    (void)state;

    netio_session_t *s = netio_session_create(NULL);
    assert_non_null(s);

    netio_session_set_header(s, "X-1", "a");
    netio_session_set_header(s, "X-2", "b");

    netio_error_t rc = netio_session_clear_headers(s);
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_clear_headers(NULL);
    assert_int_equal(rc, NETIO_E_INVALID_PARAM);

    netio_session_destroy(s);
}

void test_session_set_auth(void **state)
{
    (void)state;

    netio_session_t *s = netio_session_create(NULL);
    assert_non_null(s);

    netio_error_t rc = netio_session_set_auth_basic(s, "user", "pass");
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_auth_bearer(s, "token123");
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_auth_digest(s, "user2", "pass2");
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_auth_basic(NULL, "u", "p");
    assert_int_equal(rc, NETIO_E_INVALID_PARAM);

    netio_session_destroy(s);
}

void test_session_set_timeout(void **state)
{
    (void)state;

    netio_session_t *s = netio_session_create(NULL);
    assert_non_null(s);

    netio_error_t rc = netio_session_set_timeout(s, 30, 120);
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_timeout(NULL, 1, 1);
    assert_int_equal(rc, NETIO_E_INVALID_PARAM);

    netio_session_destroy(s);
}

void test_session_set_proxy(void **state)
{
    (void)state;

    netio_session_t *s = netio_session_create(NULL);
    assert_non_null(s);

    netio_error_t rc = netio_session_set_proxy(s, NETIO_PROXY_HTTP, "proxy.example.com", 8080);
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_proxy(s, NETIO_PROXY_NONE, NULL, 0);
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_proxy(s, NETIO_PROXY_SOCKS5, NULL, 1080);
    assert_int_equal(rc, NETIO_E_INVALID_PARAM);

    netio_session_destroy(s);
}

void test_session_set_ssl(void **state)
{
    (void)state;

    netio_session_t *s = netio_session_create(NULL);
    assert_non_null(s);

    netio_error_t rc = netio_session_set_ssl_verify(s, false);
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_ssl_verify(s, true);
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_ssl_verify(NULL, false);
    assert_int_equal(rc, NETIO_E_INVALID_PARAM);

    rc = netio_session_set_ca_cert(s, "/path/to/ca.pem");
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_ca_cert(s, NULL);
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_cookie_file(s, "/tmp/cookies.txt");
    assert_int_equal(rc, NETIO_OK);

    rc = netio_session_set_cookie_file(s, NULL);
    assert_int_equal(rc, NETIO_OK);

    netio_session_destroy(s);
}
