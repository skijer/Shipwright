#ifndef MARIO_HOST_H
#define MARIO_HOST_H

// A game function's own address, to compare with an actor's: a plain declaration gives the mod's jump to it.
#ifdef _WIN32
#define MARIO_GAME_FUNCTION __declspec(dllimport)
#else
#define MARIO_GAME_FUNCTION
#endif

#ifdef S2H_MOD
#include "global.h"
#include "2s2h/ModApi/ModApi.h"
#include "2s2h/ModApi/ModMenu/ModUI.h"
#include "soh_api_names.h"

void func_80836988(Player* player, PlayState* play);

#define SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU S2H_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU
#define MARIO_RANDO_SECTION "Rando"
#define MARIO_RANDO_SIDEBAR_CVAR "gSettings.Menu.RandoSidebarSection"
#define MARIO_RANDO_CVAR_PREFIX "gRando.ModOptions."
#define MARIO_PLAYER_SPEED(player) ((player)->speedXZ)
#define MARIO_SCENE_ID(play) ((play)->sceneId)
#define MARIO_IDENTITY_MTX gIdentityMtx
#define MARIO_GET_ITEM_ENTRY S2HGetItemEntry
#define MARIO_SETUP_OPA(gfxCtx) Gfx_SetupDL25_Opa(gfxCtx)
#define MARIO_FINALIZE_MATRIX(gfxCtx) Matrix_Finalize(gfxCtx)
#define MARIO_STORE_MATRIX(mtx) Matrix_ToMtx(mtx)
#define MARIO_ROTATE_X(radians) Matrix_RotateXF(radians, MTXMODE_APPLY)
#define MARIO_ROTATE_Z(radians) Matrix_RotateZF(radians, MTXMODE_APPLY)
#define MARIO_ROTATE_X_BINANG(binang) Matrix_RotateXS(binang, MTXMODE_APPLY)
#define MARIO_ROTATE_Y_BINANG(binang) Matrix_RotateYS(binang, MTXMODE_APPLY)
#define MARIO_ROTATE_Z_BINANG(binang) Matrix_RotateZS(binang, MTXMODE_APPLY)
#define MARIO_SETUP_XLU(gfxCtx) Gfx_SetupDL25_Xlu(gfxCtx)
#define MARIO_ALLOC_GFX(gfxCtx, size) GRAPH_ALLOC(gfxCtx, size)
#define MARIO_STATE1_GETTING_ITEM PLAYER_STATE1_400
#define MARIO_STATE1_IN_ITEM_CS PLAYER_STATE1_10000000
#define MARIO_STATE1_HURT PLAYER_STATE1_4000000
#define MARIO_STAND_STILL(play, player) func_80836988(player, play)
#define MARIO_STATE1_SWIMMING PLAYER_STATE1_8000000
#define MARIO_ITEM_BUTTON_DRIGHT 5
#define MARIO_IS_RANDO (gSaveContext.save.shipSaveInfo.saveType == SAVETYPE_RANDO)
#define MARIO_PLAYER_HEALTH (gSaveContext.save.saveInfo.playerData.health)
#define MARIO_HAS_DOUBLE_DEFENSE (gSaveContext.save.saveInfo.playerData.doubleDefense != 0)
#define MARIO_PLAYER_RUPEES (gSaveContext.save.saveInfo.playerData.rupees)
#define MARIO_GIVEN_MODEL(player) ((player)->getItemDrawIdPlusOne)
#define MARIO_ITEM_HEART ITEM_RECOVERY_HEART
#define MARIO_ITEM_RUPEE_GOLD ITEM_RUPEE_HUGE
#define MARIO_DROP_RUPEE_GOLD ITEM00_RUPEE_HUGE
#define MARIO_MODEL_RUPEE_GOLD GID_RUPEE_HUGE
#define MARIO_DROP_IS_BLINKED_OUT(drop) (((drop)->unk14E & (drop)->unk150) != 0)
#define MARIO_PLAYER_HEALTH_CAPACITY (gSaveContext.save.saveInfo.playerData.healthCapacity)
#define MARIO_ITEM_BUTTON_DLEFT 6
#define MARIO_ITEM_BUTTON_DDOWN 7
#define MARIO_ITEM_BUTTON_DUP 8
#define MARIO_GAMEPLAY_KEEP GAMEPLAY_KEEP
#define MARIO_ITEM_BUTTON_C_RIGHT EQUIP_SLOT_C_RIGHT
#define MARIO_HOST_NAME "2Ship"
#define MARIO_EQUIPPED_ITEM(button)                                                                  \
    (((button) > EQUIP_SLOT_C_RIGHT) ? DPAD_GET_CUR_FORM_BTN_ITEM((button)-MARIO_ITEM_BUTTON_DRIGHT) \
                                     : BUTTON_ITEM_EQUIP(0, button))
