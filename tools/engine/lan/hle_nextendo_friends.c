#include "hle.h"
#include "dm_nextendo.h"

HLE_FORCE("_ZN2nn7friends12AsyncContext7HasDoneEPb",
          "Nextendo friend requests complete immediately",
          Result, h_nx_fr_HasDone, void *context, uint8_t *done) {
    (void)context;
    if (!dm_nextendo_enabled()) return RES_FAIL;
    if (done) *done = 1;
    return RES_OK;
}

HLE_FORCE("_ZN2nn7friends27CheckFriendListAvailabilityEPbRKNS_7account3UidE",
          "Nextendo has an empty friend list; other modes keep the cut",
          Result, h_nx_fr_Check, uint8_t *available, const void *uid) {
    (void)uid;
    if (available) *available = (uint8_t)dm_nextendo_enabled();
    return dm_nextendo_enabled() ? RES_OK : RES_FAIL;
}

HLE_FORCE("_ZN2nn7friends25EnsureFriendListAvailableEPNS0_12AsyncContextERKNS_7account3UidE",
          "Nextendo's empty friend list is ready; other modes keep the cut",
          Result, h_nx_fr_Ensure, void *context, const void *uid) {
    (void)context;
    (void)uid;
    return dm_nextendo_enabled() ? RES_OK : RES_FAIL;
}

HLE_FORCE("_ZN2nn7friends13GetFriendListEPiPNS0_6FriendERKNS_7account3UidEiiRKNS0_12FriendFilterE",
          "Nextendo returns an empty friend list; other modes keep the cut",
          Result, h_nx_fr_List, int *count, void *out, const void *uid,
          int offset, int maximum, const void *filter) {
    (void)out;
    (void)uid;
    (void)offset;
    (void)maximum;
    (void)filter;
    if (count) *count = 0;
    return dm_nextendo_enabled() ? RES_OK : RES_FAIL;
}

HLE_FORCE("_ZN2nn7friends14AddPlayHistoryERKNS_7account3UidERKNS0_26PlayHistoryRegistrationKeyERKNS0_15InAppScreenNameESA_",
          "Nextendo accepts play history without a service session",
          Result, h_nx_fr_AddHistoryUid, const void *uid, const void *key,
          const void *a, const void *b) {
    (void)uid;
    (void)key;
    (void)a;
    (void)b;
    return dm_nextendo_enabled() ? RES_OK : RES_FAIL;
}
