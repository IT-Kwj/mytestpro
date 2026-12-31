CC ?= clang
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Werror
ENET_SRC = $(sort $(wildcard third_party/enet/src/*.c))
PROTOCOL_SRC = dm_eglantine.c dm_lan_config.c
PROTOCOL_DEPS = $(PROTOCOL_SRC) dm_eglantine.h dm_lan_config.h $(ENET_SRC) third_party/zstd/zstd.c third_party/zstd/zstd.h
PROTOCOL_CFLAGS = -Wno-unused-parameter -pthread -Ithird_party/enet/include -Ithird_party/zstd
TEST_CFLAGS = -DDM_LAN_AUTH_STUB

.PHONY: check clean

check: mkw190-config-test splatoon-lan-config-test splatoon3-lan-config-test mk8-lan-config-test smash-lan-config-test monster-hunter-lan-config-test dm_lan-test dm_lan_socket-test dm_eglantine-test dm_lan_eglantine-test dm_lan_eglantine_room-test dm_nextendo-test dm_nextendo_route-test dm_nextendo_dns-test dm_nextendo_auth-test nextendo-python-test dm_lan_auth-test dm_lan_auth_pow-test nextendo-auth-check probe_room
	./dm_lan-test
	./dm_lan_socket-test
	./dm_eglantine-test
	./dm_lan_eglantine-test
	./dm_lan_eglantine_room-test
	./dm_nextendo-test
	./dm_nextendo_route-test
	./dm_nextendo_dns-test
	./dm_nextendo_auth-test
	cd nextendo && python3 -m unittest -v test_fake_server.py test_probe.py
	DM_LAN_AUTH_TEST_TOKEN="$$DM_LAN_AUTH_TEST_TOKEN" ./dm_lan_auth-test "$$DM_LAN_AUTH_TEST_TOKEN"
	./dm_lan_auth_pow-test
	DM_EGLANTINE_PROBE_TIMEOUT_MS=1000 ./probe_room 127.0.0.1 9 IT_K >/dev/null 2>&1 || true

.PHONY: mkw190-config-test
mkw190-config-test: test_mkw190_profile.py patch.py
	python3 test_mkw190_profile.py

.PHONY: splatoon-lan-config-test
splatoon-lan-config-test: test_splatoon_lan_config.py patch.py
	python3 test_splatoon_lan_config.py

.PHONY: splatoon3-lan-config-test
splatoon3-lan-config-test: test_splatoon3_lan_config.py patch.py
	python3 test_splatoon3_lan_config.py

.PHONY: mk8-lan-config-test
mk8-lan-config-test: test_mk8_lan_config.py patch.py
	python3 test_mk8_lan_config.py

.PHONY: smash-lan-config-test
smash-lan-config-test: test_smash_lan_config.py patch.py
	python3 test_smash_lan_config.py

.PHONY: monster-hunter-lan-config-test
monster-hunter-lan-config-test: test_monster_hunter_lan_config.py patch.py
	python3 test_monster_hunter_lan_config.py

dm_lan-test: dm_lan.c dm_lan.h $(PROTOCOL_DEPS) test_dm_lan.c
	$(CC) $(CFLAGS) $(TEST_CFLAGS) $(PROTOCOL_CFLAGS) -I. dm_lan.c $(PROTOCOL_SRC) $(ENET_SRC) \
		third_party/zstd/zstd.c test_dm_lan.c -o $@

dm_lan_socket-test: dm_lan.c dm_lan.h dm_lan_socket.c dm_lan_socket.h $(PROTOCOL_DEPS) test_dm_lan_socket.c
	$(CC) $(CFLAGS) $(TEST_CFLAGS) $(PROTOCOL_CFLAGS) -I. dm_lan.c $(PROTOCOL_SRC) $(ENET_SRC) \
		third_party/zstd/zstd.c dm_lan_socket.c test_dm_lan_socket.c -o $@

dm_eglantine-test: $(PROTOCOL_DEPS) lan_probe.c test_dm_eglantine.c
	$(CC) $(CFLAGS) $(PROTOCOL_CFLAGS) -I. \
		dm_eglantine.c lan_probe.c $(ENET_SRC) third_party/zstd/zstd.c test_dm_eglantine.c -o $@

dm_lan_eglantine-test: dm_lan.c dm_lan.h dm_lan_socket.c dm_lan_socket.h $(PROTOCOL_DEPS) test_dm_lan_eglantine.c
	$(CC) $(CFLAGS) $(TEST_CFLAGS) $(PROTOCOL_CFLAGS) -I. dm_lan.c $(PROTOCOL_SRC) $(ENET_SRC) \
		third_party/zstd/zstd.c dm_lan_socket.c test_dm_lan_eglantine.c -o $@

dm_lan_eglantine_room-test: dm_lan.c dm_lan.h $(PROTOCOL_DEPS) test_dm_lan_eglantine_room.c
	$(CC) $(CFLAGS) $(TEST_CFLAGS) $(PROTOCOL_CFLAGS) -I. dm_lan.c $(PROTOCOL_SRC) $(ENET_SRC) \
		third_party/zstd/zstd.c test_dm_lan_eglantine_room.c -o $@

dm_lan_auth-test: dm_lan_auth.m dm_lan_auth.h test_dm_lan_auth.m
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Wno-unused-function -fobjc-arc -I. \
		dm_lan_auth.m test_dm_lan_auth.m -framework Foundation -framework Security -o $@

dm_lan_auth_pow-test: dm_lan_auth.m dm_lan_auth.h test_dm_lan_auth_pow.m
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Wno-unused-function -fobjc-arc -I. \
		test_dm_lan_auth_pow.m -framework Foundation -framework Security -o $@

dm_nextendo-test: dm_nextendo.c dm_nextendo.h dm_lan_config.c dm_lan_config.h dm_lan_auth.h test_dm_nextendo.c
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -Wno-unused-parameter -I. \
		dm_nextendo.c dm_lan_config.c test_dm_nextendo.c \
		-framework Security -framework CoreFoundation -o $@

dm_nextendo_route-test: dm_nextendo_route.c dm_nextendo_route.h dm_nextendo.h test_dm_nextendo_route.c
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -Wno-unused-parameter -I. \
		dm_nextendo_route.c test_dm_nextendo_route.c -o $@

dm_nextendo_dns-test: dm_nextendo_dns.c dm_nextendo_dns.h dm_nextendo_route.c dm_nextendo_route.h test_dm_nextendo_dns.c
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -Wno-unused-parameter -I. \
		dm_nextendo_dns.c dm_nextendo_route.c test_dm_nextendo_dns.c -o $@

nextendo-python-test: nextendo/fake_server.py nextendo/probe.py nextendo/test_fake_server.py nextendo/test_probe.py
	cd nextendo && python3 -m py_compile fake_server.py probe.py test_fake_server.py test_probe.py

nextendo-auth-check: dm_nextendo_auth.m dm_nextendo_auth.h
	xcrun clang -fobjc-arc -fsyntax-only -isysroot "$$(xcrun --sdk macosx --show-sdk-path)" \
		-mmacosx-version-min=13.0 -Wall -Wextra -Wno-unused-parameter -I. dm_nextendo_auth.m

dm_nextendo_auth-test: dm_nextendo_auth.m dm_nextendo_auth.h test_dm_nextendo_auth.m
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Wno-unused-function -fobjc-arc -I. \
		dm_nextendo_auth.m test_dm_nextendo_auth.m -framework Foundation -framework AppKit -framework Security -o $@

nextendo-live-probe: dm_nextendo_auth.m dm_nextendo_auth.h nextendo/live_probe.m
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Wno-unused-function -fobjc-arc -I. \
		dm_nextendo_auth.m nextendo/live_probe.m \
		-framework Foundation -framework AppKit -framework Security -o $@

nextendo-account-probe: dm_nextendo_auth.m dm_nextendo_auth.h nextendo/account_probe.m
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Wno-unused-function -fobjc-arc -I. \
		dm_nextendo_auth.m nextendo/account_probe.m \
		-framework Foundation -framework AppKit -framework Security -o $@

probe_room: lan_probe.c probe_room.c $(PROTOCOL_DEPS)
	$(CC) $(CFLAGS) $(PROTOCOL_CFLAGS) -I. \
		lan_probe.c dm_eglantine.c $(ENET_SRC) third_party/zstd/zstd.c probe_room.c -o $@

clean:
	rm -f dm_lan-test dm_lan_socket-test dm_eglantine-test dm_lan_eglantine-test dm_lan_eglantine_room-test dm_nextendo-test dm_nextendo_route-test dm_nextendo_dns-test dm_nextendo_auth-test nextendo-live-probe nextendo-account-probe dm_lan_auth-test dm_lan_auth_pow-test probe_room
