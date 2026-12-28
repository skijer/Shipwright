#ifndef TOOIE_CATCH_H
#define TOOIE_CATCH_H

#include "tooie_host.h"

// Stony traps the Octorok's rocks and the Deku Scrubs' nuts that fly at his front, and his kick sends them back.
void TooieCatch_Register(const SOHModApi* api);

#define TOOIE_CATCH_SERVICE "banjo_tooie_form.catch"

// Read-only counters for in-game test probes (banjo_tooie_tester); players never see them.
typedef struct TooieCatchService {
    bool (*IsHolding)(void);
    uint32_t (*CountCatches)(void);
    uint32_t (*CountThrows)(void);
    uint32_t (*CountDrops)(void);
} TooieCatchService;

#endif
