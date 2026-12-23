// Per-game names: this source builds for Ship of Harkinian and, with S2H_MOD, for 2Ship.
#ifndef WOLF_HOST_H
#define WOLF_HOST_H

#ifdef S2H_MOD
#include "global.h"
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "z64items.h"
#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/bridge/resourcebridge.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef S2H_MOD
#ifdef _MSC_VER
// The SDK lets C call undeclared functions; an OoT name that Majora's Mask lacks must fail the build instead.
#pragma warning(error : 4013)
#endif
#include "2s2h/ModApi/ModApi.h"
#include "2s2h/ModApi/ModMenu/ModUI.h"
#include "soh_api_names.h"
// The SDK's same-contract OoT names on MM: player states, renamed members, ids, GetItemEntry, Player_SetupAction.
#include "z64oot_names.h"

#define WOLF_IS_MM 1
#define WOLF_FIRST_ACTOR(play, category) ((play)->actorCtx.actorLists[category].first)
#define WOLF_IS_RANDO (gSaveContext.save.shipSaveInfo.saveType == SAVETYPE_RANDO)

#define WOLF_PLAYER_SPEED(player) ((player)->speedXZ)
#define WOLF_ACTOR_SPEED(actor) ((actor)->speed)
#define WOLF_PLAYER_VIEW_MODE(player) ((player)->unk_AA5)
#define WOLF_HEALTH (gSaveContext.save.saveInfo.playerData.health)
#define WOLF_HEALTH_CAPACITY (gSaveContext.save.saveInfo.playerData.healthCapacity)
#define WOLF_VIEW_AT(view) ((view).at)

// Hook signatures: MM passes the scene's spawn and the updated player, and asks whether to draw vanilla.
#define WOLF_SCENE_INIT_PARAMS s16 sceneNum, s8 spawnNum
#define WOLF_PLAYER_UPDATE_PARAMS Player* updatedPlayer
#define WOLF_ACTOR_DRAW_PARAMS Actor* actor, bool* drawVanilla
#define WOLF_REGISTER_ACTOR_DRAW(api, id, callback) SOH_REGISTER_HOOK_FOR_ID(api, ShouldActorDraw, id, callback)
#define WOLF_ACTOR_DRAW_HOOK_NAME "ShouldActorDraw"
#define WOLF_INSTANT_TRANSFORM_CVAR "gEnhancements.Masks.FastTransformation"

// Majora's Mask's textbox button glyphs.
#define WOLF_GLYPH_A "\xB0"
#define WOLF_GLYPH_B "\xB1"
#define WOLF_GLYPH_C "\xB2"
#define WOLF_GLYPH_Z "\xB5"

#define WOLF_IDENTITY_MTX gIdentityMtx
#define WOLF_MIRRORED_WORLD_CVAR "gModes.MirroredWorld.State"
#define WOLF_MIRROR_PROJECTION(view) ((view)->shipMirrorProjectionPtr)
// Door_Ana's type bits: 0x100 and 0x200 hide the grotto, 0x300 is a visible scene exit.
#define WOLF_IS_HIDDEN_GROTTO(actor) \
    (((actor)->params & 0x300) == 0x100 || ((actor)->params & 0x300) == 0x200)

// z_player.c's own functions, which no header declares: OoT's names for them follow.
s32 Player_SetAction(PlayState* play, Player* player, PlayerActionFunc actionFunc, s32 arg3);
bool Player_UpdateUpperBody(Player* player, PlayState* play);
s32 func_80836F10(PlayState* play, Player* player);
#define func_80843E64 func_80836F10
#define func_80077D10 Lib_GetControlStickData
#define EffectSsKiraKiraInitParams EffectSsKirakiraInitParams
#define SurfaceType_GetSfx SurfaceType_GetSfxOffset

