#ifndef LIBBT_BK_FORM_HOOKS_H
#define LIBBT_BK_FORM_HOOKS_H

/* What one Banjo-Kazooie transformation adds to the shared glue in bk_forms.c; NULL members do nothing. */
#include "bk.h"
#include "engine/src/libbk_port/libbk.h"

typedef struct BkFormHooks {
    /* The engine's surface flags for a triangle of libbt's collision (sharedFlags: solid or water). */
    uint32_t (*classifyTriangle)(const BtTriangle* triangle, uint32_t sharedFlags);
    void (*beforeStep)(BtBanjo* banjo, LibBkInput* input);
    void (*afterStep)(BtBanjo* banjo, const LibBkState* state);
    /* Spheres the form's moves swing this frame, after its body sphere; returns how many were written. */
    uint32_t (*appendHitSpheres)(const BtBanjo* banjo, const LibBkState* state, BtHitSphere* outSpheres,
                                 uint32_t capacity);
    /* BT_SURFACE_ICY_WATER spares the form, as Freezeezy Peak's water spares the walrus. */
    bool isColdProof;
} BkFormHooks;

extern const BkFormHooks bkTermiteHooks;
extern const BkFormHooks bkPumpkinHooks;
extern const BkFormHooks bkWalrusHooks;
extern const BkFormHooks bkCrocodileHooks;

#endif
