#ifndef CROSSCART_CONFIG_H
#define CROSSCART_CONFIG_H

typedef struct cc_config {
    char environment[32];
    char bind_addr[64];
    int port;
    int num_threads;
    char database_url[1024];
    char cors_origins[512];
    char jwt_secret[512];
    int access_token_ttl_seconds;
    int refresh_token_ttl_seconds;
    int cookie_secure;
    char smtp_url[512];
    char smtp_username[256];
    char smtp_password[256];
    char mail_from[256];
} cc_config;

/*
 * Load configuration from environment variables.
 * Returns 0 on success, -1 when a value is invalid (the process should exit).
 */
int cc_config_load(cc_config *config);

#endif /* CROSSCART_CONFIG_H */