// Combat and damage: the Player's knockback, restart and get-item fields, and its actions by role.
#define WOLF_KNOCKBACK_TYPE(player) ((player)->unk_B75)
#define WOLF_KNOCKBACK_SPEED(player) ((player)->unk_B78)
#define WOLF_KNOCKBACK_Y_VELOCITY(player) ((player)->unk_B7C)
#define WOLF_KNOCKBACK_YAW(player) ((player)->unk_B76)
#define WOLF_IS_RESTART_DAMAGE(player) ((player)->unk_D6A != 0)
#define WOLF_SINK_DEPTH(player) ((player)->unk_AB8)
#define WOLF_FAIRY_ACTOR(player) ((player)->tatlActor)
#define WOLF_GET_ITEM_DRAW_ID(player) ((player)->getItemDrawIdPlusOne)
#define WOLF_CHEST_OPEN_STATE(chest) ((chest)->unk_1EC)
#define WOLF_FLOOR_MATERIAL SurfaceType_GetMaterial
#define WOLF_SFX_LAND NA_SE_PL_LAND_GROUND
#define WOLF_COLLIDER_ELEM(collider) ((collider).elem)
#define WOLF_AT_DAMAGE(collider) ((collider).elem.atDmgInfo)
#define WOLF_AC_HIT_ELEM(collider) ((collider).elem.acHitElem)
#define WOLF_COLLIDER_MATERIAL(collider) ((collider).base.colMaterial)
#define WOLF_COL_MATERIAL_METAL COL_MATERIAL_METAL
// MM multiplies an attack's damage by the enemy's table entry, OoT reads the entry alone: TP's 2, 4, 8 halve to
// OoT's sword-slash entries.
#define WOLF_HIT_DAMAGE_DIVISOR 2
#define WOLF_ATTACK_CYLINDER_INIT                                                                                     \
    {                                                                                                                 \
        { COL_MATERIAL_HIT8, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_TYPE_1, COLSHAPE_CYLINDER },              \
            { ELEM_MATERIAL_UNK0, { 0xFFCFFFFF, 0x00, 0x04 }, { 0x00000000, 0x00, 0x00 }, ATELEM_ON | ATELEM_SFX_NORMAL, \
              ACELEM_NONE, OCELEM_NONE },                                                                             \
        {                                                                                                             \
            20, 30, 0, { 0, 0, 0 }                                                                                    \
        }                                                                                                             \
    }
void Player_Action_20(Player* player, PlayState* play);
void Player_Action_21(Player* player, PlayState* play);
void Player_Action_25(Player* player, PlayState* play);
void Player_Action_36(Player* player, PlayState* play);
void Player_Action_61(Player* player, PlayState* play);
void Player_Action_65(Player* player, PlayState* play);
void Player_Action_82(Player* player, PlayState* play);
void Player_Action_83(Player* player, PlayState* play);
#define WOLF_ACTION_SMALL_DAMAGE Player_Action_20
#define WOLF_ACTION_LARGE_DAMAGE Player_Action_21
#define WOLF_ACTION_MIDAIR Player_Action_25
#define WOLF_ACTION_KNOB_DOOR Player_Action_36
#define WOLF_ACTION_SWIM_DAMAGE Player_Action_61
#define WOLF_ACTION_GET_ITEM Player_Action_65
#define WOLF_ACTION_FROZEN Player_Action_82
#define WOLF_ACTION_ELECTRIFIED Player_Action_83

// World: OoT's wall flags, surface queries, dust, push and matrix helpers under their MM names.
#define WALL_FLAG_LADDER WALL_FLAG_1
#define WALL_FLAG_CLIMBABLE WALL_FLAG_3
#define WALL_FLAG_GRABBABLE WALL_FLAG_6
// MM has no crawlspaces: its player never reads OoT's crawl hole bits.
#define WALL_FLAG_CRAWLSPACE 0
#define func_80041DE4 SurfaceType_CheckWallFlag0
#define func_80041EA4 SurfaceType_GetFloorProperty
#define func_8002843C func_800B0F80
#define func_8002DFA4 func_800B72F8
#define func_800F4138 Audio_PlaySfx_AtPosWithSyncedFreqAndVolume
#define SkinMatrix_SetTranslateRotateYXZScale SkinMatrix_SetScaleRotateYRPTranslate
#define SkinMatrix_SetRotateAxis SkinMatrix_SetRotateAroundVec
#define Matrix_MtxFToYXZRotS Matrix_MtxFToYXZRot
static inline void Play_TriggerVoidOut(PlayState* play) {
    func_80169EFC(play);
    Scene_SetExitFade(play);
}
#else
#include "soh/ResourceManagerHelpers.h"
#include "soh/ModApi/ModApi.h"
#include "soh/ModApi/ModMenu/ModUI.h"

#define WOLF_IS_MM 0
#define WOLF_FIRST_ACTOR(play, category) ((play)->actorCtx.actorLists[category].head)
#define WOLF_IS_RANDO IS_RANDO

#define WOLF_PLAYER_SPEED(player) ((player)->linearVelocity)
#define WOLF_ACTOR_SPEED(actor) ((actor)->speedXZ)
#define WOLF_PLAYER_VIEW_MODE(player) ((player)->unk_6AD)
#define WOLF_HEALTH (gSaveContext.health)
#define WOLF_HEALTH_CAPACITY (gSaveContext.healthCapacity)
#define WOLF_VIEW_AT(view) ((view).lookAt)

