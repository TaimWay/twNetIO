/* SPDX-License-Identifier: AGPL-3.0 */

/**
 * @example ssl_config.c
 * @brief Configure custom SSL certificate verification and a CA bundle.
 *
 * Demonstrates how to disable SSL verification (for testing only) and
 * how to set a custom CA certificate path.
 *
 * Build:
 *   gcc -I../include -o ssl_config ssl_config.c ../src/*.c -lcurl
 *
 * Expected output:
 *   [Test 1] SSL verify disabled -> Status: 200
 *   [Test 2] SSL verify enabled  -> Status: 200 (or error if no CA)
 */

#include <stdio.h>
#include <stdlib.h>
#include "../include/netio.h"

static void test_with_ssl(netio_session_config_t *cfg, const char *desc)
{
    netio_session_t *s = netio_session_create(cfg);
    if (!s)
    {
        fprintf(stderr, "%s: session creation failed\n", desc);
        return;
    }

    netio_response_t *r = netio_session_get(s, "https://httpbin.org/get");
    if (r)
    {
        printf("%s -> Status: %d", desc, r->status_code);
        if (r->error != NETIO_OK)
        {
            printf(", error: %s", netio_error_string(r->error));
        }
        printf("\n");
        netio_response_free(r);
    }
    netio_session_destroy(s);
}

int main(void)
{
    netio_global_init();

    /* Test 1: Skip SSL verification (for testing only) */
    netio_session_config_t cfg1;
    netio_config_defaults(&cfg1);
    cfg1.ssl_verify = false;
    test_with_ssl(&cfg1, "[Test 1] SSL verify disabled");

    /* Test 2: Standard SSL verification */
    netio_session_config_t cfg2;
    netio_config_defaults(&cfg2);
    test_with_ssl(&cfg2, "[Test 2] SSL verify enabled ");

    /* Test 3: Custom CA bundle (uncomment and set a real path) */
    /*
    netio_session_config_t cfg3;
    netio_config_defaults(&cfg3);
    cfg3.ca_cert_path = "/etc/ssl/certs/ca-certificates.crt";
    test_with_ssl(&cfg3, "[Test 3] Custom CA bundle   ");
    */

    netio_global_cleanup();
    return 0;
}
