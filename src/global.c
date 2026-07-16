/* SPDX-License-Identifier: AGPL-3.0 */

#include "internal.h"

#if defined(_WIN32)
  #include <windows.h>
#elif defined(__GNUC__) || defined(__clang__)
  /* GCC/Clang built-in atomics */
#else
  #include <pthread.h>
#endif

/* -------------------------------------------------------------------------- */
/* Global init reference count                                                */
/* -------------------------------------------------------------------------- */

int netio_init_count = 0;

#if defined(_WIN32)

static LONG netio_atomic_inc(int *p)
{
    return InterlockedIncrement((LONG volatile *)p);
}

static LONG netio_atomic_dec(int *p)
{
    return InterlockedDecrement((LONG volatile *)p);
}

#elif defined(__GNUC__) || defined(__clang__)

static int netio_atomic_inc(int *p)
{
    return __sync_add_and_fetch(p, 1);
}

static int netio_atomic_dec(int *p)
{
    return __sync_sub_and_fetch(p, 1);
}

#else

static pthread_mutex_t netio_init_mutex = PTHREAD_MUTEX_INITIALIZER;

static int netio_atomic_inc(int *p)
{
    pthread_mutex_lock(&netio_init_mutex);
    int val = ++(*p);
    pthread_mutex_unlock(&netio_init_mutex);
    return val;
}

static int netio_atomic_dec(int *p)
{
    pthread_mutex_lock(&netio_init_mutex);
    int val = --(*p);
    pthread_mutex_unlock(&netio_init_mutex);
    return val;
}

#endif

/* -------------------------------------------------------------------------- */

netio_error_t netio_global_init(void)
{
    int count = netio_atomic_inc(&netio_init_count);
    if (count > 1)
    {
        return NETIO_OK;
    }
    CURLcode rc = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (rc != CURLE_OK)
    {
        netio_atomic_dec(&netio_init_count);
        return netio_error_from_curl(rc);
    }
    return NETIO_OK;
}

void netio_global_cleanup(void)
{
    int count = netio_atomic_dec(&netio_init_count);
    if (count == 0)
    {
        curl_global_cleanup();
    }
    if (count < 0)
    {
        netio_init_count = 0;
    }
}

const char *netio_version(void)
{
    return NETIO_VERSION_STRING;
}
