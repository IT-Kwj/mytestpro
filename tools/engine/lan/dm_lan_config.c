#include "dm_lan_config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trim(char *value) {
    char *start = value;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != value) memmove(value, start, strlen(start) + 1);
    char *end = value + strlen(value);
    while (end > value && isspace((unsigned char)end[-1])) *--end = '\0';
}

static void trim_newline(char *value) {
    char *end = value + strlen(value);
    while (end > value && (end[-1] == '\n' || end[-1] == '\r')) *--end = '\0';
}

static void set_value(char *destination, size_t capacity, const char *value) {
    if (!capacity) return;
    snprintf(destination, capacity, "%s", value ? value : "");
}

static void read_file(dm_lan_room_config *config) {
    const char *root = getenv("DM_ROOT");
    if (!root || !*root) return;
    char path[1024];
    if (snprintf(path, sizeof path, "%s/lan-room.env", root) >= (int)sizeof path) return;
    FILE *file = fopen(path, "r");
    if (!file) return;
    char line[2048];
    while (fgets(line, sizeof line, file)) {
        char *equals = strchr(line, '=');
        if (!equals) continue;
        *equals = '\0';
        char *key = line;
        char *value = equals + 1;
        trim(key);
        trim_newline(value);
        if (!*key || *key == '#') continue;
        if (!strcmp(key, "mode")) {
            config->mode = !strcmp(value, "eglantine") ? DM_LAN_MODE_EGLANTINE :
                           !strcmp(value, "nextendo") ? DM_LAN_MODE_NEXTENDO :
                           DM_LAN_MODE_DIRECT;
        } else if (!strcmp(key, "host")) {
            set_value(config->host, sizeof config->host, value);
        } else if (!strcmp(key, "port")) {
            char *end = NULL;
            unsigned long port = strtoul(value, &end, 10);
            if (end && !*end && port > 0 && port <= UINT16_MAX) config->port = (uint16_t)port;
        } else if (!strcmp(key, "password")) {
            set_value(config->password, sizeof config->password, value);
        } else if (!strcmp(key, "nickname")) {
            set_value(config->nickname, sizeof config->nickname, value);
        } else if (!strcmp(key, "token")) {
            set_value(config->token, sizeof config->token, value);
        } else if (!strcmp(key, "ip")) {
            trim(value);
            set_value(config->local_ip, sizeof config->local_ip, value);
        }
    }
    fclose(file);
}

void dm_lan_load_room_config(dm_lan_room_config *config) {
    if (!config) return;
    memset(config, 0, sizeof(*config));
    config->mode = DM_LAN_MODE_DIRECT;
    config->port = 24872;
    read_file(config);
    const char *mode = getenv("DM_LAN_MODE");
    if (mode && (!strcmp(mode, "lan") || !strcmp(mode, "direct"))) config->mode = DM_LAN_MODE_DIRECT;
    else if (mode && !strcmp(mode, "eglantine")) config->mode = DM_LAN_MODE_EGLANTINE;
    else if (mode && !strcmp(mode, "nextendo")) config->mode = DM_LAN_MODE_NEXTENDO;
    const char *host = getenv("DM_EGLANTINE_HOST");
    const char *port = getenv("DM_EGLANTINE_PORT");
    const char *password = getenv("DM_EGLANTINE_PASSWORD");
    const char *nickname = getenv("DM_EGLANTINE_NICKNAME");
    const char *token = getenv("DM_EGLANTINE_TOKEN");
    const char *local_ip = getenv("DM_LAN_IP");
    if (host) set_value(config->host, sizeof config->host, host);
    if (port) {
        char *end = NULL;
        unsigned long number = strtoul(port, &end, 10);
        if (end && !*end && number > 0 && number <= UINT16_MAX) config->port = (uint16_t)number;
    }
    if (password) set_value(config->password, sizeof config->password, password);
    if (nickname) set_value(config->nickname, sizeof config->nickname, nickname);
    if (token) set_value(config->token, sizeof config->token, token);
    if (local_ip) set_value(config->local_ip, sizeof config->local_ip, local_ip);
    if (!config->nickname[0]) {
        const char *nick = getenv("DM_NICK");
        set_value(config->nickname, sizeof config->nickname, nick && *nick ? nick : "IT_K");
    }
}

int dm_lan_config_mode(void) {
    dm_lan_room_config config;
    dm_lan_load_room_config(&config);
    return config.mode;
}
