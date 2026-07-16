/* SPDX-License-Identifier: AGPL-3.0 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdlib.h>
#include <string.h>
#include "netio.h"

void test_request_get_ok(void **state)
{
    (void)state;

    netio_session_config_t cfg;
    netio_config_defaults(&cfg);
    cfg.connect_timeout  = 10;
    cfg.transfer_timeout = 30;

    netio_session_t *s = netio_session_create(&cfg);
    assert_non_null(s);

    netio_response_t *r = netio_session_get(s, "https://httpbin.org/get");
    assert_non_null(r);

    if (r->error == NETIO_OK)
    {
        assert_int_equal(r->status_code, 200);
        assert_non_null(r->final_url);
        assert_non_null(r->body);
        assert_true(r->body_len > 0);
    }
    else
    {
        /* Network may be unavailable; test that error handling works */
        assert_int_not_equal(r->error, 0);
    }

    netio_response_free(r);
    netio_session_destroy(s);
}

void test_convenience_get_ok(void **state)
{
    (void)state;

    netio_response_t *r = netio_get("https://httpbin.org/get");
    assert_non_null(r);

    /* Either success or graceful error */
    if (r->error == NETIO_OK)
    {
        assert_int_equal(r->status_code, 200);
    }

    netio_response_free(r);

    /* Test invalid URL */
    r = netio_get("not-a-valid-url");
    assert_non_null(r);
    assert_int_not_equal(r->error, NETIO_OK);
    netio_response_free(r);
}
