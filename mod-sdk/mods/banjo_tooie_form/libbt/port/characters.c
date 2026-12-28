#include "generated/entrypoints.h"

#include "port.h"
#include "../decomp/include/ba/flag.h"
#include "../decomp/include/ba/key.h"
#include "../decomp/include/ba/shoes.h"
#include "../decomp/include/ba/statetimer.h"
#include "../decomp/include/ba/stick.h"
#include "../decomp/include/bs/state.h"
#include "../decomp/include/ba/roll.h"
#include "../decomp/include/ba/yaw.h"
#include "../decomp/include/core2/1E66990.h"
#include "../decomp/include/core2/1E6B900.h"
#include "../decomp/include/core2/1E6F080.h"
#include "../decomp/include/core2/1E72EA0.h"
#include "../decomp/include/core2/1E79FD0.h"
#include "../decomp/include/core2/1E7D460.h"
#include "../decomp/include/ba/drone.h"
#include "../decomp/include/core2/1E75710.h"
#include "../decomp/include/core2/1E75920.h"
#include "../decomp/include/core2/1E76360.h"
#include "../decomp/include/core2/1E77A20.h"
#include "../decomp/include/core2/1E7BFA0.h"
#include "../decomp/include/core2/1ECD170.h"
#include "../decomp/include/core2/1ECE0B0.h"
#include "../decomp/include/core2/1E76500.h"

/*
 * The game's character manager (core2/1ECE0B0) reduced to what the player asks it: a table of
 * player instances indexed by PlayerState.unk184, the index of the one being stepped and the
 * split-up status.
 */
#define CHARACTER_SLOT_COUNT 8
#define NO_ACTIVE_CHARACTER 0xFFFFFFFFu

s32 func_8008EF3C(PlayerState* self, s32 unused);
s32 func_8008E974(PlayerState* self);
s32 _bsjump_entrypoint_16(PlayerState* self);

static PlayerState* characters[CHARACTER_SLOT_COUNT];
static u32 activeCharacter = NO_ACTIVE_CHARACTER;
/* D_801354DC: who holds the controller. The game also calls it the active character; libbt steps every instance in turn. */
static u32 controlledCharacter = NO_ACTIVE_CHARACTER;
static SPLITUP_STATUS splitStatus = SPLIT_STATE_NOTSPLIT;

bool RegisterCharacter(PlayerState* player)
{
    for (s32 index = 0; index < CHARACTER_SLOT_COUNT; index++) {
        if (characters[index] == NULL) {
            characters[index] = player;
            player->unk184 = index;
            if (controlledCharacter == NO_ACTIVE_CHARACTER) {
                controlledCharacter = index;
            }
            return true;
        }
    }
    return false;
}

void UnregisterCharacter(PlayerState* player)
{
    if (player->unk184 < 0 || player->unk184 >= CHARACTER_SLOT_COUNT) {
        return;
    }
    characters[player->unk184] = NULL;
    ReleasePlayerCamera(player->unk184);
    if (activeCharacter == (u32)player->unk184) {
        activeCharacter = NO_ACTIVE_CHARACTER;
    }
    if (controlledCharacter == (u32)player->unk184) {
        controlledCharacter = NO_ACTIVE_CHARACTER;
    }
}

void SetActiveCharacter(PlayerState* player)
{
    activeCharacter = player != NULL ? (u32)player->unk184 : NO_ACTIVE_CHARACTER;
}

PlayerState* character_getPlayerState(s32 index)
{
    return character_getPlayerStateBounded(index);
}

PlayerState* character_getPlayerStateBounded(s32 index)
{
    if (index < 0 || index >= CHARACTER_SLOT_COUNT) {
        return NULL;
    }
    return characters[index];
}

s32 character_existsAtIndex(s32 index)
{
    return character_getPlayerStateBounded(index) != NULL;
}

u32 character_getActiveIndex(void)
{
    return activeCharacter;
}

TransformationId character_getTransform(s32 index)
{
    PlayerState* player = character_getPlayerStateBounded(index);
    return player != NULL ? player_getTransformation(player) : 0;
}

s32 character_getTransformBit(s32 index)
{
    return 1 << ((character_getTransform(index) + 0x1F) & 0x1F);
}

s32 character_includedInTransformMask(s32 index, AllowedTransformation transformationType)
{
    return (character_getTransformBit(index) & transformationType) ? 1 : 0;
}

s32 character_isStable(s32 index)
{
    PlayerState* player = character_getPlayerStateBounded(index);
    return player != NULL ? player_isStable(player) : 0;
}

void character_getCoords(s32 index, f32 position[3])
{
    PlayerState* player = character_getPlayerStateBounded(index);
    if (player != NULL) {
        player_getCoords(player, position);
    }
}

s32 character_getMaxCharacters(void)
{
    return CHARACTER_SLOT_COUNT;
}

SPLITUP_STATUS bs_getSplitStatus(void)
{
    return splitStatus;
}

