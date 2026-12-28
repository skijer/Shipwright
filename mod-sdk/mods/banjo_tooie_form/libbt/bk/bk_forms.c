#include "../port/generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bk_form_hooks.h"
#include "../port/pose.h"
#include "../decomp/include/ba/flag.h"
#include "../decomp/include/ba/yaw.h"

/*
 * Banjo-Kazooie's transformations run by the BK decomp's own player engine (bk/engine): while a libbt player wears
 * one, the engine steps it against libbt's static collision and libbt reports its body, pose and sounds. The engine
 * is single-instance, like the game, so one player at a time can wear a BK transformation.
 */
#define BK_TRANSFORM_TERMITE 2
#define BK_TRANSFORM_PUMPKIN 3
#define BK_TRANSFORM_WALRUS 4
#define BK_TRANSFORM_CROC 5
#define BK_ABILITY_COUNT (LIBBK_ABILITY_WONDERWING + 1)
#define BK_FULL_HEALTH 8
#define BK_FULL_VOLUME 32767.0f
#define BK_SOUNDS_PER_STEP 32
#define VI_FRAMES_PER_SECOND 60.0f
#define MAX_VI_FRAMES_PER_STEP 15
#define BOUNDS_MESH_CAPACITY 2048
#define TRANSFORM_PAIR 1
#define MESSAGE_TRANSFORM 0xA
#define MESSAGE_HANDLED 2

typedef struct BkForm {
    int32_t transformation;
    bool isActive;
    int32_t previousStateId;
    LibBkState state;
    float bodyRadius;
    float bodyHeight;
} BkForm;

void player_getCoords(PlayerState* self, f32* position);
void func_8009C0BC(PlayerState* self, f32* position);
s32 player_getCurrentHealth(PlayerState* self);
s32 player_getMaxHealth(PlayerState* self);
void player_setCurrentHealth(PlayerState* self, s32 health);
void func_800C4208(s32 soundId, f32 pitch, s32 volume, f32* position, f32 innerRadius, f32 outerRadius);
void func_800A3538(PlayerState* self, s32 transformation);
s32 func_8009E7C8(PlayerState* self, s32 message);

static BtBanjo* bkOwner;

static const BkFormHooks* GetFormHooks(int32_t transformation)
{
    switch (transformation) {
        case BT_TRANSFORM_BK_TERMITE:
            return &bkTermiteHooks;
        case BT_TRANSFORM_BK_PUMPKIN:
            return &bkPumpkinHooks;
        case BT_TRANSFORM_BK_WALRUS:
            return &bkWalrusHooks;
        case BT_TRANSFORM_BK_CROCODILE:
            return &bkCrocodileHooks;
        default:
            LogMessage(BT_LOG_ERROR, "transformation 0x%X has no Banjo-Kazooie hooks", transformation);
            return &bkTermiteHooks;
    }
}
static bool isBkEngineReady;

bool IsBkTransformation(int32_t transformation)
{
    switch (transformation) {
        case BT_TRANSFORM_BK_TERMITE:
        case BT_TRANSFORM_BK_PUMPKIN:
        case BT_TRANSFORM_BK_WALRUS:
        case BT_TRANSFORM_BK_CROCODILE:
            return true;
        default:
            return false;
    }
}

static int32_t ToBkTransformation(int32_t transformation)
{
    switch (transformation) {
        case BT_TRANSFORM_BK_TERMITE:
            return BK_TRANSFORM_TERMITE;
        case BT_TRANSFORM_BK_PUMPKIN:
            return BK_TRANSFORM_PUMPKIN;
        case BT_TRANSFORM_BK_WALRUS:
            return BK_TRANSFORM_WALRUS;
        case BT_TRANSFORM_BK_CROCODILE:
            return BK_TRANSFORM_CROC;
        default:
            LogMessage(BT_LOG_ERROR, "transformation 0x%X is not Banjo-Kazooie's", transformation);
            return BK_TRANSFORM_TERMITE;
    }
}

bool IsInBkForm(const BtBanjo* banjo)
{
    return banjo != NULL && banjo->bkForm != NULL && banjo->bkForm->isActive;
}

