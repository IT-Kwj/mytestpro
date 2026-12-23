#pragma once

#include <stddef.h>
#include <stdint.h>

/*
 * Used by the isolated Nextendo nnssl bridge. The existing LAN and Eglantine
 * paths do not call this helper.
 */
int h_lan_network_peer(int guest_fd, char *host, size_t capacity,
                       uint16_t *port);