void func_800F911C(s32 status)
{
    splitStatus = status;
}

s32 func_800F65D0(s32 index)
{
    return (u32)index == activeCharacter;
}

/* True while nothing (cutscene, menu, possession) has taken control away from the player. */
int func_800F6774(u32 index)
{
    return 1;
}

/* Movement category of the current state; decompiled from core2/1ECD170. */
s32 func_800F3ED0(PlayerState* self)
{
    BanjoStateId state = bs_getCurrentState(self);
    if (baflag_isTrue(self, BA_FLAG_1B_TRANSFORMING)) {
        return 0xD;
    }
    if (baflag_isTrue(self, BA_FLAG_17_FIRST_PERSON_VIEW)) {
        return 4;
    }
    switch (func_8009CBDC(self, state)) {
        case 9:
            return 0xA;
        case 0x12:
            return 0xC;
        case 0x13:
            return 0xE;
        case 8:
            return 9;
        case 0xA:
            return 5;
        default:
            break;
    }
    if (baflag_isTrue(self, BA_FLAG_9)) {
        return 1;
    }
    if (func_8009E674(self, 0x80)) {
        switch (_bashoes_entrypoint_1(self)) {
            case SHOETYPE_TURBO_TRAINER:
                return 6;
            case SHOETYPE_CLAW_CLAMBER:
                return 0x10;
            case SHOETYPE_SPRINGY_STEP:
                return 0xF;
            default:
                return 0;
        }
    }
    switch (state) {
        case 0xE:
        case 0x34:
        case 0x3C:
        case 0x3F:
        case BS_STATE_41_FALL_DEATH:
        case 0x44:
        case 0x120:
            return 1;
        case BS_STATE_1A_WONDERWING_START:
        case BS_STATE_1B_WONDERWING_IDLE:
        case BS_STATE_1C_WONDERWING_WALK:
        case BS_STATE_1D_WONDERWING_JUMP:
        case BS_STATE_1E_WONDERWING_EXIT:
        case 0xA4:
        case 0xA5:
            return 3;
        case BS_STATE_8_TTROT_JUMP:
        case 0x15:
        case BS_STATE_16_TTROT_WALK:
        case BS_STATE_17_TTROT_EXIT:
        case 0x45:
            return bastatetimer_isActive(self, BA_STATE_TIMER_ID_3_TURBO_TALON) ? 6 : 8;
        case 0xB:
            return 2;
        default:
            return func_8008EF3C(self, 0) != 0 ? 0xB : 0;
    }
}

/* Airborne category of the current state; decompiled from core2/1ECD170. */
s32 func_800F40EC(PlayerState* self)
{
    BanjoStateId state = bs_getCurrentState(self);
    if (player_getTransformation(self) == TRANSFORM_C_SUB) {
        bool isDeepWater = func_80096544(self) && (player_getWaterHeight(self) - player_getGroundHeight(self)) >= 50.0f;
        if (!isDeepWater) {
            return 0;
        }
    }
    if (func_8009CA70(self, state, 1) || func_8009CA70(self, state, 0x40000)) {
        return 1;
    }
    if (state == BS_STATE_5_JUMP) {
        return _bsjump_entrypoint_16(self) ? 1 : 0;
    }
    return func_8009CA70(self, state, 2) ? 2 : 0;
}

s32 func_800F6D24(s32 index)
{
    return func_8008E124(characters[index]);
}

/* Whether the player is pressing anything: buttons, or the stick out of its dead zone. */
int func_800F8004(s32 index)
{
    PlayerState* player = characters[index];
    bool isPressingButton = bakey_getBitfield(player) != 0 || bakey_func_80091964(player) != 0;
    bool isMovingStick = bastick_func_8009F1A4(player) != 0 || bastick_func_8009EEF8(player) != 0;
    return isPressingButton && isMovingStick;
}

/* core2/1ECD170: whether the player may pick an egg type with R. */
s32 func_800F424C(PlayerState* self)
{
    if (self->unk17C == 0) {
        return 0;
    }
    if (func_8009E674(self, 4) != 0 || func_8009E674(self, 0x2000) != 0) {
        return 0;
    }
    if (func_8008E124(self) != 0 || func_8008E974(self) == 0) {
        return 0;
    }
    if (func_800F8004(self->unk184) != 0) {
        return 0;
    }
    if (func_8008DAA8(self) != 0) {
        return 1;
    }
    s32 activeIndex = (s32)character_getActiveIndex();
    if (activeIndex == -1) {
        return 1;
    }
    bool isClockworkActive = character_getTransform(activeIndex) == TRANSFORM_11_CLOCKWORK;
    return !(isClockworkActive && func_800F6D24(activeIndex) != 0);
}

s32 func_800F693C(s32 index)
{
    return func_8008DD70(characters[index]);
}

int func_800F6720(s32 index)
{
    PlayerState* player = characters[index];
    return func_8009E71C(player, 9) != 0 || func_8008DE74(player) != 0;
}

