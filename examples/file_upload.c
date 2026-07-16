/* SPDX-License-Identifier: AGPL-3.0 */

/**
 * @example file_upload.c
 * @brief Upload a file via HTTP PUT using upload_is_file.
 *
 * Build:
 *   gcc -I../include -o file_upload file_upload.c ../src/*.c -lcurl
 *
 * Usage:
 *   ./file_upload <local_file_path> <upload_url>
 *
 * Expected output:
 *   Uploading local_file_path -> upload_url
 *   Status: 200 (or 201)
 */

#include <stdio.h>
#include <stdlib.h>
#include "../include/netio.h"

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "Usage: %s <file_path> <url>\n", argv[0]);
        return 1;
    }

    netio_global_init();

    netio_session_config_t cfg;
    netio_config_defaults(&cfg);
    cfg.upload_is_file = true;

    netio_session_t *s = netio_session_create(&cfg);
    if (!s)
    {
        fprintf(stderr, "Failed to create session\n");
        netio_global_cleanup();
        return 1;
    }

    printf("Uploading %s -> %s\n", argv[1], argv[2]);

    netio_response_t *r = netio_session_put(
        s, argv[2],
        (const unsigned char *)argv[1], (size_t)-1);

    if (r && r->error == NETIO_OK)
    {
        printf("Status: %d\n", r->status_code);
        const char *body = netio_response_body(r);
        if (body)
        {
            printf("%s\n", body);
        }
    }
    else if (r)
    {
        fprintf(stderr, "Error: %s\n", netio_error_string(r->error));
    }

    netio_response_free(r);
    netio_session_destroy(s);
    netio_global_cleanup();
    return 0;
}
