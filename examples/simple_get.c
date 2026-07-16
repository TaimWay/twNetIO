/* SPDX-License-Identifier: AGPL-3.0 */

/**
 * @example simple_get.c
 * @brief Minimal GET request using the netio convenience API.
 *
 * This is the simplest possible example: initialise the library, perform
 * a one-shot GET request, print the response, and shut down.
 *
 * Build:
 *   gcc -I../include -o simple_get simple_get.c ../src/*.c -lcurl
 *
 * Expected output:
 *   Status: 200
 *   Body length: <N> bytes
 *   <first 500 chars of response>
 */

#include <stdio.h>
#include <stdlib.h>
#include "../include/netio.h"

int main(void)
{
    netio_global_init();

    netio_response_t *r = netio_get("https://httpbin.org/get");
    if (!r)
    {
        fprintf(stderr, "Request failed: out of memory\n");
        netio_global_cleanup();
        return 1;
    }

    if (r->error != NETIO_OK)
    {
        fprintf(stderr, "Request failed: %s\n", netio_error_string(r->error));
    }
    else
    {
        printf("Status: %d\n", r->status_code);
        printf("Body length: %zu bytes\n", r->body_len);
        printf("---\n");
        const char *body = netio_response_body(r);
        if (body)
        {
            printf("%.500s\n", body);
        }
    }

    netio_response_free(r);
    netio_global_cleanup();
    return 0;
}
