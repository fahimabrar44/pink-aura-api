#include "util/log.h"

#include "util/strings.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
static SRWLOCK g_log_lock = SRWLOCK_INIT;
#define log_lock() AcquireSRWLockExclusive(&g_log_lock)
#define log_unlock() ReleaseSRWLockExclusive(&g_log_lock)
#else
#include <pthread.h>
static pthread_mutex_t g_log_lock = PTHREAD_MUTEX_INITIALIZER;
#define log_lock() pthread_mutex_lock(&g_log_lock)
#define log_unlock() pthread_mutex_unlock(&g_log_lock)
#endif

static void log_line(const char *level, const char *fmt, va_list args)
    CC_LOG_PRINTF_FORMAT(2, 0);

static void log_line(const char *level, const char *fmt, va_list args)
{
    char message[1024];
    char escaped[2048];
    char timestamp[32];

    (void)vsnprintf(message, sizeof message, fmt, args);

    if (cc_json_escape(message, escaped, sizeof escaped) != 0) {
        (void)cc_strlcpy(escaped, "(log message too long)", sizeof escaped);
    }

    const time_t now = time(NULL);
    struct tm utc_time;

#ifdef _WIN32
    const int time_ok = gmtime_s(&utc_time, &now) == 0;
#else
    const int time_ok = gmtime_r(&now, &utc_time) != NULL;
#endif

    if (!time_ok
        || strftime(timestamp, sizeof timestamp, "%Y-%m-%dT%H:%M:%SZ", &utc_time) == 0) {
        (void)cc_strlcpy(timestamp, "1970-01-01T00:00:00Z", sizeof timestamp);
    }

    log_lock();
    (void)fprintf(
        stdout,
        "{\"ts\":\"%s\",\"level\":\"%s\",\"msg\":\"%s\"}\n",
        timestamp,
        level,
        escaped
    );
    (void)fflush(stdout);
    log_unlock();
}

void cc_log_info(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    log_line("info", fmt, args);
    va_end(args);
}

void cc_log_warn(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    log_line("warn", fmt, args);
    va_end(args);
}

void cc_log_error(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    log_line("error", fmt, args);
    va_end(args);
}
