/* SPDX-License-Identifier: AGPL-3.0 */

#include "internal.h"
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Default config                                                             */
/* -------------------------------------------------------------------------- */

void netio_config_defaults(netio_session_config_t *config)
{
    if (!config)
    {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->ssl_verify       = true;
    config->retry_backoff_scale = 2;
}

/* -------------------------------------------------------------------------- */
/* Helpers: deep-copy string arrays                                           */
/* -------------------------------------------------------------------------- */

static char **netio_strarray_copy(char **src, int32_t count)
{
    if (!src || count <= 0)
    {
        return NULL;
    }
    char **dst = calloc((size_t)count, sizeof(char *));
    if (!dst)
    {
        return NULL;
    }
    for (int32_t i = 0; i < count; i++)
    {
        dst[i] = netio_strdup(src[i]);
        if (!dst[i])
        {
            for (int32_t j = 0; j < i; j++)
            {
                free(dst[j]);
            }
            free(dst);
            return NULL;
        }
    }
    return dst;
}

/* -------------------------------------------------------------------------- */
/* Session create / destroy                                                   */
/* -------------------------------------------------------------------------- */

netio_session_t *netio_session_create(const netio_session_config_t *config)
{
    netio_session_t *s = calloc(1, sizeof(*s));
    if (!s)
    {
        return NULL;
    }

    if (config)
    {
        s->config = *config;
    }
    else
    {
        netio_config_defaults(&s->config);
    }

    /* Deep-copy string fields from config so caller can free it */
    s->config.proxy_host     = netio_strdup(s->config.proxy_host);
    s->config.proxy_user     = netio_strdup(s->config.proxy_user);
    s->config.proxy_pass     = netio_strdup(s->config.proxy_pass);
    s->config.ca_cert_path   = netio_strdup(s->config.ca_cert_path);
    s->config.auth_user      = netio_strdup(s->config.auth_user);
    s->config.auth_pass      = netio_strdup(s->config.auth_pass);
    s->config.cookie_file    = netio_strdup(s->config.cookie_file);
    s->config.download_file  = netio_strdup(s->config.download_file);
    s->config.custom_headers = netio_strarray_copy(s->config.custom_headers, s->config.header_count);

    /* Quick-access log fields */
    s->log_level    = s->config.log_level;
    s->log_callback = s->config.log_callback;
    s->log_callback_data = s->config.log_callback_data;

    /* Create libcurl handle */
    s->curl = curl_easy_init();
    if (!s->curl)
    {
        netio_session_destroy(s);
        return NULL;
    }

    return s;
}

void netio_session_destroy(netio_session_t *session)
{
    if (!session)
    {
        return;
    }
    if (session->curl)
    {
        curl_easy_cleanup(session->curl);
        session->curl = NULL;
    }
    if (session->req_headers)
    {
        curl_slist_free_all(session->req_headers);
        session->req_headers = NULL;
    }
    free(session->config.proxy_host);
    free(session->config.proxy_user);
    free(session->config.proxy_pass);
    free(session->config.ca_cert_path);
    free(session->config.auth_user);
    free(session->config.auth_pass);
    free(session->config.cookie_file);
    free(session->config.download_file);
    if (session->config.custom_headers)
    {
        for (int32_t i = 0; i < session->config.header_count; i++)
        {
            free(session->config.custom_headers[i]);
        }
        free(session->config.custom_headers);
    }
    free(session);
}

/* -------------------------------------------------------------------------- */
/* Session setters                                                            */
/* -------------------------------------------------------------------------- */

netio_error_t netio_session_set_header(netio_session_t *s, const char *key, const char *value)
{
    if (!s || !key || !value)
    {
        return NETIO_E_INVALID_PARAM;
    }
    size_t key_len = strlen(key);
    size_t val_len = strlen(value);
    char *hdr = malloc(key_len + val_len + 3);
    if (!hdr)
    {
        return NETIO_E_MEMORY;
    }
    memcpy(hdr, key, key_len);
    hdr[key_len]     = ':';
    hdr[key_len + 1] = ' ';
    memcpy(hdr + key_len + 2, value, val_len + 1);

    struct curl_slist *entry = curl_slist_append(s->req_headers, hdr);
    free(hdr);
    if (!entry)
    {
        return NETIO_E_MEMORY;
    }
    s->req_headers = entry;
    return NETIO_OK;
}

netio_error_t netio_session_clear_headers(netio_session_t *s)
{
    if (!s)
    {
        return NETIO_E_INVALID_PARAM;
    }
    if (s->req_headers)
    {
        curl_slist_free_all(s->req_headers);
        s->req_headers = NULL;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_auth_basic(netio_session_t *s, const char *user, const char *pass)
{
    if (!s || !user || !pass)
    {
        return NETIO_E_INVALID_PARAM;
    }
    s->config.auth_type = NETIO_AUTH_BASIC;
    free(s->config.auth_user);
    free(s->config.auth_pass);
    s->config.auth_user = netio_strdup(user);
    s->config.auth_pass = netio_strdup(pass);
    if (!s->config.auth_user || !s->config.auth_pass)
    {
        return NETIO_E_MEMORY;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_auth_bearer(netio_session_t *s, const char *token)
{
    if (!s || !token)
    {
        return NETIO_E_INVALID_PARAM;
    }
    s->config.auth_type = NETIO_AUTH_BEARER;
    free(s->config.auth_user);
    free(s->config.auth_pass);
    s->config.auth_user = NULL;
    s->config.auth_pass = netio_strdup(token);
    if (!s->config.auth_pass)
    {
        return NETIO_E_MEMORY;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_auth_digest(netio_session_t *s, const char *user, const char *pass)
{
    if (!s || !user || !pass)
    {
        return NETIO_E_INVALID_PARAM;
    }
    s->config.auth_type = NETIO_AUTH_DIGEST;
    free(s->config.auth_user);
    free(s->config.auth_pass);
    s->config.auth_user = netio_strdup(user);
    s->config.auth_pass = netio_strdup(pass);
    if (!s->config.auth_user || !s->config.auth_pass)
    {
        return NETIO_E_MEMORY;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_timeout(netio_session_t *s, long conn, long trans)
{
    if (!s)
    {
        return NETIO_E_INVALID_PARAM;
    }
    s->config.connect_timeout  = conn;
    s->config.transfer_timeout = trans;
    return NETIO_OK;
}

netio_error_t netio_session_set_proxy(netio_session_t *s, netio_proxy_type_t type,
                                      const char *host, long port)
{
    if (!s)
    {
        return NETIO_E_INVALID_PARAM;
    }
    s->config.proxy_type = type;
    if (type == NETIO_PROXY_NONE)
    {
        free(s->config.proxy_host);
        s->config.proxy_host = NULL;
        s->config.proxy_port = 0;
        return NETIO_OK;
    }
    if (!host)
    {
        return NETIO_E_INVALID_PARAM;
    }
    free(s->config.proxy_host);
    s->config.proxy_host = netio_strdup(host);
    s->config.proxy_port = port;
    if (!s->config.proxy_host)
    {
        return NETIO_E_MEMORY;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_proxy_auth(netio_session_t *s, const char *user, const char *pass)
{
    if (!s || !user || !pass)
    {
        return NETIO_E_INVALID_PARAM;
    }
    free(s->config.proxy_user);
    free(s->config.proxy_pass);
    s->config.proxy_user = netio_strdup(user);
    s->config.proxy_pass = netio_strdup(pass);
    if (!s->config.proxy_user || !s->config.proxy_pass)
    {
        return NETIO_E_MEMORY;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_ssl_verify(netio_session_t *s, bool verify)
{
    if (!s)
    {
        return NETIO_E_INVALID_PARAM;
    }
    s->config.ssl_verify = verify;
    return NETIO_OK;
}

netio_error_t netio_session_set_ca_cert(netio_session_t *s, const char *path)
{
    if (!s)
    {
        return NETIO_E_INVALID_PARAM;
    }
    free(s->config.ca_cert_path);
    s->config.ca_cert_path = netio_strdup(path);
    if (path && !s->config.ca_cert_path)
    {
        return NETIO_E_MEMORY;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_cookie_file(netio_session_t *s, const char *path)
{
    if (!s)
    {
        return NETIO_E_INVALID_PARAM;
    }
    free(s->config.cookie_file);
    s->config.cookie_file = netio_strdup(path);
    if (path && !s->config.cookie_file)
    {
        return NETIO_E_MEMORY;
    }
    return NETIO_OK;
}

netio_error_t netio_session_set_log_level(netio_session_t *s, netio_log_level_t level)
{
    if (!s)
    {
        return NETIO_E_INVALID_PARAM;
    }
    s->config.log_level = level;
    s->log_level        = level;
    return NETIO_OK;
}

/* -------------------------------------------------------------------------- */
/* Apply configuration to libcurl handle                                      */
/* -------------------------------------------------------------------------- */

void netio_session_apply_curl_opts(netio_session_t *s)
{
    CURL *c = s->curl;

    curl_easy_reset(c);

    /* Timeouts */
    if (s->config.connect_timeout > 0)
    {
        curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, s->config.connect_timeout);
    }
    if (s->config.transfer_timeout > 0)
    {
        curl_easy_setopt(c, CURLOPT_TIMEOUT, s->config.transfer_timeout);
    }

    /* SSL */
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, s->config.ssl_verify ? 1L : 0L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, s->config.ssl_verify ? 2L : 0L);
    if (s->config.ca_cert_path)
    {
        curl_easy_setopt(c, CURLOPT_CAINFO, s->config.ca_cert_path);
    }

    /* Follow redirects */
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);

    /* Verbose mode for debug */
    if (s->log_level >= NETIO_LOG_VERBOSE)
    {
        curl_easy_setopt(c, CURLOPT_VERBOSE, 1L);
    }
}

void netio_session_apply_auth(netio_session_t *s)
{
    CURL *c = s->curl;

    switch (s->config.auth_type)
    {
    case NETIO_AUTH_BASIC:
        curl_easy_setopt(c, CURLOPT_HTTPAUTH, CURLAUTH_BASIC);
        if (s->config.auth_user && s->config.auth_pass)
        {
            curl_easy_setopt(c, CURLOPT_USERNAME, s->config.auth_user);
            curl_easy_setopt(c, CURLOPT_PASSWORD, s->config.auth_pass);
        }
        break;
    case NETIO_AUTH_BEARER:
        if (s->config.auth_pass)
        {
            char bearer[8192];
            snprintf(bearer, sizeof(bearer), "Authorization: Bearer %s", s->config.auth_pass);
            struct curl_slist *entry = curl_slist_append(s->req_headers, bearer);
            if (entry)
            {
                s->req_headers = entry;
            }
        }
        break;
    case NETIO_AUTH_DIGEST:
        curl_easy_setopt(c, CURLOPT_HTTPAUTH, CURLAUTH_DIGEST);
        if (s->config.auth_user && s->config.auth_pass)
        {
            curl_easy_setopt(c, CURLOPT_USERNAME, s->config.auth_user);
            curl_easy_setopt(c, CURLOPT_PASSWORD, s->config.auth_pass);
        }
        break;
    default:
        break;
    }
}

void netio_session_apply_headers(netio_session_t *s)
{
    CURL *c = s->curl;
    if (s->req_headers)
    {
        curl_easy_setopt(c, CURLOPT_HTTPHEADER, s->req_headers);
    }
}

void netio_session_apply_proxy(netio_session_t *s)
{
    CURL *c = s->curl;
    if (s->config.proxy_type == NETIO_PROXY_NONE || !s->config.proxy_host)
    {
        return;
    }

    char proxy_url[2048];
    const char *scheme = "";
    long default_port = 0;

    switch (s->config.proxy_type)
    {
    case NETIO_PROXY_HTTP:   scheme = "http";   default_port = 1080; break;
    case NETIO_PROXY_HTTPS:  scheme = "https";  default_port = 443;  break;
    case NETIO_PROXY_SOCKS5: scheme = "socks5"; default_port = 1080; break;
    default: return;
    }

    long port = s->config.proxy_port > 0 ? s->config.proxy_port : default_port;
    if (s->config.proxy_user && s->config.proxy_pass)
    {
        snprintf(proxy_url, sizeof(proxy_url), "%s://%s:%s@%s:%ld",
                 scheme, s->config.proxy_user, s->config.proxy_pass,
                 s->config.proxy_host, port);
    }
    else
    {
        snprintf(proxy_url, sizeof(proxy_url), "%s://%s:%ld",
                 scheme, s->config.proxy_host, port);
    }
    curl_easy_setopt(c, CURLOPT_PROXY, proxy_url);
}
