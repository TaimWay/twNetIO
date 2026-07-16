/* SPDX-License-Identifier: AGPL-3.0 */

#include "internal.h"

/* -------------------------------------------------------------------------- */

void netio_log(const netio_session_t *s, netio_log_level_t level, const char *fmt, ...)
{
    if (!s)
    {
        return;
    }
    if (level > s->log_level)
    {
        return;
    }
    char buf[4096];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (len < 0)
    {
        return;
    }
    if ((size_t)len >= sizeof(buf))
    {
        len = (int)sizeof(buf) - 1;
    }
    buf[len] = '\0';

    if (s->log_callback)
    {
        s->log_callback(level, buf, s->log_callback_data);
    }
    else
    {
        const char *prefix = "";
        switch (level)
        {
        case NETIO_LOG_ERROR:   prefix = "[ERROR]   "; break;
        case NETIO_LOG_WARN:    prefix = "[WARN]    "; break;
        case NETIO_LOG_INFO:    prefix = "[INFO]    "; break;
        case NETIO_LOG_DEBUG:   prefix = "[DEBUG]   "; break;
        case NETIO_LOG_VERBOSE: prefix = "[VERBOSE] "; break;
        default: break;
        }
        fprintf(stderr, "%s%s\n", prefix, buf);
        fflush(stderr);
    }
}
