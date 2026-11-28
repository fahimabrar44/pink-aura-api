#ifndef CROSSCART_UTIL_LOG_H
#define CROSSCART_UTIL_LOG_H

/* Structured single-line JSON logs to stdout, safe for concurrent use. */
void cc_log_info(const char *fmt, ...);
void cc_log_warn(const char *fmt, ...);
void cc_log_error(const char *fmt, ...);

#endif /* CROSSCART_UTIL_LOG_H */