bool IsBkTransformationPending(const BtBanjo* banjo)
{
    return banjo != NULL && banjo->bkForm != NULL && !banjo->bkForm->isActive;
}

/* The engine keeps every asset it is handed (and swaps animations to native order in place): it gets copies. */
static void* CopyBkAssetForEngine(int32_t assetId, int32_t* outSize)
{
    size_t size = 0;
    const uint8_t* asset = GetBkAsset(assetId, &size);
    uint8_t* copy = asset != NULL ? malloc(size) : NULL;
    if (copy == NULL) {
        *outSize = 0;
        return NULL;
    }
    memcpy(copy, asset, size);
    *outSize = (int32_t)size;
    return copy;
}

static void PrepareBkEngine(void)
{
    if (isBkEngineReady) {
        return;
    }
    LibBk_Init(CopyBkAssetForEngine);
    for (int32_t ability = 0; ability < BK_ABILITY_COUNT; ability++) {
        LibBk_SetAbilityLearned((LibBkAbility)ability, true);
    }
    isBkEngineReady = true;
}

static void SendCollision(const BkFormHooks* hooks, const float center[3])
{
    static LibBkTriangle triangles[LIBBK_TRIANGLE_MAX];
    uint32_t count = GetStaticTriangleCount();
    if (count > LIBBK_TRIANGLE_MAX) {
        count = LIBBK_TRIANGLE_MAX;
    }
    for (uint32_t index = 0; index < count; index++) {
        const BtTriangle* triangle = GetStaticTriangle(index);
        memcpy(triangles[index].vertices, triangle->vertices, sizeof(triangles[index].vertices));
        uint32_t sharedFlags = (triangle->surfaceFlags & BT_SURFACE_WATER) ? LIBBK_SURFACE_WATER : LIBBK_SURFACE_SOLID;
        triangles[index].flags = hooks->classifyTriangle != NULL ? hooks->classifyTriangle(triangle, sharedFlags)
                                                                 : sharedFlags;
    }
    LibBk_SetCollision(triangles, (int32_t)count, center);
}

static uint32_t ToBkButtons(uint16_t buttonsHeld)
{
    static const struct {
        uint16_t btButton;
        uint32_t bkButton;
    } buttonMap[] = {
        { BT_BUTTON_A, LIBBK_BUTTON_A },           { BT_BUTTON_B, LIBBK_BUTTON_B },
        { BT_BUTTON_Z, LIBBK_BUTTON_Z },           { BT_BUTTON_L, LIBBK_BUTTON_L },
        { BT_BUTTON_R, LIBBK_BUTTON_R },           { BT_BUTTON_C_UP, LIBBK_BUTTON_C_UP },
        { BT_BUTTON_C_DOWN, LIBBK_BUTTON_C_DOWN }, { BT_BUTTON_C_LEFT, LIBBK_BUTTON_C_LEFT },
        { BT_BUTTON_C_RIGHT, LIBBK_BUTTON_C_RIGHT }, { BT_BUTTON_START, LIBBK_BUTTON_START },
    };
    uint32_t bkButtons = 0;
    for (size_t index = 0; index < sizeof(buttonMap) / sizeof(buttonMap[0]); index++) {
        if (buttonsHeld & buttonMap[index].btButton) {
            bkButtons |= buttonMap[index].bkButton;
        }
    }
    return bkButtons;
}

static int32_t ConvertToViFrames(float deltaSeconds)
{
    int32_t viFrames = (int32_t)lroundf(deltaSeconds * VI_FRAMES_PER_SECOND);
    if (viFrames < 1) {
        return 1;
    }
    return viFrames > MAX_VI_FRAMES_PER_STEP ? MAX_VI_FRAMES_PER_STEP : viFrames;
}

static void PlayBkSounds(void)
{
    LibBkSound sounds[BK_SOUNDS_PER_STEP];
    int32_t count = LibBk_TakeSounds(sounds, BK_SOUNDS_PER_STEP);
    for (int32_t index = 0; index < count; index++) {
        func_800C4208(BT_BK_SOUND_BASE + sounds[index].sfxId, sounds[index].pitch,
                      (s32)(sounds[index].volume * BK_FULL_VOLUME), NULL, 0.0f, 0.0f);
    }
}

