/* SPDX-License-Identifier: AGPL-3.0 */

#include "internal.h"
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Write callback adapter (passed to CURLOPT_WRITEFUNCTION)                   */
/* -------------------------------------------------------------------------- */

size_t netio_write_callback_adapter(void *data, size_t size, size_t nmemb, void *userdata)
{
    struct netio_write_ctx *ctx = (struct netio_write_ctx *)userdata;
    size_t total = size * nmemb;
    if (total == 0)
    {
        return 0;
    }

    if (ctx->user_cb)
    {
        return ctx->user_cb(data, size, nmemb, ctx->user_data);
    }

    if (ctx->file)
    {
        size_t written = fwrite(data, 1, total, ctx->file);
        if (written != total)
        {
            return 0;
        }
        return written;
    }

    /* Buffer into response->body */
    size_t new_len = ctx->body_len + total;
    if (new_len > ctx->body_cap)
    {
        size_t new_cap = ctx->body_cap ? ctx->body_cap * 2 : total;
        while (new_cap < new_len)
        {
            new_cap *= 2;
        }
        unsigned char *new_buf = realloc(ctx->body_buf, new_cap);
        if (!new_buf)
        {
            return 0;
        }
        ctx->body_buf = new_buf;
        ctx->body_cap = new_cap;
    }
    memcpy(ctx->body_buf + ctx->body_len, data, total);
    ctx->body_len = new_len;
    return total;
}

/* -------------------------------------------------------------------------- */
/* Header callback adapter (passed to CURLOPT_HEADERFUNCTION)                 */
/* -------------------------------------------------------------------------- */

size_t netio_header_callback_adapter(void *data, size_t size, size_t nmemb, void *userdata)
{
    struct netio_write_ctx *ctx = (struct netio_write_ctx *)userdata;
    size_t total = size * nmemb;
    if (ctx->response)
    {
        netio_response_add_header(ctx->response, (const char *)data, total);
    }
    return total;
}

/* -------------------------------------------------------------------------- */
/* Write context helpers                                                      */
/* -------------------------------------------------------------------------- */

struct netio_write_ctx *netio_write_ctx_create(netio_session_t *s, netio_response_t *r)
{
    struct netio_write_ctx *ctx = calloc(1, sizeof(*ctx));
    if (!ctx)
    {
        return NULL;
    }
    ctx->session  = s;
    ctx->response = r;
    ctx->user_cb  = s->config.write_callback;
    ctx->user_data = s->config.write_callback_data;

    if (s->config.download_file && !ctx->user_cb)
    {
        ctx->file = fopen(s->config.download_file, "wb");
        if (!ctx->file)
        {
            free(ctx);
            return NULL;
        }
        r->file_path = netio_strdup(s->config.download_file);
    }
    return ctx;
}

void netio_write_ctx_destroy(struct netio_write_ctx *ctx)
{
    if (!ctx)
    {
        return;
    }
    if (ctx->file)
    {
        fclose(ctx->file);
    }
    if (ctx->body_buf && ctx->response)
    {
        ctx->response->body     = ctx->body_buf;
        ctx->response->body_len = ctx->body_len;
    }
    free(ctx);
}

/* -------------------------------------------------------------------------- */
/* Core request execution                                                     */
/* -------------------------------------------------------------------------- */

static bool netio_status_retryable(int32_t code, const netio_session_config_t *cfg)
{
    if (cfg->retry_status_count <= 0)
    {
        return false;
    }
    for (int32_t i = 0; i < cfg->retry_status_count; i++)
    {
        if (cfg->retry_status_codes[i] == code)
        {
            return true;
        }
    }
    return false;
}