#define MARIO_FIRST_ACTOR(play, category) ((play)->actorCtx.actorLists[category].first)
#define MARIO_PLAY_SFX(sfxId) Audio_PlaySfx(sfxId)
#define MARIO_PLAYER_SFX(player, sfxId) Player_PlaySfx(player, sfxId)
#define MARIO_OCARINA_INSTRUMENT OCARINA_INSTRUMENT_PIANO
#define MARIO_GLYPH_A "\xB0"
#define MARIO_GLYPH_B "\xB1"
#define MARIO_GLYPH_C "\xB2"
#define MARIO_GLYPH_Z "\xB5"
#define MARIO_ITEM_HIDE_FROM_PAUSE S2H_ITEM_HIDE_FROM_KALEIDO
#define MARIO_AT_DAMAGE(collider) ((collider)->elem.atDmgInfo)
#define MARIO_ATTACK_CYLINDER_INIT(dmgFlags, damage, radius, height, yShift)                                           \
    {                                                                                                                  \
        { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },                 \
            { ELEM_MATERIAL_UNK2, { dmgFlags, 0x00, damage }, { 0, 0, 0 }, ATELEM_ON | ATELEM_SFX_NORMAL, ACELEM_NONE, \
              OCELEM_NONE },                                                                                           \
        {                                                                                                              \
            radius, height, yShift, {                                                                                  \
                0, 0, 0                                                                                                \
            }                                                                                                          \
        }                                                                                                              \
    }
// The game looks a hit up by the highest flag, so each blow leads with the one it should count as.
#define MARIO_DMG_PUNCH (DMG_SWORD | DMG_GORON_PUNCH)
#define MARIO_DMG_POUND (DMG_GORON_POUND | DMG_SWORD | DMG_GORON_PUNCH)
#define MARIO_DMG_STOMP DMG_SWORD
#define MARIO_DMG_SHELL DMG_GORON_PUNCH
#define MARIO_DMG_CAP (DMG_NORMAL_ARROW | DMG_ZORA_BOOMERANG)
#define MARIO_DMG_FIRE DMG_FIRE_ARROW
#define MARIO_DMG_ICE DMG_ICE_ARROW
#define MARIO_DMG_LIGHT DMG_LIGHT_ARROW
#define MARIO_DMG_SUN 0
// Majora's Mask has no slingshot; Deku Link's bubble is its small shot.
#define MARIO_DMG_WATER DMG_DEKU_BUBBLE
#define MARIO_FONT_HEADER "interface/nes_font_static/nes_font_static.h"
#define MARIO_HOST_ASSETS_HEADER "assets/2s2h_assets.h"
#define MARIO_SETUP_OVERLAY(gfx) Gfx_SetupDL39_Ptr(gfx)
#define MARIO_DPAD_ALPHA s16
#define MARIO_DPAD_ALPHAS(play)                                                                                       \
    {                                                                                                                 \
        &(play)->interfaceCtx.shipInterface.dpad.dUpAlpha, &(play)->interfaceCtx.shipInterface.dpad.dLeftAlpha,       \
            &(play)->interfaceCtx.shipInterface.dpad.dDownAlpha, &(play)->interfaceCtx.shipInterface.dpad.dRightAlpha \
    }
#define MARIO_IS_MAP_PAGE_OPEN(play)                                                                      \
    ((play)->pauseCtx.state == PAUSE_STATE_MAIN && (play)->pauseCtx.mainState == PAUSE_MAIN_STATE_IDLE && \
     (play)->pauseCtx.pageIndex == PAUSE_MAP)
#define MARIO_KALEIDO_HEADER "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
#define MARIO_PAGE_TURN_TIMER pageSwitchInputTimer
// From Link's build to Mario's: only the adult is taller.
#define MARIO_LINK_HANDS_SCALE 1.0f
#define MARIO_PLATE_COLOR \
    { 66, 62, 44, 255 }
