/* SPDX-License-Identifier: AGPL-3.0 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

extern int netio_init_count;

/* test_error.c */
void test_error_string_all(void **state);
void test_error_from_curl_map(void **state);

/* test_session.c */
void test_config_defaults(void **state);
void test_session_create_destroy(void **state);
void test_session_set_header(void **state);
void test_session_clear_headers(void **state);
void test_session_set_auth(void **state);
void test_session_set_timeout(void **state);
void test_session_set_proxy(void **state);
void test_session_set_ssl(void **state);

/* test_response.c */
void test_response_create_free(void **state);
void test_response_accessors(void **state);

/* test_request.c */
void test_request_get_ok(void **state);
void test_convenience_get_ok(void **state);

static int test_setup(void **state)
{
    (void)state;
    netio_init_count = 0;
    return netio_global_init() == NETIO_OK ? 0 : -1;
}

static int test_teardown(void **state)
{
    (void)state;
    netio_global_cleanup();
    return 0;
}

static void test_global_init_ok(void **state)
{
    (void)state;
    assert_int_equal(netio_init_count, 1);
}

static void test_global_init_refcount(void **state)
{
    (void)state;
    netio_error_t rc = netio_global_init();
    assert_int_equal(rc, NETIO_OK);
    assert_int_equal(netio_init_count, 2);
    netio_global_cleanup();
    assert_int_equal(netio_init_count, 1);
}

static void test_global_cleanup_underflow(void **state)
{
    (void)state;
    netio_global_cleanup();
    assert_int_equal(netio_init_count, 0);
    netio_global_cleanup();
    assert_int_equal(netio_init_count, 0);
}

static void test_version_string(void **state)
{
    (void)state;
    const char *ver = netio_version();
    assert_non_null(ver);
    assert_string_equal(ver, NETIO_VERSION_STRING);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        /* global */
        cmocka_unit_test_setup_teardown(test_global_init_ok, test_setup, test_teardown),
        cmocka_unit_test_setup_teardown(test_global_init_refcount, test_setup, test_teardown),
        cmocka_unit_test_setup_teardown(test_global_cleanup_underflow, test_setup, test_teardown),
        cmocka_unit_test(test_version_string),

        /* error */
        cmocka_unit_test(test_error_string_all),
        cmocka_unit_test(test_error_from_curl_map),

        /* session */
        cmocka_unit_test(test_config_defaults),
        cmocka_unit_test(test_session_create_destroy),
        cmocka_unit_test(test_session_set_header),
        cmocka_unit_test(test_session_clear_headers),
        cmocka_unit_test(test_session_set_auth),
        cmocka_unit_test(test_session_set_timeout),
        cmocka_unit_test(test_session_set_proxy),
        cmocka_unit_test(test_session_set_ssl),

        /* response */
        cmocka_unit_test(test_response_create_free),
        cmocka_unit_test(test_response_accessors),

        /* request (integration) */
        cmocka_unit_test_setup_teardown(test_request_get_ok, test_setup, test_teardown),
        cmocka_unit_test_setup_teardown(test_convenience_get_ok, test_setup, test_teardown),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
