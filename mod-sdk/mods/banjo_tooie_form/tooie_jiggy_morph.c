#include "tooie_jiggy_morph.h"

#include <math.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_audio.h"
#include "tooie_body.h"
#include "tooie_fx.h"
#include "tooie_item_icons.h"
#include "tooie_transform.h"

#define TIME_OWNER "banjo_tooie_form.jiggy_morph"
#define TIME_PRIORITY 10000
#define TRANSFORM_PAIR 0x1
// bsdronexform's sounds: the magic rising around the player, then the change itself.
#define MAGIC_SOUND 0x5D2
#define MAGIC_VOLUME (20000.0f / 32767.0f)
#define CHANGE_SOUND 0x490
// bsdronexform's two swirl sprites, orbiting on opposite sides.
#define SWIRL_SPRITE_A 0x6F7
#define SWIRL_SPRITE_B 0x6F8
#define GATHER_SECONDS 1.4f
#define RELEASE_SECONDS 0.7f
#define SWIRL_TURNS 3.0f
#define SWIRL_TRAIL 8
#define SWIRL_TRAIL_LAG 0.015f
#define SWIRL_START_RADIUS 72.0f
#define SWIRL_END_RADIUS 22.0f
#define SWIRL_BURST_RADIUS 90.0f
#define SWIRL_HEIGHT 60.0f
#define SWIRL_START_SCALE 0.08f
#define SWIRL_END_SCALE 0.3f
#define JIGGY_SCALE 0.35f
#define JIGGY_SPIN_DEGREES_PER_SECOND 540.0f
#define JIGGY_FADE_IN_START 0.3f
#define JIGGY_FADE_IN_SECONDS 0.4f
#define JIGGY_OVER_ADULT 78.0f
#define JIGGY_OVER_CHILD 56.0f
#define JIGGY_OVER_BANJO 14.0f
#define VIEW_PUSH_IN 0.3f
#define VIEW_BLEND_SECONDS 0.3f
#define VIEW_FOCUS_HEIGHT 40.0f
#define FULL_TURN (2.0f * 3.14159265f)
#define SEQUENCE_FLAGS (PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE)

typedef enum MorphPhase {
    MORPH_IDLE,
    MORPH_PENDING,
    MORPH_GATHERING,
    MORPH_RELEASING,
} MorphPhase;

typedef struct SwirlShape {
    float radius;
    float scale;
    float alpha;
    float turns;
} SwirlShape;

typedef struct SwirlStar {
    Vec3f position;
    float scale;
    float alpha;
} SwirlStar;

void Player_SetupAction(PlayState* play, Player* player, PlayerActionFunc actionFunc, s32 flags);
void func_80839FFC(Player* player, PlayState* play);

// Link's get-item raise: the pose table turns it into Banjo's Jiggy jig while the pair holds the sequence.
static const ALIGN_ASSET(2) char sRaiseAnim[] = "__OTR__objects/gameplay_keep/gPlayerAnim_link_demo_get_itemA";

static const SOHModApi* sApi;
static MorphPhase sPhase;
static float sSeconds;
static Vec3f sHeldEye;
static s16 sFacing;

static bool IsSequenceRunning(void) {
    return sPhase == MORPH_GATHERING || sPhase == MORPH_RELEASING;
}

// With the option off the host would start its own MM cutscene: the change is asked for with it on.
static void SwapFormInstantly(void) {
    const int32_t previous = CVarGetInteger(TOOIE_INSTANT_TRANSFORM_CVAR, 0);

    CVarSetInteger(TOOIE_INSTANT_TRANSFORM_CVAR, 1);
    sApi->ToggleForm(TOOIE_FORM_KEY);
    if (previous != 0) {
        CVarSetInteger(TOOIE_INSTANT_TRANSFORM_CVAR, previous);
        return;
    }
    CVarClear(TOOIE_INSTANT_TRANSFORM_CVAR);
}