#define MARIO_CLEAR_PAUSE_STICK(pause) ((pause)->stickAdjX = (pause)->stickAdjY = 0)
#define MARIO_UPDATE_AIM(play, player) Player_UpdateCustomAimingRotation(play, player, &(play)->state.input[0])
void Player_UpdateCustomAimingRotation(PlayState* play, Player* player, Input* input);
int16_t OTRGetRectDimensionFromLeftEdge(float v);
int16_t OTRGetRectDimensionFromRightEdge(float v);
#else
#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "soh/ModApi/ModApi.h"
#include "soh/ModApi/ModMenu/ModUI.h"

void func_80839FFC(Player* player, PlayState* play);

#define MARIO_RANDO_SECTION "Randomizer"
#define MARIO_RANDO_SIDEBAR_CVAR "gSettings.Menu.RandomizerSidebarSection"
#define MARIO_RANDO_CVAR_PREFIX "gRandoSettings.Mods."
#define MARIO_PLAYER_SPEED(player) ((player)->linearVelocity)
#define MARIO_SCENE_ID(play) ((play)->sceneNum)
#define MARIO_IDENTITY_MTX gMtxClear
#define MARIO_GET_ITEM_ENTRY GetItemEntry
#define MARIO_SETUP_OPA(gfxCtx) Gfx_SetupDL_25Opa(gfxCtx)
#define MARIO_FINALIZE_MATRIX(gfxCtx) MATRIX_NEWMTX(gfxCtx)
#define MARIO_STORE_MATRIX(mtx) MATRIX_TOMTX(mtx)
#define MARIO_ROTATE_X(radians) Matrix_RotateX(radians, MTXMODE_APPLY)
#define MARIO_ROTATE_Z(radians) Matrix_RotateZ(radians, MTXMODE_APPLY)
#define MARIO_ROTATE_X_BINANG(binang) Matrix_RotateX(BINANG_TO_RAD((s16)(binang)), MTXMODE_APPLY)
#define MARIO_ROTATE_Y_BINANG(binang) Matrix_RotateY(BINANG_TO_RAD((s16)(binang)), MTXMODE_APPLY)
#define MARIO_ROTATE_Z_BINANG(binang) Matrix_RotateZ(BINANG_TO_RAD((s16)(binang)), MTXMODE_APPLY)
#define MARIO_SETUP_XLU(gfxCtx) Gfx_SetupDL_25Xlu(gfxCtx)
#define MARIO_ALLOC_GFX(gfxCtx, size) Graph_Alloc(gfxCtx, size)
#define MARIO_STATE1_GETTING_ITEM PLAYER_STATE1_GETTING_ITEM
#define MARIO_STATE1_IN_ITEM_CS PLAYER_STATE1_IN_ITEM_CS
#define MARIO_STATE1_HURT PLAYER_STATE1_DAMAGED
#define MARIO_STAND_STILL(play, player) func_80839FFC(player, play)
#define MARIO_STATE1_SWIMMING PLAYER_STATE1_IN_WATER
#define MARIO_ITEM_BUTTON_DUP 4
#define MARIO_IS_RANDO IS_RANDO
#define MARIO_PLAYER_HEALTH (gSaveContext.health)
#define MARIO_HAS_DOUBLE_DEFENSE (gSaveContext.isDoubleDefenseAcquired != 0)
#define MARIO_PLAYER_RUPEES (gSaveContext.rupees)
#define MARIO_GIVEN_MODEL(player) ((player)->unk_862)
#define MARIO_ITEM_HEART ITEM_HEART
#define MARIO_ITEM_RUPEE_GOLD ITEM_RUPEE_GOLD
#define MARIO_DROP_RUPEE_GOLD ITEM00_RUPEE_ORANGE
#define MARIO_MODEL_RUPEE_GOLD GID_RUPEE_GOLD
#define MARIO_DROP_IS_BLINKED_OUT(drop) (((drop)->unk_156 & (drop)->unk_158) != 0)
#define MARIO_PLAYER_HEALTH_CAPACITY (gSaveContext.healthCapacity)
#define MARIO_ITEM_BUTTON_DDOWN 5
#define MARIO_ITEM_BUTTON_DLEFT 6
#define MARIO_ITEM_BUTTON_DRIGHT 7
#define MARIO_GAMEPLAY_KEEP OBJECT_GAMEPLAY_KEEP
#define MARIO_ITEM_BUTTON_C_RIGHT 3
#define MARIO_HOST_NAME "Ship of Harkinian"
#define MARIO_EQUIPPED_ITEM(button) (gSaveContext.equips.buttonItems[button])
#define MARIO_FIRST_ACTOR(play, category) ((play)->actorCtx.actorLists[category].head)
#define MARIO_PLAY_SFX(sfxId) Sfx_PlaySfxCentered(sfxId)
#define MARIO_PLAYER_SFX(player, sfxId) Player_PlaySfx(&(player)->actor, sfxId)
#define MARIO_OCARINA_INSTRUMENT OCARINA_INSTRUMENT_HARP
#define MARIO_GLYPH_A "\x9F"
#define MARIO_GLYPH_B "\xA0"
#define MARIO_GLYPH_C "\xA1"
#define MARIO_GLYPH_Z "\xA4"
#define MARIO_ITEM_HIDE_FROM_PAUSE SOH_ITEM_HIDE_FROM_KALEIDO
#define MARIO_AT_DAMAGE(collider) ((collider)->info.toucher)
#define MARIO_ATTACK_CYLINDER_INIT(dmgFlags, damage, radius, height, yShift)                                  \
    {                                                                                                         \
        { COLTYPE_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },             \
            { ELEMTYPE_UNK2, { dmgFlags, 0x00, damage }, { 0, 0, 0 }, TOUCH_ON | TOUCH_SFX_NORMAL, BUMP_NONE, \
              OCELEM_NONE },                                                                                  \
        {                                                                                                     \
            radius, height, yShift, {                                                                         \
                0, 0, 0                                                                                       \
            }                                                                                                 \
        }                                                                                                     \
    }
