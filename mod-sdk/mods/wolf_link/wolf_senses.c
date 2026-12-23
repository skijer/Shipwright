// TP's wolf senses (daAlink_c::checkWolfUseAbility, dKy_FiveSenses_fullthrottle_dark and the palette's
// checkNowWolfPowerUp overrides): the dark sense view, its screen particles and its sounds.
#include "wolf_senses_internal.h"

#define SENSES_OWNER "nei.wolf_link.senses"
// field_0x2fd2: opening and closing both lock the toggle for 20 frames.
#define TOGGLE_COOLDOWN 20.0f
#define STRENGTH_SCALE 0.5f
#define STRENGTH_MAX_STEP 0.1f
#define STRENGTH_MIN_STEP 0.01f

// The 2Dgame particles are laid out on TP's 608x448 screen; a JPA size unit spans 25 of its pixels each way.
#define TP_SCREEN_HALF_WIDTH 304.0f
#define TP_SCREEN_HALF_HEIGHT 224.0f
#define JPA_SIZE_UNIT 25.0f
#define BINANG_TO_RADIANS (M_PI / 32768.0f)

#define OPEN_FLASH_LIFE 6.0f
#define OPEN_FLASH_SIZE_X 12.16f
#define OPEN_FLASH_SIZE_Y 8.96f
#define OPEN_FLASH_END_SCALE 1.4f
#define OPEN_FLASH_SPIN 328.0f
#define CLOSE_FLASH_LIFE 4.0f
#define CLOSE_FLASH_SIZE_X 14.31f
#define CLOSE_FLASH_SIZE_Y 10.55f
#define CLOSE_FLASH_END_SCALE 0.85f
#define CLOSE_FLASH_TILT 333.0f
#define CLOSE_FLASH_BLUE_HOLD 2.0f
#define CLOSE_FLASH_BLUE_END 6.0f
#define FLASH_FADE_EDGE 0.125f
// The flash adds the framebuffer ("dummy") tinted; Fast3D cannot sample it, so it adds a mid grey instead.
#define FLASH_BACKDROP 0.5f

#define GRAIN_COUNT 4
#define GRAIN_RATE 0.5f
#define GRAIN_LIFE 3.0f
#define GRAIN_SIZE 20.0f
#define GRAIN_SPREAD 200.0f
#define GRAIN_TILES_U 4.0f
#define GRAIN_TILES_V 3.5f
#define GRAIN_LEVEL 150.0f
#define GRAIN_ALPHA 100.0f

#define VIGNETTE_SIZE_X 14.59f
#define VIGNETTE_SIZE_Y 10.73f
#define VIGNETTE_TILES_U 1.2f
#define VIGNETTE_TILES_V -1.149f
#define VIGNETTE_SHIFT_V -0.004f

#define BLOOM_DENSITY 0x30
#define BG_COVER_RATIO 4.0f
#define FOG_NEAR_LIMIT 996.0f

typedef struct {
    bool isActive;
    bool isClosing;
    f32 age;
    f32 angle;
} ScreenFlash;

typedef struct {
    f32 age;
    f32 offsetX;
    f32 angle;
} GrainSpeck;

// dKy_sense_pat_get's two plain patterns: 1 outdoors, 5 indoors.
typedef struct {
    Color_RGB8 bgAmbient;
    f32 fogNear;
    f32 fogFar;
} SensePattern;

typedef struct {
    LightContext light;
    u8 sunColor[3];
    u8 moonColor[3];
    s16 bgCoverAlpha;
    u8 hasSkyboxFilter;
    u8 skyboxFilterColor[4];
} SceneLook;

static const SensePattern kOutdoorPattern = { { 33, 48, 44 }, 750.0f, 1750.0f };
static const SensePattern kIndoorPattern = { { 45, 64, 58 }, 1000.0f, 1800.0f };
// dKy_WolfPowerup_AmbCol.
static const Color_RGB8 kActorAmbient = { 40, 52, 49 };
// l_kydata_BloomInf_tbl[3], "Senses": threshold 0, so the whole screen blooms.
static const Color_RGB8 kBloomColor = { 0x60, 0xBA, 0xEC };
static const Color_RGB8 kOpenFlashPrim = { 126, 126, 180 };
static const Color_RGB8 kCloseFlashPrim = { 70, 70, 100 };

