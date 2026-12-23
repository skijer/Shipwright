#include "mario_dpad.h"

#include <stdio.h>

#include "mario_form.h"
#include "mario_gauge.h"
#include "mario_nozzle.h"
#include "mario_powers.h"
#include "mario_shell.h"
#include "mario_sounds.h"
#include "mario_timed.h"

#define PAD_LEFT 271
#define PAD_TOP 55
#define PAD_SIZE 32
#define ICON_SIZE 16
#define ICON_REACH 17
#define GAUGE_HEIGHT 3
#define GAUGE_DROP 9

typedef struct SlotUse {
    MarioDPadSlot shown;
    MarioTimedPower timed;
    MarioNozzle nozzle;
    bool isShell;
} SlotUse;

static const uint16_t kButtons[MARIO_DPAD_COUNT] = { BTN_DUP, BTN_DLEFT, BTN_DDOWN, BTN_DRIGHT };
static const int8_t kReach[MARIO_DPAD_COUNT][2] = { { 0, -1 }, { -1, 0 }, { 0, 1 }, { 1, 0 } };

static const SlotUse kSlots[MARIO_MODE_COUNT][MARIO_DPAD_COUNT] = {
    [MARIO_MODE_SM64] = {
        [MARIO_DPAD_UP] = { { "Green Shell", MARIO_SHELL_KEY, MARIO_ICON_SHELL }, .isShell = true },
        [MARIO_DPAD_LEFT] = { { "Wing Cap", MARIO_WING_CAP_KEY, MARIO_ICON_WING_CAP }, MARIO_TIMED_WING },
        [MARIO_DPAD_DOWN] = { { "Metal Cap", MARIO_METAL_CAP_KEY, MARIO_ICON_METAL_CAP }, MARIO_TIMED_METAL },
        [MARIO_DPAD_RIGHT] = { { "Vanish Cap", MARIO_VANISH_CAP_KEY, MARIO_ICON_VANISH_CAP }, MARIO_TIMED_VANISH },
    },
    [MARIO_MODE_SUNSHINE] = {
        [MARIO_DPAD_UP] = { { "Squirt Nozzle", MARIO_SQUIRT_KEY, MARIO_ICON_SQUIRT },
                            .nozzle = MARIO_NOZZLE_SQUIRT },
        [MARIO_DPAD_LEFT] = { { "Hover Nozzle", MARIO_HOVER_KEY, MARIO_ICON_HOVER }, .nozzle = MARIO_NOZZLE_HOVER },
        [MARIO_DPAD_DOWN] = { { "Turbo Nozzle", MARIO_TURBO_KEY, MARIO_ICON_TURBO }, .nozzle = MARIO_NOZZLE_TURBO },
        [MARIO_DPAD_RIGHT] = { { "Rocket Nozzle", MARIO_ROCKET_KEY, MARIO_ICON_ROCKET },
                               .nozzle = MARIO_NOZZLE_ROCKET },
    },
    [MARIO_MODE_GALAXY] = {
        [MARIO_DPAD_UP] = { { "White Flower", MARIO_CLOUD_FLOWER_KEY, MARIO_ICON_CLOUD_FLOWER }, MARIO_TIMED_CLOUD },
        [MARIO_DPAD_LEFT] = { { "Ice Flower", MARIO_ICE_FLOWER_KEY, MARIO_ICON_ICE_FLOWER }, MARIO_TIMED_ICE },
        [MARIO_DPAD_DOWN] = { { "Golden Flower", MARIO_GOLD_FLOWER_KEY, MARIO_ICON_GOLD_FLOWER }, MARIO_TIMED_GOLD },
        [MARIO_DPAD_RIGHT] = { { "Fire Flower", MARIO_FIRE_FLOWER_KEY, MARIO_ICON_FIRE_FLOWER }, MARIO_TIMED_FIRE },
    },
};

static const SOHModApi* sApi;
static MARIO_DPAD_ALPHA sGameAlphas[MARIO_DPAD_COUNT];
static bool sIsGameDPadHidden;

