#include "hle.h"
#include "dm_nextendo.h"

#include <string.h>

HLE_FORCE("_ZN2nn3nsd24GetEnvironmentIdentifierEPNS0_21EnvironmentIdentifierE",
          "Nextendo uses the lp1 environment; other modes keep the cut",
          Result, h_nx_nsd_Environment, void *identifier) {
    if (!dm_nextendo_enabled() || !identifier) return RES_FAIL;
    memset(identifier, 0, 8);
    memcpy(identifier, "lp1", 3);
    if (dm_nextendo_trace()) LOG("[nextendo] nsd environment lp1");
    return RES_OK;
}
