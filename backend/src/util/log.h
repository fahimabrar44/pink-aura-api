#ifndef CROSSCART_UTIL_LOG_H
#define CROSSCART_UTIL_LOG_H

#if defined(__GNUC__) || defined(__clang__)
#define CC_LOG_PRINTF_FORMAT(fmt_index, first_arg) \
    __attribute__((format(printf, fmt_index, first_arg)))
#else
#define CC_LOG_PRINTF_FORMAT(fmt_index, first_arg)
#endif

/* Structured single-line JSON logs to stdout, safe for concurrent use. */
void cc_log_info(const char *fmt, ...) CC_LOG_PRINTF_FORMAT(1, 2);
void cc_log_warn(const char *fmt, ...) CC_LOG_PRINTF_FORMAT(1, 2);
void cc_log_error(const char *fmt, ...) CC_LOG_PRINTF_FORMAT(1, 2);

#endif /* CROSSCART_UTIL_LOG_H */