bool MarioDPad_IsTaken(MarioMode mode) {
    return kSlots[mode][MARIO_DPAD_UP].shown.name != NULL;
}

const MarioDPadSlot* MarioDPad_GetSlot(MarioMode mode, MarioDPadDirection direction) {
    return &kSlots[mode][direction].shown;
}

static void Use(PlayState* play, Player* player, const SlotUse* slot) {
    if (!sApi->IsCustomItemOwned(slot->shown.itemKey)) {
        MARIO_PLAY_SM64(MARIO_SOUND_BUZZ);
    } else if (slot->isShell) {
        MarioShell_Toggle(play, player);
    } else if (slot->nozzle != MARIO_NOZZLE_NONE) {
        MarioNozzle_Wear(slot->nozzle);
    } else if (slot->timed != MARIO_TIMED_NONE) {
        MarioTimed_Toggle(slot->timed);
    }
}

void MarioDPad_Update(PlayState* play, Player* player) {
    const uint32_t pressed = play->state.input[0].press.button;
    const MarioMode mode = MarioModes_Get();

    if (!MarioDPad_IsTaken(mode)) {
        return;
    }
    for (int32_t direction = 0; direction < MARIO_DPAD_COUNT; direction++) {
        if (pressed & kButtons[direction]) {
            Use(play, player, &kSlots[mode][direction]);
        }
    }
}

static bool IsInUse(const SlotUse* slot) {
    if (slot->isShell) {
        return MarioShell_IsOut();
    }
    if (slot->nozzle != MARIO_NOZZLE_NONE) {
        return MarioNozzle_GetWorn() == slot->nozzle;
    }
    return MarioTimed_GetActive() == slot->timed;
}

// Recharging, the icon is dark and green climbs it; in use, a green bar under it drains.
static void DrawCharge(Gfx** gfx, const SlotUse* slot, MarioBox box) {
    const MarioTimedPhase phase = MarioTimed_GetPhase(slot->timed);
    const float charge = MarioTimed_GetCharge(slot->timed);
    char seconds[8];

    if (slot->timed == MARIO_TIMED_NONE || phase == MARIO_TIMED_READY) {
        return;
    }
    if (phase == MARIO_TIMED_ACTIVE) {
        const MarioBox gauge = { box.left, box.top + box.height, box.width, GAUGE_HEIGHT };

        MarioHud_Fill(gfx, gauge, (Color_RGBA8){ 0, 0, 0, 200 });
        MarioHud_Fill(gfx, (MarioBox){ gauge.left, gauge.top, (int32_t)(gauge.width * charge), gauge.height },
                      (Color_RGBA8){ 60, 240, 80, 255 });
        return;
    }

    const int32_t filled = (int32_t)(box.height * charge);

    MarioHud_Fill(gfx, (MarioBox){ box.left, box.top + box.height - filled, box.width, filled },
                  (Color_RGBA8){ 40, 230, 70, 120 });
    snprintf(seconds, sizeof(seconds), "%d", MarioTimed_GetSecondsLeft(slot->timed));

    const MarioLabel label = { seconds, box.left + 2.0f, box.top + 3.0f, 0.6f, { 255, 255, 255, 255 } };

    MarioHud_Text(gfx, &label);
}

static void DrawSlot(Gfx** gfx, const SlotUse* slot, MarioBox box) {
    const bool isOwned = sApi->IsCustomItemOwned(slot->shown.itemKey);
    const bool isRecharging = MarioTimed_GetPhase(slot->timed) == MARIO_TIMED_COOLDOWN;
    const uint8_t shade = (isOwned && !isRecharging) ? 255 : 90;

    if (IsInUse(slot)) {
        const MarioBox halo = { box.left - 1, box.top - 1, box.width + 2, box.height + 2 };

        MarioHud_Fill(gfx, halo, (Color_RGBA8){ 60, 240, 80, 90 });
        MarioHud_Frame(gfx, halo, (Color_RGBA8){ 90, 255, 110, 255 });
    }
    MarioHud_Icon(gfx, MarioIcons_Get(slot->shown.icon), box,
                  (Color_RGBA8){ shade, shade, shade, isOwned ? 255 : 150 });
    DrawCharge(gfx, slot, box);
}