float OTRGetAspectRatio(void);

static bool sAreOpen;
static f32 sCooldown;
static f32 sStrength;
static f32 sTickDebt;
static ScreenFlash sFlash;
static GrainSpeck sGrain[GRAIN_COUNT];
static f32 sGrainDebt;
static SceneLook sSavedLook;
static bool sHasSavedLook;

f32 GetWolfSensesStrength(void) {
    return sStrength;
}

bool AreWolfSensesOpen(void) {
    return sAreOpen;
}

static bool IsEventRunning(PlayState* play) {
    return play->csCtx.state != CS_STATE_IDLE || play->msgCtx.msgMode != MSGMODE_NONE;
}

bool CanToggleWolfSenses(PlayState* play) {
    return gIsWolf && sCooldown <= 0.0f && !IsEventRunning(play);
}

// TP's onWolfEyeUp; the Lens of Truth's reveal is how OoT shows what only the senses see.
static void OpenWolfSenses(void) {
    if (!SOH_MOD_API_HAS(gApi, RequestLens) || !gApi->RequestLens(SENSES_OWNER, false)) {
        return;
    }
    sAreOpen = true;
    sCooldown = TOGGLE_COOLDOWN;
    PlayVoice("WOLF_SENSE_OPEN_START");
}

static void ReleaseLens(void) {
    if (SOH_MOD_API_HAS(gApi, ReleaseLens)) {
        gApi->ReleaseLens(SENSES_OWNER);
    }
}

// TP's offWolfEyeUp.
void CloseWolfSenses(void) {
    if (!sAreOpen) {
        return;
    }
    ReleaseLens();
    sAreOpen = false;
    sCooldown = TOGGLE_COOLDOWN;
    PlayVoice("WOLF_SENSE_CLOSE");
    if (gPlayState != NULL) {
        ReleaseWolfSensesWorld(gPlayState);
    }
}

void ToggleWolfSenses(PlayState* play) {
    if (sAreOpen) {
        CloseWolfSenses();
    } else {
        OpenWolfSenses();
    }
}

// TP's checkNowWolfPowerUp: the palette overrides follow the open state at once, only the particles fade.
static bool IsPoweredUp(void) {
    return sAreOpen && gIsWolf;
}

// TP's eye-up upkeep: an event closes the senses, an item get keeps them.
static bool ShouldCloseSenses(PlayState* play) {
    Player* player = GET_PLAYER(play);
    bool isGettingItem = player != NULL && (player->stateFlags1 & PLAYER_STATE1_GETTING_ITEM);
    return !gIsWolf || play->csCtx.state != CS_STATE_IDLE || (IsEventRunning(play) && !isGettingItem);
}

static void StartFlash(bool isClosing) {
    sFlash.isActive = true;
    sFlash.isClosing = isClosing;
    sFlash.age = 0.0f;
    sFlash.angle = isClosing ? Rand_CenteredFloat(2.0f * CLOSE_FLASH_TILT) : 0.0f;
}

// dKy_FiveSenses_fullthrottle_dark: 0x1E3 flashes as the view opens from nothing, 0x46A as it closes from full.
static void StepStrength(void) {
    if (IsPoweredUp()) {
        if (sStrength <= 0.0f) {
            StartFlash(false);
        }
        StepAddCalc(&sStrength, 1.0f, STRENGTH_SCALE, STRENGTH_MAX_STEP, STRENGTH_MIN_STEP);
        return;
    }
    if (sStrength <= 0.0f) {
        return;
    }
    if (sStrength >= 1.0f) {
        StartFlash(true);
    }
    StepAddCalc(&sStrength, 0.0f, STRENGTH_SCALE, STRENGTH_MAX_STEP, STRENGTH_MIN_STEP);
}

static void StepFlash(void) {
    if (!sFlash.isActive) {
        return;
    }
    sFlash.age += 1.0f;
    if (!sFlash.isClosing) {
        sFlash.angle += OPEN_FLASH_SPIN;
    }
    sFlash.isActive = sFlash.age < (sFlash.isClosing ? CLOSE_FLASH_LIFE : OPEN_FLASH_LIFE);
}

