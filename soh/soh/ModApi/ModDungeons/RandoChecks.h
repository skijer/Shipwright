#ifndef SOH_MOD_API_RANDO_CHECKS_H
#define SOH_MOD_API_RANDO_CHECKS_H

#include <stdbool.h>
#include <stdint.h>

// A randomizer location a mod adds to a vanilla area and awards itself. It joins the seed only when its option's
// chosen value is one of optionValues (bit n set selects value n); logic reaches it through the vanilla region
// (RR_*) plus the extra condition, written in the dungeon condition language.
typedef struct {
    uint32_t structSize;
    const char* key;
    const char* name;
    int16_t scene;
    const char* region;
    const char* logic;
    const char* optionKey;
    uint32_t optionValues;
} SOHRandoCheckDefinition;

// What RandoChecks_GetItemCategory answers for a check that holds nothing in the loaded seed.
#define SOH_RANDO_CHECK_NO_CATEGORY 0xFF

#ifdef __cplusplus
extern "C" {
#endif

// Call from ModInit, before any seed is generated. Returns the check id, or -1 when the definition is rejected.
int32_t RandoChecks_Register(const SOHRandoCheckDefinition* definition);
int32_t RandoChecks_GetId(const char* key);
bool RandoChecks_IsObtained(int32_t check);
// Queues the placed item through the randomizer's own give path; false if the check is not shuffled in the loaded
// seed, was already obtained, or is already queued.
bool RandoChecks_Award(int32_t check);
// The GetItemCategory of the item placed at the check, or SOH_RANDO_CHECK_NO_CATEGORY when it is not shuffled.
uint8_t RandoChecks_GetItemCategory(int32_t check);

#ifdef __cplusplus
}
#endif

#endif
