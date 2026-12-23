#pragma once

#include <stddef.h>
#include <stdint.h>

/*
 * Nextendo runs alongside the LAN build but never opens an LDN network. The
 * launcher installs a game-scoped Session Grant and the Nextendo game session;
 * this module is the host-side gate shared by the online transport HLE.
 */
int dm_nextendo_enabled(void);
int dm_nextendo_trace(void);
const char *dm_nextendo_server_host(void);
const char *dm_nextendo_nat_host(void);
const char *dm_nextendo_nex_token(void);
const char *dm_nextendo_ca_file(void);
int dm_nextendo_username(char *out, size_t capacity);
uint64_t dm_nextendo_account_id(void);
size_t dm_nextendo_id_token(char *out, size_t capacity);
int dm_nextendo_network_probe(unsigned *ping_ms, unsigned *loss_permille);
void dm_nextendo_connect_result(int success);
unsigned dm_nextendo_reconnect_count(void);