/* BK's hurts and falls take honeycombs from its own meter; the player's health pays for them instead. */
static void PassOnBkDamage(PlayerState* player)
{
    int32_t damage = BK_FULL_HEALTH - LibBk_GetItemCount(LIBBK_ITEM_HEALTH);
    if (damage <= 0) {
        return;
    }
    s32 health = player_getCurrentHealth(player) - damage;
    player_setCurrentHealth(player, health > 0 ? health : 0);
    LibBk_SetHealth(BK_FULL_HEALTH, BK_FULL_HEALTH);
}

static void FollowBkBody(PlayerState* player, const LibBkState* state)
{
    func_8009C0BC(player, (f32*)state->position);
    yaw_setIdeal(player, state->yaw);
    yaw_set(player, state->yaw);
}

static void SamplePose(const LibBkState* state, BtPose* outPose, bool* outIsPosed)
{
    BkBoneChannels* channels = malloc(sizeof(BkBoneChannels) * BT_MAX_BONES);
    *outIsPosed = false;
    if (channels == NULL) {
        return;
    }
    bool isSampled = SampleBkAnimation(state->animationId, state->animationTimer, channels);
    *outIsPosed = BuildBkPose(state->modelId, isSampled ? channels : NULL, outPose);
    free(channels);
}

/* The form's outline in its first pose: its top over the feet and its widest reach from the middle. */
static void MeasureBody(BkForm* form)
{
    BtPose* pose = malloc(sizeof(BtPose));
    BtMesh mesh = { 0 };
    mesh.capacity = BOUNDS_MESH_CAPACITY;
    mesh.triangles = malloc(sizeof(BtMeshTriangle) * BOUNDS_MESH_CAPACITY);
    form->bodyRadius = 0.0f;
    form->bodyHeight = 0.0f;
    bool isPosed = false;
    if (pose != NULL && mesh.triangles != NULL) {
        SamplePose(&form->state, pose, &isPosed);
        BuildBkMesh(form->state.modelId, isPosed ? pose : NULL, form->state.selectors, &mesh);
    }
    for (uint32_t index = 0; index < mesh.triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            const float* position = mesh.triangles[index].vertices[corner].position;
            form->bodyHeight = fmaxf(form->bodyHeight, position[1]);
            form->bodyRadius = fmaxf(form->bodyRadius, sqrtf(position[0] * position[0] + position[2] * position[2]));
        }
    }
    free(mesh.triangles);
    free(pose);
}

static void ShowBkState(BtBanjo* banjo)
{
    BkForm* form = banjo->bkForm;
    form->previousStateId = BT_BK_STATE_BASE + form->state.action;
    LibBk_GetState(&form->state);
    FollowBkBody(banjo->player, &form->state);
}

bool EnterBkForm(BtBanjo* banjo, int32_t transformation)
{
    if (!IsBkTransformation(transformation) || !IsBkRomLoaded() || (bkOwner != NULL && bkOwner != banjo)
        || bt_is_split_up()) {
        LogMessage(BT_LOG_WARNING, "transformation 0x%X is not available", transformation);
        return false;
    }
    if (banjo->bkForm == NULL) {
        banjo->bkForm = calloc(1, sizeof(BkForm));
        if (banjo->bkForm == NULL) {
            return false;
        }
    }
    float position[3];
    PlayerState* player = banjo->player;
    SetTooieTransformation(banjo, TRANSFORM_PAIR);
    player_getCoords(player, position);
    PrepareBkEngine();
    SendCollision(GetFormHooks(transformation), position);
    LibBk_SetHealth(BK_FULL_HEALTH, BK_FULL_HEALTH);
    LibBk_Spawn(position, yaw_get(player));
    LibBk_SetTransformation(ToBkTransformation(transformation));
    bkOwner = banjo;
    banjo->bkForm->transformation = transformation;
    banjo->bkForm->isActive = true;
    ShowBkState(banjo);
    MeasureBody(banjo->bkForm);
    return true;
}