static void DrawWater(Gfx** gfx, int32_t left) {
    MarioIcon nozzle = MARIO_ICON_NONE;

    for (int32_t direction = 0; direction < MARIO_DPAD_COUNT; direction++) {
        if (IsInUse(&kSlots[MARIO_MODE_SUNSHINE][direction])) {
            nozzle = kSlots[MARIO_MODE_SUNSHINE][direction].shown.icon;
        }
    }
    MarioGauge_Draw(gfx, left, PAD_TOP + PAD_SIZE + GAUGE_DROP, nozzle, MarioNozzle_GetWater());
}

static bool IsHudShown(PlayState* play) {
    return play != NULL && sApi->IsFormActive(MARIO_FORM_KEY) && gSaveContext.gameMode == GAMEMODE_NORMAL &&
           play->pauseCtx.state == 0 && MarioDPad_IsTaken(MarioModes_Get()) && !Play_InCsMode(play) &&
           play->msgCtx.msgMode == MSGMODE_NONE;
}

static void DrawHud(PlayState* play) {
    if (!IsHudShown(play)) {
        return;
    }

    const MarioMode mode = MarioModes_Get();
    const int32_t left = OTRGetRectDimensionFromRightEdge(PAD_LEFT);

    Gfx* gfx = MarioHud_Begin(play);

    if (gfx == NULL) {
        return;
    }
    MarioHud_DPad(&gfx, (MarioBox){ left, PAD_TOP, PAD_SIZE, PAD_SIZE }, 255);
    for (int32_t direction = 0; direction < MARIO_DPAD_COUNT; direction++) {
        const int32_t inset = (PAD_SIZE - ICON_SIZE) / 2;

        DrawSlot(&gfx, &kSlots[mode][direction],
                 (MarioBox){ left + inset + kReach[direction][0] * ICON_REACH,
                             PAD_TOP + inset + kReach[direction][1] * ICON_REACH, ICON_SIZE, ICON_SIZE });
    }
    if (mode == MARIO_MODE_SUNSHINE) {
        DrawWater(&gfx, left);
    }
    MarioHud_End(play, gfx);
}

// The game's own D-pad items would show under Mario's: they are dimmed away only while the HUD draws.
static void HideGameDPad(void) {
    if (sIsGameDPadHidden || !IsHudShown(gPlayState)) {
        return;
    }

    MARIO_DPAD_ALPHA* const alphas[MARIO_DPAD_COUNT] = MARIO_DPAD_ALPHAS(gPlayState);

    for (int32_t direction = 0; direction < MARIO_DPAD_COUNT; direction++) {
        sGameAlphas[direction] = *alphas[direction];
        *alphas[direction] = 0;
    }
    sIsGameDPadHidden = true;
}

static void RestoreGameDPad(PlayState* play) {
    if (!sIsGameDPadHidden || play == NULL) {
        return;
    }

    MARIO_DPAD_ALPHA* const alphas[MARIO_DPAD_COUNT] = MARIO_DPAD_ALPHAS(play);

    for (int32_t direction = 0; direction < MARIO_DPAD_COUNT; direction++) {
        *alphas[direction] = sGameAlphas[direction];
    }
    sIsGameDPadHidden = false;
}

static void FinishHud(PlayState* play) {
    RestoreGameDPad(play);
    DrawHud(play);
}

void MarioDPad_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, FinishHud);
#ifdef S2H_MOD
    SOH_REGISTER_HOOK(api, OnInterfaceDrawStart, HideGameDPad);
#else
    SOH_REGISTER_HOOK(api, OnInterfaceUpdate, HideGameDPad);
#endif
}
