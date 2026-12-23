#include "mario_meter.h"

#include <math.h>

#include "mario_form.h"
#include "mario_hud.h"
#include "mario_rom.h"

// Offsets in SM64's (US) common1, the decomp's; the pictures of 8 to 1 wedges follow each other.
#define LEFT_HALF_TEXTURE 144352
#define RIGHT_HALF_TEXTURE 148448
#define FULL_WEDGES_TEXTURE 152544
#define WEDGES_TEXTURE_SIZE 2048

#define WEDGE_COUNT 8
#define BASE_SIDE 64
#define HALF_WIDTH (BASE_SIDE / 2)
#define WEDGES_SIDE 32
#define TEXEL_SIZE 2

// SM64's places: a hit brings the meter down, and it climbs back.
#define METER_LEFT 108
#define METER_TOP 8
#define METER_HIT_TOP 42
#define HIT_FRAMES 25
// Paused, a small one takes the hearts' corner, clear of the menu.
#define PAUSED_LEFT 14
#define PAUSED_TOP 0
#define PAUSED_SIDE 40
#define FAINTEST_WEDGE 0.3f

static const SOHModApi* sApi;
static uint8_t sBase[BASE_SIDE * BASE_SIDE * 4];
static uint8_t sWedges[WEDGE_COUNT][WEDGES_SIDE * WEDGES_SIDE * 4];
static bool sArePicturesRead;
static bool sAreHeartsHidden;
static uint16_t sHeartsAlpha;
static int32_t sLastHealth = -1;
static int32_t sHitFrames;
static int32_t sTop = METER_TOP;

static bool ReadPicturesOnce(void) {
    const uint8_t* bank = sArePicturesRead ? NULL : MarioRom_GetBank(MARIO_ROM_COMMON1);

    if (bank == NULL) {
        return sArePicturesRead;
    }
    for (int32_t row = 0; row < BASE_SIDE; row++) {
        const int32_t offset = row * HALF_WIDTH * TEXEL_SIZE;
        uint8_t* out = &sBase[row * BASE_SIDE * 4];

        MarioRom_ReadRgba16(bank + LEFT_HALF_TEXTURE + offset, HALF_WIDTH, out);
        MarioRom_ReadRgba16(bank + RIGHT_HALF_TEXTURE + offset, HALF_WIDTH, out + HALF_WIDTH * 4);
    }
    for (int32_t missing = 0; missing < WEDGE_COUNT; missing++) {
        MarioRom_ReadRgba16(bank + FULL_WEDGES_TEXTURE + missing * WEDGES_TEXTURE_SIZE, WEDGES_SIDE * WEDGES_SIDE,
                            sWedges[WEDGE_COUNT - 1 - missing]);
    }
    sArePicturesRead = true;
    return true;
}

static void HideHearts(void) {
    if (sAreHeartsHidden || gPlayState == NULL || !sApi->IsFormActive(MARIO_FORM_KEY) || !ReadPicturesOnce()) {
        return;
    }
    sHeartsAlpha = gPlayState->interfaceCtx.healthAlpha;
    gPlayState->interfaceCtx.healthAlpha = 0;
    sAreHeartsHidden = true;
}

static void RestoreHearts(PlayState* play) {
    if (!sAreHeartsHidden || play == NULL) {
        return;
    }
    play->interfaceCtx.healthAlpha = sHeartsAlpha;
    sAreHeartsHidden = false;
}

// The rupee counter comes right after the hearts; other mods' hearts, drawn later, stay.
static void RestoreAfterHearts(bool* shouldDraw, va_list args) {
    RestoreHearts(gPlayState);
}

static int32_t GetClimbSpeed(void) {
    const int32_t left = sTop - METER_TOP;

    if (left > 20) {
        return 7;
    }
    return (left > 10) ? 4 : 2;
}

static void Move(void) {
    const int32_t health = MARIO_PLAYER_HEALTH;

    if (health < sLastHealth) {
        sHitFrames = HIT_FRAMES;
        sTop = METER_HIT_TOP;
    }
    sLastHealth = health;
    if (sHitFrames > 0) {
        sHitFrames--;
        return;
    }
    sTop = MAX(sTop - GetClimbSpeed(), METER_TOP);
}

static MarioBox GetBox(PlayState* play) {
    if (play->pauseCtx.state != 0) {
        return (MarioBox){ OTRGetRectDimensionFromLeftEdge(PAUSED_LEFT), PAUSED_TOP, PAUSED_SIDE, PAUSED_SIDE };
    }
    return (MarioBox){ METER_LEFT, sTop, BASE_SIDE, BASE_SIDE };
}

static void DrawWedges(Gfx** gfx, int32_t count, MarioBox base, Color_RGBA8 color) {
    const int32_t side = base.width * WEDGES_SIDE / BASE_SIDE;
    const int32_t inset = (base.width - side) / 2;

    if (count > 0) {
        MarioHud_Picture(gfx, sWedges[count - 1], WEDGES_SIDE,
                         (MarioBox){ base.left + inset, base.top + inset, side, side }, color);
    }
}

// A wedge can be worth several hearts: the last one fades as it is spent, so no hit goes unseen.
static void DrawMeter(PlayState* play, uint8_t alpha) {
    const float health = CLAMP((float)MARIO_PLAYER_HEALTH / MAX(MARIO_PLAYER_HEALTH_CAPACITY, 1), 0.0f, 1.0f);
    const float wedges = health * WEDGE_COUNT;
    const int32_t shown = (int32_t)ceilf(wedges);
    const float last = MAX(wedges - (shown - 1), FAINTEST_WEDGE);
    const MarioBox box = GetBox(play);
    Gfx* gfx = MarioHud_Begin(play);

    if (gfx == NULL) {
        return;
    }
    MarioHud_Picture(&gfx, sBase, BASE_SIDE, box, (Color_RGBA8){ 255, 255, 255, alpha });
    DrawWedges(&gfx, shown - 1, box, (Color_RGBA8){ 255, 255, 255, alpha });
    DrawWedges(&gfx, shown, box, (Color_RGBA8){ 255, 255, 255, (uint8_t)(alpha * last) });
    MarioHud_End(play, gfx);
}

static void FinishFrame(PlayState* play) {
    RestoreHearts(play);
    if (!sApi->IsFormActive(MARIO_FORM_KEY) || !ReadPicturesOnce()) {
        sLastHealth = -1;
        return;
    }
    if (play->pauseCtx.state == 0) {
        Move();
    }
    if (play->interfaceCtx.healthAlpha != 0) {
        DrawMeter(play, (uint8_t)CLAMP(play->interfaceCtx.healthAlpha, 0, 255));
    }
}

void MarioMeter_Register(const SOHModApi* api) {
    sApi = api;
#ifdef S2H_MOD
    SOH_REGISTER_HOOK(api, OnInterfaceDrawStart, HideHearts);
    api->RegisterVB(VB_DRAW_RUPEE_ICON, RestoreAfterHearts);
#else
    SOH_REGISTER_HOOK(api, OnPlayDrawBegin, HideHearts);
    api->RegisterVB(VB_RENDER_RUPEE_COUNTER, RestoreAfterHearts);
#endif
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, FinishFrame);
}