s32 func_800F7C0C(s32 index, s32 message, f32 value)
{
    func_8009ACF4(characters[index], value);
    return func_8009E7C8(characters[index], message);
}

void func_800A4030(PlayerState* self);
void func_800A380C(PlayerState* self);

/* core2/1ECD170: puts a player down at position as a warp does, settling everything that tracks where it was. */
void func_800F452C(PlayerState* self, f32* position)
{
    func_8009C0BC(self, position);
    func_80095C94(self);
    func_800A10A0(self);
    func_800A4030(self);
    func_800A4B08(self);
    func_800A380C(self);
}

/* The pair stands as a drone waiting for Clockwork Kazooie (drone mode 0xE); she bursts once it is not. */
#define DRONE_FLAG 8
#define DRONE_WAITING_FOR_CLOCKWORK 0xE

s32 func_800F7180(s32 index)
{
    PlayerState* player = characters[index];
    if (func_8009E674(player, DRONE_FLAG) != 0) {
        return _badrone_entrypoint_3(player) == DRONE_WAITING_FOR_CLOCKWORK;
    }
    return 0;
}

void func_800F7CF4(s32 index, s32 message, f32* position)
{
    func_8009AD44(characters[index], position);
    func_8009E7C8(characters[index], message);
}

/* Holding a button while moving the stick: the player is busy and a clockwork egg will not hatch into it. */
int func_800F8088(s32 index)
{
    PlayerState* player = characters[index];
    return bakey_getBitfield(player) != 0 && bastick_func_8009F1A4(player) != 0;
}

s32 func_800F7B9C(s32 index, u32 message)
{
    return func_8009E7C8(characters[index], message);
}

void player_getCoords_Dupe(PlayerState* self, f32* position)
{
    player_getCoords(self, position);
}

void func_80092D9C(PlayerState* self, f32 position[3]);
void func_80092DC0(PlayerState* self, f32 position[3]);
void func_80092E5C(PlayerState* self, f32 position[3]);

static f32 GetEyeHeight(PlayerState* self)
{
    switch (player_getTransformation(self)) {
        case TRANSFORM_2_SNOWBALL:
        case TRANSFORM_6_BEE:
            return 85.0f;
        case TRANSFORM_F_DETONATOR:
            return 90.0f;
        case TRANSFORM_7_WASHINGMACHINE:
        case TRANSFORM_10_VAN:
        case TRANSFORM_12_TREXSMALL:
            return 130.0f;
        case TRANSFORM_E_GOLDENGOLIATH:
            return 575.0f;
        case TRANSFORM_C_SUB:
            return 45.0f;
        case TRANSFORM_11_CLOCKWORK:
            return 40.0f;
        case TRANSFORM_13_TREXLARGE:
            return 400.0f;
        case TRANSFORM_B_KAZOOIE:
            return 55.0f;
        case TRANSFORM_1_BK:
            if (func_800F40EC(self) == 2 || func_800F6720(self->unk184) != 0) {
                return 70.0f;
            }
            return 100.0f;
        default:
            return 100.0f;
    }
}

/* core2/1ECD170: a point on the player the camera and spawned things attach to. */
void func_800F3BD0(PlayerState* self, s32 point, f32 position[3])
{
    switch (point) {
        case 1:
            func_80092D44(self, position);
            return;
        case 2:
            func_80092E5C(self, position);
            return;
        case 3:
            func_80092C00(self, position);
            return;
        case 4:
            func_80092C24(self, position);
            return;
        case 5:
            player_getCoords(self, position);
            position[1] += GetEyeHeight(self);
            return;
        case 6:
            func_80092C48(self, position);
            return;
        case 7:
            func_80092DC0(self, position);
            return;
        case 8:
            func_8009C188(self, position);
            return;
        case 9:
            func_80092D9C(self, position);
            return;
        default:
            player_getCoords_Dupe(self, position);
            return;
    }
}

void func_800F3E84(PlayerState* self, f32 rotation[3])
{
    rotation[0] = func_8009BFCC(self);
    rotation[1] = yaw_get(self);
    rotation[2] = baroll_get(self);
}

bool IsControlledCharacter(const PlayerState* player)
{
    return controlledCharacter == (u32)player->unk184;
}

/* core2/1ECE0B0: hands the controller to a character, and its viewport with it (func_800A91A8). */
void func_800F80D8(u32 index)
{
    controlledCharacter = index;
}

void func_800F8128(s32 index)
{
    func_800F80D8(index);
}

void func_800F8268(s32 index, s32 arg1, s32 arg2)
{
    func_800A38F0(characters[index], arg1, arg2);
}

void func_800F82D4(s32 index, s32 lock)
{
    func_800F457C(characters[index], lock);
}

/* core2/1ECD170: 0 releases the newest lock on the player's control, anything else pushes one. */
void func_800F457C(PlayerState* self, s32 lock)
{
    if (lock == 0) {
        func_8009CCA4(self);
        return;
    }
    func_8009CCFC(self, lock);
}