// 0x1F2 emits half a speck a frame on a circle of 200 pixels, each living 3 frames at any rotation.
static void StepGrain(void) {
    for (s32 i = 0; i < GRAIN_COUNT; i++) {
        sGrain[i].age += 1.0f;
    }
    if (sStrength <= 0.0f && !IsPoweredUp()) {
        return;
    }
    sGrainDebt += GRAIN_RATE;
    while (sGrainDebt >= 1.0f) {
        sGrainDebt -= 1.0f;
        for (s32 i = 0; i < GRAIN_COUNT; i++) {
            if (sGrain[i].age < GRAIN_LIFE) {
                continue;
            }
            sGrain[i].age = 0.0f;
            sGrain[i].offsetX = GRAIN_SPREAD * Math_CosS((s16)Rand_Next()) * sqrtf(Rand_ZeroOne());
            sGrain[i].angle = Rand_ZeroFloat(65536.0f);
            break;
        }
    }
}

static void StepSensesFrame(PlayState* play) {
    sCooldown = MAX(0.0f, sCooldown - 1.0f);
    StepStrength();
    StepFlash();
    StepGrain();
    StepWolfSensesWorld(play);
}

static void TickSenses(WOLF_PLAYER_UPDATE_PARAMS) {
    PlayState* play = gPlayState;
    if (play == NULL) {
        return;
    }
    if (sAreOpen && ShouldCloseSenses(play)) {
        CloseWolfSenses();
    }
    if (sAreOpen) {
        PlayVoiceLevel("WOLF_SENSE_OPEN");
    }
    sTickDebt += TpTicks();
    while (sTickDebt >= 1.0f) {
        sTickDebt -= 1.0f;
        StepSensesFrame(play);
    }
}

static bool IsOutdoors(PlayState* play) {
    return play->skyboxId == SKYBOX_NORMAL_SKY;
}

// Play_FogU: where a distance falls on the 0..1000 fog scale actors still set their fog with.
static s16 ToFogNear(f32 zNear, f32 zFar, f32 distance) {
    f32 scaled = 1000.0f * (zFar / (zFar - zNear)) * (1.0f - zNear / MAX(distance, zNear));
    return (s16)CLAMP(scaled, 0.0f, FOG_NEAR_LIMIT);
}

#ifdef S2H_MOD
#define MM_FOG_FAR_LIMIT 12800.0f

// MM's world fog brings its own planes; a scene without it keeps the view's near plane and its own draw distance.
static void SetSenseFog(PlayState* play, f32 fogStart, f32 fogEnd) {
    LightContext* light = &play->lightCtx;
    WorldFog* fog = &light->worldFog;

    if (!light->hasWorldFog) {
        fog->drawDistance = MIN((f32)light->zFar, MM_FOG_FAR_LIMIT);
        fog->nearPlane = 0.0f;
    }
    light->hasWorldFog = true;
    fog->fogStart = fogStart;
    fog->fogEnd = fogEnd;

    const f32 zNear = (fog->nearPlane > 0.0f) ? fog->nearPlane : play->view.zNear;

    light->fogNear = ToFogNear(zNear, fog->drawDistance, fogStart);
}
#else
static void SetSenseFog(PlayState* play, f32 fogStart, f32 fogEnd) {
    LightContext* light = &play->lightCtx;

    light->worldFog = true;
    light->fogStart = fogStart;
    light->fogEnd = fogEnd;
    light->fogNear = ToFogNear(light->zNear, light->zFar, light->fogStart);
}
#endif

static void SaveSceneLook(PlayState* play) {
    EnvironmentContext* env = &play->envCtx;
    sSavedLook.light = play->lightCtx;
    memcpy(sSavedLook.sunColor, env->dirLight1.params.dir.color, sizeof(sSavedLook.sunColor));
    memcpy(sSavedLook.moonColor, env->dirLight2.params.dir.color, sizeof(sSavedLook.moonColor));
    sSavedLook.bgCoverAlpha = play->bgCoverAlpha;
    sSavedLook.hasSkyboxFilter = env->customSkyboxFilter;
    memcpy(sSavedLook.skyboxFilterColor, env->skyboxFilterColor, sizeof(sSavedLook.skyboxFilterColor));
    sHasSavedLook = true;
}

