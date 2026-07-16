/* SPDX-License-Identifier: AGPL-3.0 */

/**
 * @example session_post.c
 * @brief POST JSON data using a configured session.
 *
 * Demonstrates creating a persistent session with custom headers,
 * a timeout, and sending a JSON POST request.
 *
 * Build:
 *   gcc -I../include -o session_post session_post.c ../src/*.c -lcurl
 *
 * Expected output:
 *   Status: 200
 *   Final URL: https://httpbin.org/post
 *   Source IP: <your ip>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/netio.h"

int main(void)
{
    netio_global_init();

    netio_session_config_t cfg;
    netio_config_defaults(&cfg);

    cfg.connect_timeout  = 10;
    cfg.transfer_timeout = 30;

    netio_session_t *s = netio_session_create(&cfg);
    if (!s)
    {
        fprintf(stderr, "Failed to create session\n");
        netio_global_cleanup();
        return 1;
    }

    netio_session_set_header(s, "Content-Type", "application/json");
    netio_session_set_header(s, "Accept", "application/json");

    const char *json = "{\"name\":\"twNetIO\",\"version\":\"0.1.0\"}";
    netio_response_t *r = netio_session_post(
        s, "https://httpbin.org/post",
        (const unsigned char *)json, strlen(json));

    if (r && r->error == NETIO_OK)
    {
        printf("Status: %d\n", r->status_code);
        if (r->final_url)
        {
            printf("Final URL: %s\n", r->final_url);
        }
        if (r->content_type)
        {
            printf("Content-Type: %s\n", r->content_type);
        }
        const char *body = netio_response_body(r);
        if (body)
        {
            printf("---\n%.1000s\n", body);
        }
    }
    else if (r)
    {
        fprintf(stderr, "Error: %s (status=%d)\n",
                netio_error_string(r->error), r->status_code);
    }

    netio_response_free(r);
    netio_session_destroy(s);
    netio_global_cleanup();
    return 0;
}