#define WOLF_SCENE_INIT_PARAMS int16_t sceneNum
#define WOLF_PLAYER_UPDATE_PARAMS void
#define WOLF_ACTOR_DRAW_PARAMS Actor* actor, PlayState* play, bool* drawVanilla
#define WOLF_REGISTER_ACTOR_DRAW(api, id, callback) SOH_REGISTER_HOOK_FOR_ID(api, OnActorDraw, id, callback)
#define WOLF_ACTOR_DRAW_HOOK_NAME "OnActorDraw"
#define WOLF_INSTANT_TRANSFORM_CVAR "gEnhancements.Forms.InstantTransform"

#define WOLF_GLYPH_A "\x9F"
#define WOLF_GLYPH_B "\xA0"
#define WOLF_GLYPH_C "\xA1"
#define WOLF_GLYPH_Z "\xA4"

#define WOLF_IDENTITY_MTX gMtxClear
#define WOLF_MIRRORED_WORLD_CVAR "gEnhancements.MirroredWorld"
#define WOLF_MIRROR_PROJECTION(view) ((view)->projectionFlippedPtr)
#define WOLF_IS_HIDDEN_GROTTO(actor) (((actor)->params & 0x300) != 0)

void Player_SetupAction(PlayState* play, Player* player, PlayerActionFunc actionFunc, s32 flags);
void func_80839FFC(Player* player, PlayState* play);
s32 Player_UpdateUpperBody(Player* player, PlayState* play);
s32 func_80843E64(PlayState* play, Player* player);
void Player_SetTurnAroundCamera(PlayState* play, s32 camItemType);

#define WOLF_KNOCKBACK_TYPE(player) ((player)->knockbackType)
#define WOLF_KNOCKBACK_SPEED(player) ((player)->knockbackSpeed)
#define WOLF_KNOCKBACK_Y_VELOCITY(player) ((player)->knockbackYVelocity)
#define WOLF_KNOCKBACK_YAW(player) ((player)->knockbackRot)
#define WOLF_IS_RESTART_DAMAGE(player) ((player)->unk_A86 != 0)
#define WOLF_SINK_DEPTH(player) ((player)->unk_6C4)
#define WOLF_FAIRY_ACTOR(player) ((player)->naviActor)
#define WOLF_GET_ITEM_DRAW_ID(player) ((player)->unk_862)
#define WOLF_CHEST_OPEN_STATE(chest) ((chest)->unk_1F4)
#define WOLF_FLOOR_MATERIAL SurfaceType_GetSfx
#define WOLF_SFX_LAND NA_SE_PL_LAND
#define WOLF_COLLIDER_ELEM(collider) ((collider).info)
#define WOLF_AT_DAMAGE(collider) ((collider).info.toucher)
#define WOLF_AC_HIT_ELEM(collider) ((collider).info.acHitInfo)
#define WOLF_COLLIDER_MATERIAL(collider) ((collider).base.colType)
#define WOLF_COL_MATERIAL_METAL COLTYPE_METAL
#define WOLF_HIT_DAMAGE_DIVISOR 1
#define WOLF_ATTACK_CYLINDER_INIT                                                                         \
    {                                                                                                     \
        { COLTYPE_HIT8, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_TYPE_1, COLSHAPE_CYLINDER },       \
            { ELEMTYPE_UNK0, { 0xFFCFFFFF, 0x00, 0x04 }, { 0x00000000, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NORMAL, \
              BUMP_NONE, OCELEM_NONE },                                                                   \
        {                                                                                                 \
            20, 30, 0, { 0, 0, 0 }                                                                        \
        }                                                                                                 \
    }
void Player_Action_8084370C(Player* player, PlayState* play);
void Player_Action_8084377C(Player* player, PlayState* play);
void Player_Action_8084411C(Player* player, PlayState* play);
void Player_Action_80845EF8(Player* player, PlayState* play);
void Player_Action_8084E30C(Player* player, PlayState* play);
void Player_Action_8084E6D4(Player* player, PlayState* play);
void Player_Action_8084FB10(Player* player, PlayState* play);
void Player_Action_8084FBF4(Player* player, PlayState* play);
#define WOLF_ACTION_SMALL_DAMAGE Player_Action_8084370C
#define WOLF_ACTION_LARGE_DAMAGE Player_Action_8084377C
#define WOLF_ACTION_MIDAIR Player_Action_8084411C
#define WOLF_ACTION_KNOB_DOOR Player_Action_80845EF8
#define WOLF_ACTION_SWIM_DAMAGE Player_Action_8084E30C
#define WOLF_ACTION_GET_ITEM Player_Action_8084E6D4
#define WOLF_ACTION_FROZEN Player_Action_8084FB10
#define WOLF_ACTION_ELECTRIFIED Player_Action_8084FBF4
#endif

// z_player.c's ModApi additions, alike in both games.
s32 Player_TryTakeoverInteraction(PlayState* play, Player* player);
s32 Player_IsDrivenByGame(PlayState* play, Player* player);
void Player_Action_SlideOnSlope(Player* player, PlayState* play);

#endif
