/* SPDX-License-Identifier: AGPL-3.0 */

#include "internal.h"
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Response internal init                                                     */
/* -------------------------------------------------------------------------- */

netio_error_t netio_response_internal_init(netio_response_t *r)
{
    if (!r)
    {
        return NETIO_E_INVALID_PARAM;
    }
    struct netio_response_internal *ri = calloc(1, sizeof(*ri));
    if (!ri)
    {
        return NETIO_E_MEMORY;
    }
    ri->resp_headers.capacity = 32;
    ri->resp_headers.entries  = calloc((size_t)ri->resp_headers.capacity,
                                       sizeof(struct netio_header_entry));
    if (!ri->resp_headers.entries)
    {
        free(ri);
        return NETIO_E_MEMORY;
    }
    r->internal = ri;
    return NETIO_OK;
}

void netio_response_internal_free(netio_response_t *r)
{
    if (!r || !r->internal)
    {
        return;
    }
    struct netio_response_internal *ri = (struct netio_response_internal *)r->internal;
    for (int32_t i = 0; i < ri->resp_headers.count; i++)
    {
        free(ri->resp_headers.entries[i].name);
        free(ri->resp_headers.entries[i].value);
    }
    free(ri->resp_headers.entries);
    free(ri);
    r->internal = NULL;
}

/* -------------------------------------------------------------------------- */
/* Add a raw response header line                                             */
/* -------------------------------------------------------------------------- */

void netio_response_add_header(netio_response_t *r, const char *line, size_t len)
{
    if (!r || !line || len == 0)
    {
        return;
    }
    struct netio_response_internal *ri = (struct netio_response_internal *)r->internal;
    if (!ri)
    {
        return;
    }

    /* Skip empty lines and HTTP/x.x status lines */
    if (len >= 4 && memcmp(line, "HTTP/", 5) == 0)
    {
        return;
    }

    /* Parse "Key: Value" */
    const char *sep = memchr(line, ':', len);
    if (!sep)
    {
        return;
    }
    size_t name_len = (size_t)(sep - line);
    size_t val_start = name_len + 1;
    while (val_start < len && line[val_start] == ' ')
    {
        val_start++;
    }
    size_t val_len = len - val_start;
    /* Trim trailing \r\n */
    while (val_len > 0 && (line[val_start + val_len - 1] == '\r' ||
                           line[val_start + val_len - 1] == '\n'))
    {
        val_len--;
    }

    /* Ensure capacity */
    if (ri->resp_headers.count >= ri->resp_headers.capacity)
    {
        int32_t new_cap = ri->resp_headers.capacity * 2;
        struct netio_header_entry *new_entries = realloc(ri->resp_headers.entries,
            (size_t)new_cap * sizeof(struct netio_header_entry));
        if (!new_entries)
        {
            return;
        }
        ri->resp_headers.entries  = new_entries;
        ri->resp_headers.capacity = new_cap;
    }

    struct netio_header_entry *entry = &ri->resp_headers.entries[ri->resp_headers.count];
    entry->name  = malloc(name_len + 1);
    entry->value = malloc(val_len + 1);
    if (!entry->name || !entry->value)
    {
        free(entry->name);
        free(entry->value);
        entry->name  = NULL;
        entry->value = NULL;
        return;
    }
    memcpy(entry->name, line, name_len);
    entry->name[name_len] = '\0';
    memcpy(entry->value, line + val_start, val_len);
    entry->value[val_len] = '\0';

    /* Save Content-Type for quick access */
    if (name_len == 12 && memcmp(line, "Content-Type", 12) == 0)
    {
        free(r->content_type);
        r->content_type = malloc(val_len + 1);
        if (r->content_type)
        {
            memcpy(r->content_type, line + val_start, val_len);
            r->content_type[val_len] = '\0';
        }
    }

    ri->resp_headers.count++;
}

/* -------------------------------------------------------------------------- */
/* Response lifecycle                                                         */
/* -------------------------------------------------------------------------- */

void netio_response_free(netio_response_t *r)
{
    if (!r)
    {
        return;
    }
    netio_response_internal_free(r);
    free(r->final_url);
    free(r->content_type);
    free(r->body);
    free(r->file_path);
    free(r);
}

const char *netio_response_body(const netio_response_t *r)
{
    if (!r || !r->body)
    {
        return NULL;
    }
    return (const char *)r->body;
}

const unsigned char *netio_response_data(const netio_response_t *r)
{
    if (!r)
    {
        return NULL;
    }
    return r->body;
}

size_t netio_response_body_len(const netio_response_t *r)
{
    if (!r)
    {
        return 0;
    }
    return r->body_len;
}

const char *netio_response_header(const netio_response_t *r, const char *key)
{
    if (!r || !key || !r->internal)
    {
        return NULL;
    }
    struct netio_response_internal *ri = (struct netio_response_internal *)r->internal;
    for (int32_t i = 0; i < ri->resp_headers.count; i++)
    {
        if (netio_strcasecmp(ri->resp_headers.entries[i].name, key) == 0)
        {
            return ri->resp_headers.entries[i].value;
        }
    }
    return NULL;
}

int32_t netio_response_status_code(const netio_response_t *r)
{
    if (!r)
    {
        return 0;
    }
    return r->status_code;
}
