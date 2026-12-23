#pragma once

#include <stddef.h>
#include <stdint.h>

/*
 * Host-name routing for the Nextendo branch only. The caller must check
 * dm_nextendo_enabled() before using these functions.
 */
int dm_nextendo_route_host(const char *input, char *out, size_t capacity);
int dm_nextendo_route_ipv4(const char *input, uint32_t *network_order_address);