netio_response_t *netio_request_execute(netio_session_t *s, const char *url,
                                        const unsigned char *body, size_t body_len,
                                        const char *method)
{
    if (!s || !url)
    {
        netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
        if (err_resp)
        {
            err_resp->error = NETIO_E_INVALID_PARAM;
        }
        return err_resp;
    }

    netio_response_t *r = calloc(1, sizeof(*r));
    if (!r)
    {
        return NULL;
    }
    r->error = NETIO_OK;

    if (netio_response_internal_init(r) != NETIO_OK)
    {
        netio_response_free(r);
        return NULL;
    }

    int32_t retry_count  = 0;
    int32_t backoff_ms   = s->config.retry_backoff_ms;
    int32_t backoff_scale = s->config.retry_backoff_scale;
    if (backoff_scale < 1)
    {
        backoff_scale = 2;
    }

    while (1)
    {
        netio_session_apply_curl_opts(s);
        netio_session_apply_proxy(s);
        netio_session_apply_auth(s);
        netio_session_apply_headers(s);

        CURL *c = s->curl;

        curl_easy_setopt(c, CURLOPT_URL, url);

        if (strcmp(method, "GET") == 0)
        {
            curl_easy_setopt(c, CURLOPT_HTTPGET, 1L);
        }
        else if (strcmp(method, "HEAD") == 0)
        {
            curl_easy_setopt(c, CURLOPT_NOBODY, 1L);
        }
        else if (strcmp(method, "POST") == 0)
        {
            curl_easy_setopt(c, CURLOPT_POST, 1L);
        }
        else if (strcmp(method, "PUT") == 0)
        {
            /* CURLOPT_UPLOAD in combination with CURLOPT_READFUNCTION */
            curl_easy_setopt(c, CURLOPT_UPLOAD, 1L);
        }
        else if (strcmp(method, "DELETE") == 0)
        {
            curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, "DELETE");
        }

        /* Request body for POST/PUT */
        if (body && body_len > 0 &&
            (strcmp(method, "POST") == 0 || strcmp(method, "PUT") == 0))
        {
            curl_easy_setopt(c, CURLOPT_POSTFIELDS, body);
            curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body_len);
        }

        /* Cookie engine */
        if (s->config.cookie_file)
        {
            curl_easy_setopt(c, CURLOPT_COOKIEFILE, s->config.cookie_file);
            curl_easy_setopt(c, CURLOPT_COOKIEJAR, s->config.cookie_file);
        }

        /* Set up write context and callbacks */
        struct netio_write_ctx *ctx = netio_write_ctx_create(s, r);
        if (!ctx)
        {
            r->error = NETIO_E_FILE_IO;
            return r;
        }

        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, netio_write_callback_adapter);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, ctx);
        curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, netio_header_callback_adapter);
        curl_easy_setopt(c, CURLOPT_HEADERDATA, ctx);

        /* Execute */
        CURLcode rc = curl_easy_perform(c);

        if (rc == CURLE_OK)
        {
            long http_code = 0;
            curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http_code);
            r->status_code = (int32_t)http_code;

            char *eff_url = NULL;
            curl_easy_getinfo(c, CURLINFO_EFFECTIVE_URL, &eff_url);
            if (eff_url)
            {
                r->final_url = netio_strdup(eff_url);
            }

            netio_log(s, NETIO_LOG_INFO, "%s %s -> %ld", method, url, http_code);

            netio_write_ctx_destroy(ctx);

            if (http_code >= 400)
            {
                r->error = NETIO_E_HTTP_ERROR;
            }

            /* Retry check */
            if (http_code >= 400 && netio_status_retryable((int32_t)http_code, &s->config))
            {
                if (retry_count < s->config.max_retries)
                {
                    netio_log(s, NETIO_LOG_WARN,
                              "Retrying %s %s (attempt %d/%d, status %ld)",
                              method, url, retry_count + 1, s->config.max_retries, http_code);
                    /* Free previous body data for retry */
                    free(r->body);
                    r->body = NULL;
                    r->body_len = 0;
                    free(r->final_url);
                    r->final_url = NULL;
                    free(r->content_type);
                    r->content_type = NULL;
                    netio_response_internal_free(r);
                    netio_response_internal_init(r);

                    /* Backoff */
                    if (backoff_ms > 0)
                    {
                        netio_sleep_ms(backoff_ms);
                        if (backoff_scale > 1)
                        {
                            backoff_ms *= backoff_scale;
                        }
                    }
                    retry_count++;
                    continue;
                }
                else
                {
                    r->error = NETIO_E_RETRY_EXHAUST;
                }
            }
            return r;
        }
        else
        {
            r->error = netio_error_from_curl(rc);
            netio_write_ctx_destroy(ctx);

            if (s->config.max_retries > 0 && retry_count < s->config.max_retries)
            {
                netio_log(s, NETIO_LOG_WARN,
                          "Retrying %s %s (attempt %d/%d, curl=%d)",
                          method, url, retry_count + 1, s->config.max_retries, rc);

                free(r->body);
                r->body = NULL;
                r->body_len = 0;
                free(r->final_url);
                r->final_url = NULL;
                free(r->content_type);
                r->content_type = NULL;
                netio_response_internal_free(r);
                netio_response_internal_init(r);

                if (backoff_ms > 0)
                {
                    netio_sleep_ms(backoff_ms);
                    if (backoff_scale > 1)
                    {
                        backoff_ms *= backoff_scale;
                    }
                }
                retry_count++;
                continue;
            }
            return r;
        }
    }
}

