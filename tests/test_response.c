/* SPDX-License-Identifier: AGPL-3.0 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdlib.h>
#include <string.h>
#include "netio.h"

void test_response_create_free(void **state)
{
    (void)state;

    netio_response_t *r = calloc(1, sizeof(*r));
    assert_non_null(r);
    r->status_code = 200;
    r->error = NETIO_OK;

    assert_int_equal(netio_response_status_code(r), 200);

    netio_response_free(r);
    netio_response_free(NULL); /* safe */
}

void test_response_accessors(void **state)
{
    (void)state;

    netio_response_t *r = calloc(1, sizeof(*r));
    assert_non_null(r);

    r->body = malloc(5);
    memcpy(r->body, "test", 5);
    r->body_len = 4;

    assert_string_equal(netio_response_body(r), "test");
    assert_non_null(netio_response_data(r));
    assert_int_equal(netio_response_body_len(r), 4);

    assert_int_equal(netio_response_status_code(NULL), 0);
    assert_null(netio_response_body(NULL));
    assert_null(netio_response_data(NULL));
    assert_int_equal(netio_response_body_len(NULL), 0);

    netio_response_free(r);
}
