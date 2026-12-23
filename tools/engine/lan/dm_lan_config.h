#pragma once

#include <stdint.h>

enum {
    DM_LAN_MODE_DIRECT,
    DM_LAN_MODE_EGLANTINE,
    DM_LAN_MODE_NEXTENDO,
};

typedef struct {
    int mode;
    char host[256];
    uint16_t port;
    char password[128];
    char nickname[33];
    char token[1024];
    char local_ip[64];
} dm_lan_room_config;

int dm_lan_config_mode(void);
void dm_lan_load_room_config(dm_lan_room_config *config);