/* -------------------------------------------------------------------------- */
/* HTTP request functions                                                     */
/* -------------------------------------------------------------------------- */

netio_response_t *netio_session_get(netio_session_t *s, const char *url)
{
    return netio_request_execute(s, url, NULL, 0, "GET");
}

netio_response_t *netio_session_post(netio_session_t *s, const char *url,
                                     const unsigned char *body, size_t body_len)
{
    FILE *file = NULL;
    unsigned char *file_data = NULL;
    size_t file_len = 0;

    if (s->config.upload_is_file && body && body_len == (size_t)-1)
    {
        file = fopen((const char *)body, "rb");
        if (!file)
        {
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_FILE_IO;
            }
            return err_resp;
        }
        fseek(file, 0, SEEK_END);
        long flen = ftell(file);
        if (flen < 0)
        {
            fclose(file);
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_FILE_IO;
            }
            return err_resp;
        }
        file_len = (size_t)flen;
        fseek(file, 0, SEEK_SET);
        file_data = malloc(file_len);
        if (!file_data)
        {
            fclose(file);
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_MEMORY;
            }
            return err_resp;
        }
        if (fread(file_data, 1, file_len, file) != file_len)
        {
            free(file_data);
            fclose(file);
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_FILE_IO;
            }
            return err_resp;
        }
        fclose(file);
        body     = file_data;
        body_len = file_len;
    }

    netio_response_t *r = netio_request_execute(s, url, body, body_len, "POST");
    free(file_data);
    return r;
}

netio_response_t *netio_session_put(netio_session_t *s, const char *url,
                                    const unsigned char *body, size_t body_len)
{
    FILE *file = NULL;
    unsigned char *file_data = NULL;
    size_t file_len = 0;

    if (s->config.upload_is_file && body && body_len == (size_t)-1)
    {
        file = fopen((const char *)body, "rb");
        if (!file)
        {
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_FILE_IO;
            }
            return err_resp;
        }
        fseek(file, 0, SEEK_END);
        long flen = ftell(file);
        if (flen < 0)
        {
            fclose(file);
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_FILE_IO;
            }
            return err_resp;
        }
        file_len = (size_t)flen;
        fseek(file, 0, SEEK_SET);
        file_data = malloc(file_len);
        if (!file_data)
        {
            fclose(file);
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_MEMORY;
            }
            return err_resp;
        }
        if (fread(file_data, 1, file_len, file) != file_len)
        {
            free(file_data);
            fclose(file);
            netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
            if (err_resp)
            {
                err_resp->error = NETIO_E_FILE_IO;
            }
            return err_resp;
        }
        fclose(file);
        body     = file_data;
        body_len = file_len;
    }

    netio_response_t *r = netio_request_execute(s, url, body, body_len, "PUT");
    free(file_data);
    return r;
}

netio_response_t *netio_session_delete(netio_session_t *s, const char *url)
{
    return netio_request_execute(s, url, NULL, 0, "DELETE");
}

netio_response_t *netio_session_head(netio_session_t *s, const char *url)
{
    return netio_request_execute(s, url, NULL, 0, "HEAD");
}

/* -------------------------------------------------------------------------- */
/* Convenience functions                                                      */
/* -------------------------------------------------------------------------- */

static netio_response_t *netio_convenience_request(const char *method, const char *url,
                                                   const unsigned char *body, size_t body_len)
{
    netio_session_config_t cfg;
    netio_config_defaults(&cfg);

    netio_session_t *s = netio_session_create(&cfg);
    if (!s)
    {
        netio_response_t *err_resp = calloc(1, sizeof(*err_resp));
        if (err_resp)
        {
            err_resp->error = NETIO_E_SESSION;
        }
        return err_resp;
    }

    netio_response_t *r = netio_request_execute(s, url, body, body_len, method);
    netio_session_destroy(s);
    return r;
}

netio_response_t *netio_get(const char *url)
{
    return netio_convenience_request("GET", url, NULL, 0);
}

netio_response_t *netio_post(const char *url, const unsigned char *body, size_t body_len)
{
    return netio_convenience_request("POST", url, body, body_len);
}

netio_response_t *netio_put(const char *url, const unsigned char *body, size_t body_len)
{
    return netio_convenience_request("PUT", url, body, body_len);
}

netio_response_t *netio_delete(const char *url)
{
    return netio_convenience_request("DELETE", url, NULL, 0);
}

netio_response_t *netio_head(const char *url)
{
    return netio_convenience_request("HEAD", url, NULL, 0);
}