static bool IsUnderWaterSurface(PlayState* play, const Player* player) {
    WaterBox* waterBox = NULL;
    float surface = 0.0f;

    return WaterBox_GetSurface1(play, &play->colCtx, player->actor.world.pos.x, player->actor.world.pos.z, &surface,
                                &waterBox) &&
           player->actor.world.pos.y < surface;
}

static bool IsBanjoStandingFree(void) {
    BtPlayerState state;
    BtView view;

    return TooieBody_ReadState(&state, &view) && state.isGrounded && state.transformation == TRANSFORM_PAIR &&
           !TooieTransform_IsTransforming() && !TooieBody_IsPartnerControlled() && !sApi->IsFormSuspended();
}

static bool CanPlaySequence(PlayState* play, Player* player) {
    const uint32_t busyFlags = PLAYER_STATE1_IN_WATER | PLAYER_STATE1_IN_CUTSCENE | PLAYER_STATE1_TALKING;

    if (play == NULL || player == NULL || TooieTransform_IsInstant() || play->csCtx.state != CS_STATE_IDLE ||
        (player->stateFlags1 & busyFlags) || IsUnderWaterSurface(play, player)) {
        return false;
    }
    if (sApi->IsFormActive(TOOIE_FORM_KEY)) {
        return IsBanjoStandingFree();
    }
    return (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
}

static void Stop(void) {
    sPhase = MORPH_IDLE;
    sSeconds = 0.0f;
    if (SOH_MOD_API_HAS(sApi, ReleaseTimeControl)) {
        sApi->ReleaseTimeControl(TIME_OWNER);
    }
}

static void ReleasePlayer(PlayState* play, Player* player) {
    player->stateFlags1 &= ~SEQUENCE_FLAGS;
    Stop();
    func_80839FFC(player, play);
}

// Banjo follows this action too: its flags suspend the takeover, so the pair stands where Link holds the Jiggy.
static void HoldJiggyUp(Player* player, PlayState* play) {
    player->linearVelocity = 0.0f;
    player->actor.shape.rot.y = sFacing;
    player->actor.world.rot.y = sFacing;
    player->yaw = sFacing;
    LinkAnimation_Update(play, &player->skelAnime);
    sSeconds += Tooie_GetDeltaSeconds();
    if (sPhase == MORPH_GATHERING && sSeconds >= GATHER_SECONDS) {
        TooieAudio_PlaySound(play, CHANGE_SOUND, 1.0f, 1.0f);
        SwapFormInstantly();
        sPhase = MORPH_RELEASING;
        sSeconds = 0.0f;
        return;
    }
    if (sPhase == MORPH_RELEASING && sSeconds >= RELEASE_SECONDS) {
        ReleasePlayer(play, player);
    }
}

static void StartSequence(PlayState* play, Player* player) {
    if (!CanPlaySequence(play, player)) {
        Stop();
        SwapFormInstantly();
        return;
    }
    sHeldEye = GET_ACTIVE_CAM(play)->eye;
    // The raise clip turns Link's root half a turn, as the game's item get does facing its turn-around camera.
    sFacing = Math_Vec3f_Yaw(&player->actor.world.pos, &sHeldEye) + 0x8000;
    Player_SetupAction(play, player, HoldJiggyUp, 0);
    LinkAnimation_Change(play, &player->skelAnime, (LinkAnimationHeader*)sRaiseAnim, 1.0f, 0.0f,
                         Animation_GetLastFrame((void*)sRaiseAnim), ANIMMODE_ONCE, -6.0f);
    player->stateFlags1 |= SEQUENCE_FLAGS;
    if (SOH_MOD_API_HAS(sApi, RequestTimeControl)) {
        sApi->RequestTimeControl(TIME_OWNER, TIME_PRIORITY, 0.0f, true);
    }
    TooieAudio_PlaySound(play, MAGIC_SOUND, 1.0f, MAGIC_VOLUME);
    sSeconds = 0.0f;
    sPhase = MORPH_GATHERING;
}

// A hit, a void-out or a cutscene took the player out of the sequence: the change it promised still happens.
static void FinishInterrupted(Player* player) {
    const bool isSwapPending = sPhase == MORPH_GATHERING;

    player->stateFlags1 &= ~SEQUENCE_FLAGS;
    Stop();
    if (isSwapPending) {
        SwapFormInstantly();
    }
}

static void FollowPlayer(void) {
    PlayState* play = gPlayState;

    if (play == NULL || sPhase == MORPH_IDLE) {
        return;
    }

    Player* player = GET_PLAYER(play);

    if (player == NULL) {
        return;
    }
    if (sPhase == MORPH_PENDING) {
        StartSequence(play, player);
        return;
    }
    if (player->actionFunc != HoldJiggyUp) {
        FinishInterrupted(player);
    }
}

static void ForgetOnSceneInit(int16_t sceneNum) {
    Stop();
}

static float EaseInOut(float share) {
    const float clamped = CLAMP(share, 0.0f, 1.0f);

    return clamped * clamped * (3.0f - 2.0f * clamped);
}

static float Lerp(float from, float to, float share) {
    return from + (to - from) * share;
}

static Vec3f MixPoints(Vec3f from, Vec3f to, float share) {
    const Vec3f mixed = { Lerp(from.x, to.x, share), Lerp(from.y, to.y, share), Lerp(from.z, to.z, share) };

    return mixed;
}

// The view stays where the game camera stood when the Jiggy went up, with the player turned to face it: the game's
// own camera would swing behind the player's back.
static void HoldView(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    if (!IsSequenceRunning() || gPlayState == NULL || camera != GET_ACTIVE_CAM(gPlayState)) {
        return;
    }

    const bool isGathering = sPhase == MORPH_GATHERING;
    const float hold =
        isGathering ? EaseInOut(sSeconds / VIEW_BLEND_SECONDS) : 1.0f - EaseInOut(sSeconds / RELEASE_SECONDS);
    const float push = VIEW_PUSH_IN * (isGathering ? EaseInOut(sSeconds / GATHER_SECONDS) : 1.0f);
    const Vec3f feet = GET_PLAYER(gPlayState)->actor.world.pos;
    const Vec3f focus = { feet.x, feet.y + VIEW_FOCUS_HEIGHT, feet.z };

    *eye = MixPoints(*eye, MixPoints(sHeldEye, focus, push), hold);
    *at = MixPoints(*at, focus, hold);
}

// The swirl closes in and speeds up while the magic gathers, then bursts outward and fades after the change.
static SwirlShape MeasureSwirl(float lag) {
    SwirlShape shape;

    if (sPhase == MORPH_GATHERING) {
        const float share = CLAMP(sSeconds / GATHER_SECONDS - lag, 0.0f, 1.0f);

        shape.radius = Lerp(SWIRL_START_RADIUS, SWIRL_END_RADIUS, share);
        shape.scale = Lerp(SWIRL_START_SCALE, SWIRL_END_SCALE, share);
        shape.alpha = 1.0f;
        shape.turns = SWIRL_TURNS * share * share;
        return shape;
    }

    const float share = CLAMP(sSeconds / RELEASE_SECONDS - lag, 0.0f, 1.0f);

    shape.radius = Lerp(SWIRL_END_RADIUS, SWIRL_BURST_RADIUS, share);
    shape.scale = SWIRL_END_SCALE;
    shape.alpha = 1.0f - share;
    shape.turns = SWIRL_TURNS + share;
    return shape;
}

static Vec3f OrbitPoint(Vec3f feet, float angle, float radius, float rise) {
    const Vec3f point = { feet.x + sinf(angle) * radius, feet.y + rise, feet.z + cosf(angle) * radius };

    return point;
}

static void DrawStar(PlayState* play, int32_t spriteId, const SwirlStar* star) {
    float position[3];

    Tooie_ToTooieUnits(star->position, position);
    TooieFx_DrawBillboard(play, spriteId, 0, position, star->scale, star->alpha);
}

static void DrawSwirl(PlayState* play, Vec3f feet) {
    for (int32_t index = 0; index < SWIRL_TRAIL; index++) {
        const SwirlShape shape = MeasureSwirl(index * SWIRL_TRAIL_LAG);
        const float alpha = shape.alpha * (1.0f - (float)index / SWIRL_TRAIL);
        const float angle = shape.turns * FULL_TURN;
        const float rise = SWIRL_HEIGHT * 0.5f * (1.0f - cosf(angle * 0.5f));
        const SwirlStar first = { OrbitPoint(feet, angle, shape.radius, rise), shape.scale, alpha };
        const SwirlStar second = { OrbitPoint(feet, angle + FULL_TURN * 0.5f, shape.radius, SWIRL_HEIGHT - rise),
                                   shape.scale, alpha };

        DrawStar(play, SWIRL_SPRITE_A, &first);
        DrawStar(play, SWIRL_SPRITE_B, &second);
    }
}

static float MeasureJiggyHeight(void) {
    if (sApi->IsFormActive(TOOIE_FORM_KEY)) {
        return TooieTransform_GetBodyHeight() + JIGGY_OVER_BANJO;
    }
    return LINK_IS_ADULT ? JIGGY_OVER_ADULT : JIGGY_OVER_CHILD;
}

static float MeasureJiggyAlpha(void) {
    if (sPhase == MORPH_RELEASING) {
        return 1.0f - CLAMP(sSeconds / RELEASE_SECONDS, 0.0f, 1.0f);
    }
    return CLAMP((sSeconds - JIGGY_FADE_IN_START) / JIGGY_FADE_IN_SECONDS, 0.0f, 1.0f);
}

static void DrawJiggy(PlayState* play, Vec3f feet) {
    const float alpha = MeasureJiggyAlpha();
    const float elapsed = (sPhase == MORPH_RELEASING) ? GATHER_SECONDS + sSeconds : sSeconds;
    const float rotation[3] = { 0.0f, elapsed * JIGGY_SPIN_DEGREES_PER_SECOND, 0.0f };
    const Vec3f top = { feet.x, feet.y + MeasureJiggyHeight(), feet.z };
    float position[3];

    if (alpha <= 0.0f) {
        return;
    }
    Tooie_ToTooieUnits(top, position);
    TooieFx_DrawModel(play, TOOIE_JIGGY_MODEL, position, rotation, JIGGY_SCALE, alpha);
}

static void DrawMorph(Actor* actor, PlayState* play) {
    if (!IsSequenceRunning() || actor != &GET_PLAYER(play)->actor || !bt_is_rom_loaded()) {
        return;
    }
    DrawSwirl(play, actor->world.pos);
    DrawJiggy(play, actor->world.pos);
}

void TooieJiggyMorph_Toggle(void) {
    PlayState* play = gPlayState;
    Player* player = (play != NULL) ? GET_PLAYER(play) : NULL;

    if (sPhase != MORPH_IDLE) {
        return;
    }
    if (!CanPlaySequence(play, player)) {
        SwapFormInstantly();
        return;
    }
    sPhase = MORPH_PENDING;
}

bool TooieJiggyMorph_IsPlaying(void) {
    return sPhase != MORPH_IDLE;
}

void TooieJiggyMorph_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = section;
    widget.sidebar = sidebar;
    widget.type = SOH_MOD_MENU_CHECKBOX;
    widget.label = "Instant transformation";
    widget.cvar = TOOIE_INSTANT_TRANSFORM_CVAR;
    widget.tooltip =
        "The Banjo&Kazooie Jiggy turns Link into the pair and back at once, without Humba Wumba's swirl, and "
        "Humba's and Mumbo's transformations (pause page, menu, Mumbo pads) take at once, without their sparkles. "
        "One setting with Majora's Mask's \"Instant transformation masks\" and Wolf Link's transformation.";
    api->RegisterMenuWidget(&widget);
}

void TooieJiggyMorph_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, FollowPlayer);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetOnSceneInit);
    SOH_REGISTER_HOOK(api, OnCameraResolveView, HoldView);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorDrawEnd, ACTOR_PLAYER, DrawMorph);
}