static void RestoreSceneLook(PlayState* play) {
    if (!sHasSavedLook) {
        return;
    }
    EnvironmentContext* env = &play->envCtx;
    LightNode* lights = play->lightCtx.listHead;
    play->lightCtx = sSavedLook.light;
    play->lightCtx.listHead = lights;
    memcpy(env->dirLight1.params.dir.color, sSavedLook.sunColor, sizeof(sSavedLook.sunColor));
    memcpy(env->dirLight2.params.dir.color, sSavedLook.moonColor, sizeof(sSavedLook.moonColor));
    play->bgCoverAlpha = sSavedLook.bgCoverAlpha;
    env->customSkyboxFilter = sSavedLook.hasSkyboxFilter;
    memcpy(env->skyboxFilterColor, sSavedLook.skyboxFilterColor, sizeof(sSavedLook.skyboxFilterColor));
    sHasSavedLook = false;
}

// OoT bakes its rooms' light into vertex colours where TP lights its BG with the palette ambient; TP relights its
// grass and flowers with that ambient x4 (d_grass, d_flower), so the BG cover keeps four times its share of white.
static s16 GetBgCoverAlpha(const SensePattern* pattern) {
    f32 kept = MIN(1.0f, BG_COVER_RATIO * pattern->bgAmbient.g / 255.0f);
    return (s16)(255.0f * (1.0f - kept));
}

// The palette under checkNowWolfPowerUp: actor ambient, no palette lights, black fog drawn in, black sky.
static void ApplySenseLook(PlayState* play) {
    const SensePattern* pattern = IsOutdoors(play) ? &kOutdoorPattern : &kIndoorPattern;
    LightContext* light = &play->lightCtx;
    EnvironmentContext* env = &play->envCtx;
    light->ambientColor[0] = kActorAmbient.r;
    light->ambientColor[1] = kActorAmbient.g;
    light->ambientColor[2] = kActorAmbient.b;
    memset(env->dirLight1.params.dir.color, 0, sizeof(env->dirLight1.params.dir.color));
    memset(env->dirLight2.params.dir.color, 0, sizeof(env->dirLight2.params.dir.color));
    memset(light->fogColor, 0, sizeof(light->fogColor));
    SetSenseFog(play, TpLength(pattern->fogNear), TpLength(pattern->fogFar));
    play->bgCoverAlpha = MAX(play->bgCoverAlpha, GetBgCoverAlpha(pattern));
    env->customSkyboxFilter = true;
    memset(env->skyboxFilterColor, 0, sizeof(env->skyboxFilterColor));
    env->skyboxFilterColor[3] = 255;
}

static void BeginSenseDraw(void) {
    PlayState* play = gPlayState;
    if (play == NULL) {
        return;
    }
    RestoreSceneLook(play);
    if (!IsPoweredUp()) {
        return;
    }
    SaveSceneLook(play);
    ApplySenseLook(play);
}

static f32 GetWideScale(void) {
    return OTRGetAspectRatio() * 0.75f;
}

static Vec3f ToClip(f32 x, f32 y) {
    Vec3f out = { x / TP_SCREEN_HALF_WIDTH, y / TP_SCREEN_HALF_HEIGHT, 0.0f };
    return out;
}

// A JPA screen quad: its size in JPA units, widened like TP's getScale, scaled and turned about the centre.
static void PlaceScreenQuad(SenseQuad* quad, f32 sizeX, f32 sizeY, f32 scale, f32 angle) {
    f32 halfX = JPA_SIZE_UNIT * sizeX * scale * GetWideScale();
    f32 halfY = JPA_SIZE_UNIT * sizeY * scale;
    f32 c = cosf(angle * BINANG_TO_RADIANS);
    f32 s = sinf(angle * BINANG_TO_RADIANS);
    static const f32 kSigns[4][2] = { { -1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, -1.0f }, { -1.0f, -1.0f } };
    for (s32 i = 0; i < 4; i++) {
        f32 x = kSigns[i][0] * halfX;
        f32 y = kSigns[i][1] * halfY;
        quad->corners[i] = ToClip(x * c - y * s, x * s + y * c);
    }
}

// JPA's texture coordinate matrix with tiling: the quad spans 0..2 and scales about its centre, 1.
static void SetTiledUvs(SenseQuad* quad, f32 tilesU, f32 tilesV, f32 shiftV) {
    static const f32 kCorners[4][2] = { { 0.0f, 0.0f }, { 2.0f, 0.0f }, { 2.0f, 2.0f }, { 0.0f, 2.0f } };
    for (s32 i = 0; i < 4; i++) {
        quad->uvs[i][0] = tilesU * (kCorners[i][0] - 1.0f) + 1.0f;
        quad->uvs[i][1] = tilesV * (kCorners[i][1] - 1.0f - shiftV) + 1.0f;
    }
}

