#include "mario_modes.h"

#include <stdbool.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "mario_nozzle.h"
#include "mario_timed.h"

#define MODE_CVAR "gMods.MarioMask.PlayStyle"

static const MarioModeInfo kModes[MARIO_MODE_COUNT] = {
    [MARIO_MODE_SM64] = { "SM64 Style",
                          { "Triple jumps and punches.", "Caps recharge after use:", "less used, sooner back." },
                          MARIO_ICON_MODE_SM64 },
    [MARIO_MODE_SUNSHINE] = { "Sunshine Style",
                              { "Pick a nozzle, use it with R.", "Hold R with Squirt to aim.",
                                "Step in water to refill." },
                              MARIO_ICON_MODE_SUNSHINE },
    [MARIO_MODE_GALAXY] = { "Galaxy Style",
                            { "B in the air spins.", "Flowers: B punches and throws.", "White: spins make 3 clouds." },
                            MARIO_ICON_MODE_GALAXY },
    [MARIO_MODE_ODYSSEY] = { "Odyssey Style",
                             { "B: throw Cappy. Hold: he stays.", "Touch him while out: cap jump.",
                               "B again while out: homing.", "R + B: up.", "R + Stick down + B: rolling throw.",
                               "Spin the Stick + B: around Mario.", "The third throw in a row is faster.",
                               "Z + B: roll. In the air: dive." },
                             MARIO_ICON_MODE_ODYSSEY },
};

MarioMode MarioModes_Get(void) {
    const int32_t mode = CVarGetInteger(MODE_CVAR, MARIO_MODE_SM64);

    return (mode >= 0 && mode < MARIO_MODE_COUNT) ? (MarioMode)mode : MARIO_MODE_SM64;
}

void MarioModes_Set(MarioMode mode) {
    CVarSetInteger(MODE_CVAR, mode);
    CVarSave();
}

void MarioModes_Switch(MarioMode mode) {
    if (mode == MarioModes_Get()) {
        return;
    }
    MarioTimed_TakeOff();
    MarioNozzle_Reset();
    MarioModes_Set(mode);
}

const MarioModeInfo* MarioModes_GetInfo(MarioMode mode) {
    return &kModes[mode];
}