// The game looks a hit up by the highest flag, so each blow leads with the one it should count as.
#define MARIO_DMG_PUNCH (DMG_SLASH_KOKIRI | DMG_SLASH_MASTER)
#define MARIO_DMG_POUND (DMG_SLASH_MASTER | DMG_HAMMER_JUMP)
#define MARIO_DMG_STOMP DMG_SLASH_MASTER
#define MARIO_DMG_SHELL DMG_SLASH_MASTER
#define MARIO_DMG_CAP (DMG_BOOMERANG | DMG_ARROW_NORMAL)
#define MARIO_DMG_FIRE DMG_ARROW_FIRE
#define MARIO_DMG_ICE DMG_ARROW_ICE
#define MARIO_DMG_LIGHT DMG_ARROW_LIGHT
// Sun switches answer only the mirror's ray. Never join it to another flag: enemies read just the highest one.
#define MARIO_DMG_SUN DMG_MIR_RAY
#define MARIO_DMG_WATER DMG_SLINGSHOT
#define MARIO_FONT_HEADER "textures/nes_font_static/nes_font_static.h"
#define MARIO_HOST_ASSETS_HEADER "soh_assets.h"
#define MARIO_SETUP_OVERLAY(gfx) Gfx_SetupDL_39Ptr(gfx)
#define MARIO_DPAD_ALPHA u16
#define MARIO_DPAD_ALPHAS(play)                                                                                      \
    {                                                                                                                \
        &(play)->interfaceCtx.dpadUpAlpha, &(play)->interfaceCtx.dpadLeftAlpha, &(play)->interfaceCtx.dpadDownAlpha, \
            &(play)->interfaceCtx.dpadRightAlpha                                                                     \
    }
#define MARIO_PAUSE_STATE_OPEN 6
#define MARIO_IS_MAP_PAGE_OPEN(play)                                                                \
    ((play)->pauseCtx.state == MARIO_PAUSE_STATE_OPEN && (play)->pauseCtx.pageIndex == PAUSE_MAP && \
     (play)->pauseCtx.unk_1E4 == 0)
#define MARIO_KALEIDO_HEADER "overlays/misc/ovl_kaleido_scope/z_kaleido_scope.h"
#define MARIO_PAGE_TURN_TIMER pageSwitchTimer
#define MARIO_LINK_HANDS_SCALE (LINK_IS_ADULT ? 0.68f : 1.0f)
#define MARIO_PLATE_COLOR \
    { 60, 66, 88, 255 }
#define MARIO_CLEAR_PAUSE_STICK(pause) ((void)(pause))
#define MARIO_UPDATE_AIM(play, player) func_8084ABD8(play, player, true, 0)
s16 func_8084ABD8(PlayState* play, Player* player, s32 isAimingWeapon, s16 yawOffset);
int16_t OTRGetRectDimensionFromLeftEdge(float v);
int16_t OTRGetRectDimensionFromRightEdge(float v);
#endif

#endif