static void SetPlainUvs(SenseQuad* quad) {
    static const f32 kCorners[4][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
    memcpy(quad->uvs, kCorners, sizeof(kCorners));
}

static const SenseLook* MakeLook(SenseLook* look, SenseCombine combine) {
    memset(look, 0, sizeof(*look));
    look->combine = combine;
    return look;
}

// Bloom table 3 blooms everything above 0 by the cyan at density 0x30; Fast3D has no bloom, so the cyan is added.
static void DrawBloomTint(PlayState* play) {
    SenseQuads quads;
    if (!IsPoweredUp() || !BeginScreenQuads(play, &quads, NULL, 1)) {
        return;
    }
    SenseQuad quad;
    PlaceScreenQuad(&quad, TP_SCREEN_HALF_WIDTH / JPA_SIZE_UNIT, TP_SCREEN_HALF_HEIGHT / JPA_SIZE_UNIT, 1.0f, 0.0f);
    SetPlainUvs(&quad);
    f32 density = BLOOM_DENSITY / 255.0f;
    quad.color = ToAdditiveBlend(kBloomColor.r * density, kBloomColor.g * density, kBloomColor.b * density);
    AddSenseQuad(&quads, &quad);
    SenseLook look;
    DrawSenseQuads(play, &quads, MakeLook(&look, SENSE_COMBINE_FLAT));
}

static f32 GetFlashFade(f32 progress) {
    if (progress < FLASH_FADE_EDGE) {
        return progress / FLASH_FADE_EDGE;
    }
    if (progress > 1.0f - FLASH_FADE_EDGE) {
        return (1.0f - progress) / FLASH_FADE_EDGE;
    }
    return 1.0f;
}

// 0x1E3 / 0x46A: the screen times prim times zl2_2ndAlpha_sense, added; it grows (or shrinks) and fades in and out.
static void DrawFlash(PlayState* play) {
    SenseQuads quads;
    const WolfTexture* texture = GetBakedSenseTexture(SENSE_BAKE_FLASH);
    if (!sFlash.isActive || !BeginScreenQuads(play, &quads, texture, 1)) {
        return;
    }
    bool isClosing = sFlash.isClosing;
    f32 life = isClosing ? CLOSE_FLASH_LIFE : OPEN_FLASH_LIFE;
    f32 progress = MIN(sFlash.age / life, 1.0f);
    f32 endScale = isClosing ? CLOSE_FLASH_END_SCALE : OPEN_FLASH_END_SCALE;
    SenseQuad quad;
    PlaceScreenQuad(&quad, isClosing ? CLOSE_FLASH_SIZE_X : OPEN_FLASH_SIZE_X,
                    isClosing ? CLOSE_FLASH_SIZE_Y : OPEN_FLASH_SIZE_Y, 1.0f + (endScale - 1.0f) * progress,
                    sFlash.angle);
    SetPlainUvs(&quad);
    Color_RGB8 prim = isClosing ? kCloseFlashPrim : kOpenFlashPrim;
    if (isClosing && sFlash.age > CLOSE_FLASH_BLUE_HOLD) {
        f32 t = (sFlash.age - CLOSE_FLASH_BLUE_HOLD) / (CLOSE_FLASH_BLUE_END - CLOSE_FLASH_BLUE_HOLD);
        prim.b = (u8)(kCloseFlashPrim.b + (kCloseFlashPrim.r - kCloseFlashPrim.b) * MIN(t, 1.0f));
    }
    f32 amount = FLASH_BACKDROP * GetFlashFade(progress);
    quad.color = ToAdditiveBlend(prim.r * amount, prim.g * amount, prim.b * amount);
    AddSenseQuad(&quads, &quad);
    SenseLook look;
    DrawSenseQuads(play, &quads, MakeLook(&look, SENSE_COMBINE_SHADE));
}

// 0x1F2: zl2_noise2 tiled 8 by 7 over a 1000-pixel speck, (150 * texel) at texel * 100 alpha, added.
static void DrawGrain(PlayState* play) {
    SenseQuads quads;
    const WolfTexture* texture = WolfDome_GetSenseTexture(WOLF_DOME_SENSE_GRAIN);
    if (sStrength <= 0.0f || !BeginScreenQuads(play, &quads, texture, GRAIN_COUNT)) {
        return;
    }
    f32 amount = GRAIN_LEVEL * GRAIN_ALPHA / 255.0f * sStrength;
    for (s32 i = 0; i < GRAIN_COUNT; i++) {
        const GrainSpeck* speck = &sGrain[i];
        if (speck->age >= GRAIN_LIFE) {
            continue;
        }
        SenseQuad quad;
        f32 halfSize = JPA_SIZE_UNIT * GRAIN_SIZE;
        f32 c = cosf(speck->angle * BINANG_TO_RADIANS);
        f32 s = sinf(speck->angle * BINANG_TO_RADIANS);
        static const f32 kSigns[4][2] = { { -1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, -1.0f }, { -1.0f, -1.0f } };
        for (s32 corner = 0; corner < 4; corner++) {
            f32 x = kSigns[corner][0] * halfSize;
            f32 y = kSigns[corner][1] * halfSize;
            quad.corners[corner] = ToClip(speck->offsetX + x * c - y * s, x * s + y * c);
        }
        SetTiledUvs(&quad, GRAIN_TILES_U, GRAIN_TILES_V, 0.0f);
        quad.color = ToAdditiveBlend(amount, amount, amount);
        AddSenseQuad(&quads, &quad);
    }
    SenseLook look;
    DrawSenseQuads(play, &quads, MakeLook(&look, SENSE_COMBINE_GRAIN));
}

// 0x1F4: the screen times lerp(255 * (1 - strength), 255, zl2_kurowaku10), its quarter frame mirrored four ways.
static void DrawVignette(PlayState* play) {
    SenseQuads quads;
    const WolfTexture* texture = WolfDome_GetSenseTexture(WOLF_DOME_SENSE_VIGNETTE);
    if (sStrength <= 0.0f || !BeginScreenQuads(play, &quads, texture, 1)) {
        return;
    }
    SenseQuad quad;
    PlaceScreenQuad(&quad, VIGNETTE_SIZE_X, VIGNETTE_SIZE_Y, 1.0f, 0.0f);
    SetTiledUvs(&quad, VIGNETTE_TILES_U, VIGNETTE_TILES_V, VIGNETTE_SHIFT_V);
    Color_RGBA8 color = { 0, 0, 0, (u8)(255.0f * sStrength) };
    quad.color = color;
    AddSenseQuad(&quads, &quad);
    SenseLook look;
    DrawSenseQuads(play, &quads, MakeLook(&look, SENSE_COMBINE_DARKEN));
}

// TP draws bloom before the 2Dgame particles, and those in the order their emitters were made.
static void EndSenseDraw(void) {
    PlayState* play = gPlayState;
    if (play == NULL) {
        return;
    }
    RestoreSceneLook(play);
    if (!WolfDome_Load(gApi)) {
        return;
    }
    DrawWolfSensesWorld(play);
    DrawBloomTint(play);
    DrawFlash(play);
    DrawGrain(play);
    DrawVignette(play);
}

// A new stage makes a new player, whose senses start closed (daAlink_c's mWolfEyeUp starts at 0).
static void ResetSenses(void) {
    if (sAreOpen) {
        ReleaseLens();
    }
    sAreOpen = false;
    sCooldown = 0.0f;
    sStrength = 0.0f;
    sFlash.isActive = false;
    sHasSavedLook = false;
    for (s32 i = 0; i < GRAIN_COUNT; i++) {
        sGrain[i].age = GRAIN_LIFE;
    }
    ForgetWolfSensesWorld();
}

static void ForgetSenses(WOLF_SCENE_INIT_PARAMS) {
    ResetSenses();
}

void InitWolfSenses(void) {
    ResetSenses();
    SOH_REGISTER_HOOK(gApi, OnPlayerUpdate, TickSenses);
    SOH_REGISTER_HOOK(gApi, OnPlayDrawBegin, BeginSenseDraw);
    SOH_REGISTER_HOOK(gApi, OnPlayDrawEnd, EndSenseDraw);
    SOH_REGISTER_HOOK(gApi, OnSceneInit, ForgetSenses);
    InitWolfSensesWorld();
}