void LeaveBkForm(BtBanjo* banjo)
{
    if (banjo->bkForm == NULL) {
        return;
    }
    if (banjo->bkForm->isActive) {
        FollowBkBody(banjo->player, &banjo->bkForm->state);
        SetTooieTransformation(banjo, TRANSFORM_PAIR);
        LibBk_Despawn();
    }
    free(banjo->bkForm);
    banjo->bkForm = NULL;
    if (bkOwner == banjo) {
        bkOwner = NULL;
    }
}

/* func_800F8730's message toward the pair: its sparkles play, then the BK transformation takes the pair's place. */
bool StartBkTransformation(BtBanjo* banjo, int32_t transformation)
{
    if (!IsBkRomLoaded() || (bkOwner != NULL && bkOwner != banjo) || bt_is_split_up()) {
        LogMessage(BT_LOG_WARNING, "bt_banjo_transform: transformation 0x%X is not available", transformation);
        return false;
    }
    LeaveBkForm(banjo);
    PlayerState* player = banjo->player;
    SetActiveCharacter(player);
    func_800A3538(player, TRANSFORM_PAIR);
    if (func_8009E7C8(player, MESSAGE_TRANSFORM) != MESSAGE_HANDLED) {
        return false;
    }
    banjo->bkForm = calloc(1, sizeof(BkForm));
    if (banjo->bkForm == NULL) {
        return false;
    }
    banjo->bkForm->transformation = transformation;
    return true;
}

void FinishBkTransformation(BtBanjo* banjo)
{
    if (!IsBkTransformationPending(banjo) || baflag_isTrue(banjo->player, BA_FLAG_1B_TRANSFORMING)) {
        return;
    }
    int32_t transformation = banjo->bkForm->transformation;
    free(banjo->bkForm);
    banjo->bkForm = NULL;
    EnterBkForm(banjo, transformation);
}

void StepBkForm(BtBanjo* banjo, const BtInput* input, float deltaSeconds)
{
    BtView view;
    bt_banjo_get_view(banjo, &view);
    LibBkInput bkInput = { 0 };
    bkInput.stickX = input->stickX;
    bkInput.stickY = input->stickY;
    bkInput.heldButtons = ToBkButtons(input->buttonsHeld);
    memcpy(bkInput.cameraPosition, view.position, sizeof(bkInput.cameraPosition));
    memcpy(bkInput.cameraPitchYawRoll, view.rotation, sizeof(bkInput.cameraPitchYawRoll));
    bkInput.viFrames = ConvertToViFrames(deltaSeconds);
    const BkFormHooks* hooks = GetFormHooks(banjo->bkForm->transformation);
    SendCollision(hooks, banjo->bkForm->state.position);
    LibBk_SetBodyScale(GetPlayerBodyScale(banjo->player));
    if (hooks->beforeStep != NULL) {
        hooks->beforeStep(banjo, &bkInput);
    }
    LibBk_Update(&bkInput);
    PlayBkSounds();
    PassOnBkDamage(banjo->player);
    ShowBkState(banjo);
    if (hooks->afterStep != NULL) {
        hooks->afterStep(banjo, &banjo->bkForm->state);
    }
}

void GetBkFormState(const BtBanjo* banjo, BtPlayerState* outState)
{
    const BkForm* form = banjo->bkForm;
    const LibBkState* state = &form->state;
    memcpy(outState->position, state->position, sizeof(outState->position));
    memcpy(outState->velocity, state->velocity, sizeof(outState->velocity));
    outState->facingYaw = state->yaw;
    outState->stateId = BT_BK_STATE_BASE + state->action;
    outState->previousStateId = form->previousStateId;
    outState->health = player_getCurrentHealth(banjo->player);
    outState->maxHealth = player_getMaxHealth(banjo->player);
    outState->transformation = form->transformation;
    outState->animationId = state->animationId;
    outState->animationProgress = state->animationTimer;
    outState->isGrounded = state->isGrounded;
}

bool GetBkFormPose(const BtBanjo* banjo, BtPose* outPose)
{
    bool isPosed = false;
    SamplePose(&banjo->bkForm->state, outPose, &isPosed);
    return isPosed;
}

/* baModel_draw: the model stands at the player's feet plus its displacement, turned and scaled about them. */
void GetBkFormModelTransform(const BtBanjo* banjo, BtModelTransform* outTransform)
{
    const LibBkState* state = &banjo->bkForm->state;
    memset(outTransform, 0, sizeof(*outTransform));
    outTransform->rotation[0] = state->modelPitch;
    outTransform->rotation[1] = state->modelYaw;
    outTransform->rotation[2] = state->modelRoll;
    for (int32_t axis = 0; axis < 3; axis++) {
        outTransform->pivot[axis] = state->modelOffset[axis];
        outTransform->offset[axis] = -state->modelOffset[axis];
    }
    outTransform->scale = state->modelScale;
    for (int32_t channel = 0; channel < 4; channel++) {
        outTransform->tintColor[channel] = 1.0f;
    }
    ComposeModelMatrix(outTransform);
    ScaleAboutFeet(outTransform, GetPlayerBodyScale(banjo->player));
}

bool GetBkFormMesh(const BtBanjo* banjo, BtMesh* outMesh)
{
    const LibBkState* state = &banjo->bkForm->state;
    outMesh->triangleCount = 0;
    GetBkFormModelTransform(banjo, &outMesh->transform);
    if (!state->isModelVisible) {
        return false;
    }
    BtPose* pose = malloc(sizeof(BtPose));
    if (pose == NULL) {
        return false;
    }
    bool isPosed = false;
    SamplePose(state, pose, &isPosed);
    bool isBuilt = BuildBkMesh(state->modelId, isPosed ? pose : NULL, state->selectors, outMesh);
    free(pose);
    return isBuilt;
}

/* The game's body sphere, sized to the form's outline: it reaches the top of the form and its widest point. */
uint32_t GetBkFormHitSpheres(const BtBanjo* banjo, BtHitSphere* outSpheres, uint32_t capacity)
{
    const BkForm* form = banjo->bkForm;
    if (capacity == 0) {
        return 0;
    }
    float scale = GetPlayerBodyScale(banjo->player) * form->state.modelScale;
    float radius = form->bodyRadius * scale;
    float height = form->bodyHeight * scale;
    outSpheres[0].hitType = BT_HIT_NONE;
    memcpy(outSpheres[0].position, form->state.position, sizeof(outSpheres[0].position));
    outSpheres[0].position[1] += fmaxf(height - radius, radius);
    outSpheres[0].radius = radius;
    const BkFormHooks* hooks = GetFormHooks(form->transformation);
    if (hooks->appendHitSpheres == NULL) {
        return 1;
    }
    return 1 + hooks->appendHitSpheres(banjo, &form->state, outSpheres + 1, capacity - 1);
}

void SetBkFormPosition(BtBanjo* banjo, const float position[3])
{
    LibBk_SetPosition(position);
    ShowBkState(banjo);
}

void SetBkFormFacing(BtBanjo* banjo, float facingYaw)
{
    LibBk_SetYaw(facingYaw);
    ShowBkState(banjo);
}

void HurtBkForm(BtBanjo* banjo, const float sourcePosition[3])
{
    LibBk_Hurt(sourcePosition);
    /* bt_banjo_hurt costs no health: refill the honeycomb the engine's hurt took before PassOnBkDamage sees it. */
    LibBk_SetHealth(BK_FULL_HEALTH, BK_FULL_HEALTH);
}

bool IsBkFormChilledByWater(const BtBanjo* banjo)
{
    const BkForm* form = banjo->bkForm;
    if (GetFormHooks(form->transformation)->isColdProof) {
        return false;
    }
    return form->state.isInWater && !form->state.isUnderwater;
}

bool TouchBkFormTurboTrainers(BtBanjo* banjo, float durationSeconds)
{
    return IsInBkForm(banjo) && LibBk_TouchTurboTrainers(durationSeconds);
}

bool IsBkFormInTurboTrainers(const BtBanjo* banjo)
{
    return IsInBkForm(banjo) && LibBk_GetTurboSeconds() > 0.0f;
}

bool bt_is_transformation_available(int32_t transformation)
{
    if (IsBkTransformation(transformation)) {
        return IsBkRomLoaded();
    }
    return IsTooieTransformation(transformation);
}
