#include "wolf_internal.h"
#include "wolf_carry.h"
#include "wolf_damage.h"
#include "wolf_poe.h"
#include "wolf_skills.h"
#include "wolf_transform.h"
#if WOLF_IS_MM
#include "z64logic.h"
#endif

const SOHModApi* gApi;
WolfState gWolf;
bool gIsWolf;
bool gAssetsLoaded;
SkinnedModel gWolfModel;
ColliderCylinder gAttackCylinder;
bool gAttackReady;
f32 gEmerge = 1.0f;
WolfPartner* gPartner;
bool gIsPartnerCalled;
s16 gPartnerSpawnDelay;

static WolfInput ReadInput(Player* player, PlayState* play);
static void WolfProcAction(Player* player, PlayState* play);
static void TakeOver(PlayState* play, Player* player);
static void Release(PlayState* play, Player* player);
static void PlaceBodyParts(Player* player);
static WolfBody GetPlayerBody(Player* player);
static bool CanOwnPlayer(PlayState* play, Player* player, const WolfInput* in);
static void ResumeControl(PlayState* play, WolfBody* body);
static void UpdateGameDriven(PlayState* play, WolfBody* body, const WolfInput* in);
static void ApplyMotion(Player* player);
static void UpdateWolf(PlayState* play, Player* player);
static void EnterWolf(PlayState* play, Player* player);
static void ExitWolf(PlayState* play, Player* player);
static void DarkenBody(Actor* actor, PlayState* play, Color_RGBA8* grayscale);
static void DrawWolfBody(WOLF_ACTOR_DRAW_PARAMS);
static void MuteLinkVoice(Actor* actor, int32_t kind, uint16_t* sfxId, bool* handled);
static int32_t KeepForWolf(PlayState* play, Player* player);
static void RegisterMenu(void);
static void RunEveryFrame(WOLF_PLAYER_UPDATE_PARAMS);
static void ForgetScene(WOLF_SCENE_INIT_PARAMS);
static void DrawCrystalGetItem(PlayState* play, GetItemEntry* entry);
static void RegisterCrystal(void);
static uint16_t ResolveWolfEquipment(int32_t equipType, uint16_t value);
static bool AllowsWolfItem(uint16_t item, const char* customKey);
static void RegisterWolfForm(void);

static const SOHModRequirements sRequirements = { sizeof(SOHModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const SOHFormActionOverride sActions[] = {
    { SOH_PLAYER_ACTION_ROLL, KeepForWolf },        { SOH_PLAYER_ACTION_MELEE, KeepForWolf },
    { SOH_PLAYER_ACTION_SPIN_CHARGE, KeepForWolf }, { SOH_PLAYER_ACTION_ZTARGET_A, KeepForWolf },
    { SOH_PLAYER_ACTION_SHIELD, KeepForWolf },
};

static const SOHCustomItemRandomizer sCrystalLogic = {
    sizeof(SOHCustomItemRandomizer), 0, SOH_CUSTOM_ITEM_TYPE_ITEM, 0, 1, WOLF_CRYSTAL_KEY, WOLF_CRYSTAL_KEY, "",
};

static WolfInput ReadInput(Player* player, PlayState* play) {
    WolfInput in = { 0 };
    Input* input = &play->state.input[0];
    u32 blockers = PLAYER_STATE1_LOADING | PLAYER_STATE1_TALKING | PLAYER_STATE1_DEAD | PLAYER_STATE1_GETTING_ITEM |
                   PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_CLIMBING_LEDGE | PLAYER_STATE1_HANGING_OFF_LEDGE |
                   PLAYER_STATE1_FIRST_PERSON | PLAYER_STATE1_CLIMBING_LADDER | PLAYER_STATE1_IN_ITEM_CS |
                   PLAYER_STATE1_IN_CUTSCENE | PLAYER_STATE1_ON_HORSE;
    f32 stickMagnitude;

    if (!CanWolfSwim()) {
        blockers |= PLAYER_STATE1_IN_WATER;
    }
    func_80077D10(&stickMagnitude, &in.stickYaw, input);
    in.stickValue = MIN(stickMagnitude / STICK_RANGE, 1.0f);
    in.moveYaw = (s16)(Camera_GetInputDirYaw(GET_ACTIVE_CAM(play)) + in.stickYaw);
    in.blocked = (player->stateFlags1 & blockers) != 0;
    in.aPress = !in.blocked && CHECK_BTN_ALL(input->press.button, BTN_A);
    in.bPress = !in.blocked && CHECK_BTN_ALL(input->press.button, BTN_B);
    in.bHeld = !in.blocked && CHECK_BTN_ALL(input->cur.button, BTN_B);
    return in;
}

// Vanilla reads the C buttons and offers doors, chests and talk only from inside an action func; while the
// howl's ocarina is out the item buttons are notes, as in Player_Action_8084E3C4, which never reads them.
static void WolfProcAction(Player* player, PlayState* play) {
    if (!(player->stateFlags2 & PLAYER_STATE2_OCARINA_PLAYING)) {
        Player_UpdateUpperBody(player, play);
    }
    ClaimWolfCarryTargets(play, player);
    if (player->actionFunc == WolfProcAction && IsFreeProc(gWolf.proc)) {
        // wolf_ledge climbs: vanilla's ledge handler needs a climb type of 2 or more, recomputed every frame.
        player->ledgeClimbType = PLAYER_LEDGE_CLIMB_NONE;
        Player_TryTakeoverInteraction(play, player);
    }
}

static void TakeOver(PlayState* play, Player* player) {
    if (player->actionFunc != WolfProcAction) {
        Player_SetupAction(play, player, WolfProcAction, 0);
    }
    gWolf.ownsPlayer = true;
}

static void Release(PlayState* play, Player* player) {
    if (gWolf.ownsPlayer && player->actionFunc == WolfProcAction) {
        func_80839FFC(player, play);
    }
    gWolf.ownsPlayer = false;
    SwitchProc(PROC_WOLF_GAME_DRIVEN);
}

static void PlaceBodyParts(Player* player) {
    f32 scale = RenderScale();
    f32 floorY = player->actor.world.pos.y;
    Vec3f center = player->actor.world.pos;
    center.y += BODY_HEIGHT * scale * BODY_CENTER;
    for (s32 i = 0; i < PLAYER_BODYPART_MAX; i++) {
        player->bodyPartsPos[i] = center;
    }
    player->bodyPartsPos[PLAYER_BODYPART_L_FOOT].y = floorY;
    player->bodyPartsPos[PLAYER_BODYPART_R_FOOT].y = floorY;
    player->bodyPartsPos[PLAYER_BODYPART_HEAD].y = floorY + HEAD_HEIGHT * scale;
    player->actor.focus.pos = player->bodyPartsPos[PLAYER_BODYPART_HEAD];
    PlaceFeet(&player->actor);
}

static WolfBody GetPlayerBody(Player* player) {
    WolfBody body = { 0 };
    body.actor = &player->actor;
    body.player = player;
    body.focus = player->focusActor;
    body.isParallel = (player->stateFlags1 & PLAYER_STATE1_PARALLEL) != 0;
    body.parallelYaw = player->parallelYaw;
    return body;
}

static bool CanOwnPlayer(PlayState* play, Player* player, const WolfInput* in) {
    return !in->blocked && !Player_IsDrivenByGame(play, player);
}

static void ResumeControl(PlayState* play, WolfBody* body) {
    TakeOver(play, body->player);
    gWolf.moveYaw = body->player->yaw;
    gWolf.shapeYaw = body->actor->shape.rot.y;
    gWolf.speedF = MAX(0.0f, ToTpSpeed(WOLF_PLAYER_SPEED(body->player)));
    StartFromCurrentPace(body);
}

// While the game drives the player (water, ladders, doors, talk, a knockback) the wolf only mirrors its pace.
static void UpdateGameDriven(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (gWolf.proc == PROC_WOLF_DAMAGE) {
        if (IsAnimDone() || body->player->invincibilityTimer <= 0) {
            SwitchProc(PROC_WOLF_GAME_DRIVEN);
        }
        return;
    }
    // A module proc started while the game drives (chest, item get, talk, door) runs until it hands back.
    if (gWolf.proc == PROC_WOLF_MODULE) {
        gWolf.moduleProc->update(play, body, in);
        if (gWolf.proc == PROC_WOLF_MODULE) {
            return;
        }
    }
    if (CanOwnPlayer(play, body->player, in)) {
        ResumeControl(play, body);
        return;
    }
    gWolf.speedF = ToTpSpeed(fabsf(WOLF_PLAYER_SPEED(body->player)));
    gWolf.maxSpeed = NOP_MAX_SPEED;
    gWolf.shapeYaw = body->actor->shape.rot.y;
    SetBlendMoveAnim(body, -1.0f);
}

// The engine integrates next frame what the procs decided this one, in OoT units under the wolf's own gravity.
static void ApplyMotion(Player* player) {
    WOLF_PLAYER_SPEED(player) = TpSpeed(gWolf.speedF);
    player->yaw = gWolf.moveYaw;
    ApplyActorMotion(&player->actor);
    LimitWolfWaterPlunge(player);
    // Without MIDAIR func_8083AA10 reads leaving the ground as walking off a ledge and installs Link's fall.
    player->stateFlags3 |= PLAYER_STATE3_MIDAIR;
}

static void UpdateWolf(PlayState* play, Player* player) {
    if (!gAssetsLoaded) {
        return;
    }
    SetVoiceEmitter(&player->actor);
    PlaceBodyParts(player);
    WolfBody body = GetPlayerBody(player);
    WolfInput in = ReadInput(player, play);
    UpdateTimers();

    WolfDamageClaim damage = ClaimWolfDamage(play, &body, &in);
    if (damage == WOLF_DAMAGE_TAKES_OVER) {
        TakeOver(play, player);
    }
    // Player_HandleSlopes installs Link's slide outside any action func; the wolf slides its own way, so it keeps
    // going.
    if (gWolf.ownsPlayer && !in.blocked && player->actionFunc == Player_Action_SlideOnSlope) {
        TakeOver(play, player);
    }
    if (gWolf.ownsPlayer && (player->actionFunc != WolfProcAction || in.blocked)) {
        Release(play, player);
    }
    if (damage == WOLF_DAMAGE_FOLLOWS_GAME) {
        FinishWolfFrame(play, &body, &in);
        return;
    }

    if (gWolf.ownsPlayer) {
        StepWolf(play, &body, &in);
        ApplyMotion(player);
    } else {
        UpdateGameDriven(play, &body, &in);
    }
    FinishWolfFrame(play, &body, &in);
}

void ResetWolfState(void) {
    s32 clipIndex[WANM_COUNT];
    memcpy(clipIndex, gWolf.clipIndex, sizeof(clipIndex));
    memset(&gWolf, 0, sizeof(gWolf));
    memcpy(gWolf.clipIndex, clipIndex, sizeof(clipIndex));
    gWolf.proc = PROC_WOLF_GAME_DRIVEN;
    gWolf.atnDir = DIR_NONE;
    gWolf.maxSpeed = NOP_MAX_SPEED;
    gWolf.gravity = TP_WOLF_GRAVITY;
    gWolfModel.hasPose = false;
    if (gAssetsLoaded) {
        SetDoubleAnim(0.0f, NOP_IDLE_ANM_SPEED, NOP_WALK_ANM_SPEED, WANM_WAIT, WANM_WALK_A, 0.0f);
    }
}

static void EnterWolf(PlayState* play, Player* player) {
    LoadAssets();
    ResetWolfState();
    gIsWolf = true;
    gEmerge = 1.0f;
    if (WolfTransform_IsArriving()) {
        TakeOver(play, player);
        WolfTransform_BeginWolfHalf(play, player);
    }
}

static void ExitWolf(PlayState* play, Player* player) {
    if (gWolf.ownsPlayer && player != NULL) {
        Release(play, player);
    }
    gIsWolf = false;
    gWolf.attackActive = false;
    gEmerge = 1.0f;
    if (player == NULL) {
        return;
    }
    player->actor.shape.shadowDraw = ActorShadow_DrawFeet;
    if (WolfTransform_IsLeaving()) {
        WolfTransform_BeginLinkHalf(play, player);
    }
}

static void DarkenBody(Actor* actor, PlayState* play, Color_RGBA8* grayscale) {
    u8 darkness = WolfTransform_GetDarkness();
    if (darkness == 0) {
        return;
    }
    grayscale->r = 0;
    grayscale->g = 0;
    grayscale->b = 0;
    grayscale->a = darkness;
}

static void DrawWolfBody(WOLF_ACTOR_DRAW_PARAMS) {
    if (!gIsWolf || !gAssetsLoaded) {
        return;
    }
    Player* player = (Player*)actor;
    *drawVanilla = false;
    DrawDome(gPlayState, actor);
    if (WOLF_PLAYER_VIEW_MODE(player) == 0 || WOLF_PLAYER_VIEW_MODE(player) == 3) {
        DrawWolfMesh(gPlayState, &player->actor);
    }
}

static void MuteLinkVoice(Actor* actor, int32_t kind, uint16_t* sfxId, bool* handled) {
    if (gIsWolf && kind == SOH_ACTOR_SFX_VOICE) {
        *handled = true;
    }
}

static int32_t KeepForWolf(PlayState* play, Player* player) {
    return SOH_FORM_ACTION_BLOCKED;
}

static void DrawRandomizerHeading(void) {
    ModUI_SeparatorText("Randomizer");
}

static void DrawConfigHeading(void) {
    ModUI_SeparatorText("Config");
}

static void DrawSkillButtonsHeading(void) {
    ModUI_SeparatorText("Skill Buttons");
}

// The id finds the callback, so it must be unique among every mod's widgets.
static void AddHeading(WolfMenuColumn column, const char* id, SOHModMenuCallback draw) {
    SOHModMenuWidget heading = MakeWolfMenuWidget(column, SOH_MOD_MENU_CUSTOM, id);

    heading.onChange = draw;
    gApi->RegisterMenuWidget(&heading);
}

static void RegisterFormWidgets(void) {
    static const char* const crystalModes[] = { "Transform", "Call partner" };
    static const char* const midnaModes[] = { "With Midna", "Without Midna" };
    SOHModMenuWidget widget = MakeWolfMenuWidget(WOLF_MENU_CONFIG, SOH_MOD_MENU_COMBOBOX, "Shadow Crystal");

    widget.cvar = "gMods.WolfLink.CrystalMode";
    widget.values = crystalModes;
    widget.valueCount = ARRAY_COUNT(crystalModes);
    widget.tooltip = "Transform: the crystal turns Link into the wolf. Call partner: the crystal calls the wolf to "
                     "follow and fight beside Link, and sends it away again.";
    gApi->RegisterMenuWidget(&widget);
    widget.label = "Midna";
    widget.cvar = "gMods.WolfLink.Midna";
    widget.values = midnaModes;
    widget.valueCount = ARRAY_COUNT(midnaModes);
    widget.tooltip = "As in Twilight Princess. With Midna she rides the wolf, and holding B opens her binding field: "
                     "release to leap at every enemy caught in it. Without Midna, a charged B is a spin attack.";
    gApi->RegisterMenuWidget(&widget);
}

static void RegisterMenu(void) {
    if (!SOH_MOD_API_HAS(gApi, RegisterMenuSidebar) || !SOH_MOD_API_HAS(gApi, RegisterMenuWidget)) {
        return;
    }
    gApi->RegisterMenuSidebar(WOLF_MENU_SECTION, WOLF_MENU_SIDEBAR, WOLF_MENU_PAGE_CVAR, WOLF_MENU_COLUMN_COUNT);
    AddHeading(WOLF_MENU_RANDOMIZER, "wolf_link.heading.randomizer", DrawRandomizerHeading);
    RegisterWolfSkillPoolMenu();
    AddHeading(WOLF_MENU_CONFIG, "wolf_link.heading.config", DrawConfigHeading);
    RegisterFormWidgets();
    AddHeading(WOLF_MENU_CONFIG, "wolf_link.heading.skill_buttons", DrawSkillButtonsHeading);
    RegisterWolfSkillButtonMenu();
    RegisterWolfSaveEditor();
}

static void RunEveryFrame(WOLF_PLAYER_UPDATE_PARAMS) {
    if (gPlayState != NULL) {
        SetVoiceEmitter(&GET_PLAYER(gPlayState)->actor);
        UpdateWolfPoes(gPlayState);
    }
    WolfTransform_Update();
    UpdatePartnerPresence();
}

static void ForgetScene(WOLF_SCENE_INIT_PARAMS) {
    gAttackReady = false;
    WolfEffects_ForgetTrail();
    gPartner = NULL;
    gPartnerSpawnDelay = PARTNER_SPAWN_DELAY;
    ForgetWolfPoes();
    WolfTransform_Forget();
    ResetWolfState();
}

bool CanUseShadowCrystal(Player* player, PlayState* play) {
    bool isChangingForm = gIsWolf || GetCrystalMode() == CRYSTAL_TRANSFORMS;
    return (player->actor.bgCheckFlags & BG_ON_GROUND) &&
           !(player->stateFlags1 & (PLAYER_STATE1_IN_WATER | PLAYER_STATE1_FIRST_PERSON | PLAYER_STATE1_IN_CUTSCENE)) &&
           !WolfTransform_IsActive() && !(isChangingForm && WolfTransform_IsWatched(play, player));
}

// Without the wolf's clips the form still switches, at once.
void UseShadowCrystal(PlayState* play, Player* player) {
    if (!gIsWolf && GetCrystalMode() == CRYSTAL_CALLS_PARTNER) {
        TogglePartner();
        return;
    }
    gIsPartnerCalled = false;
    bool isStarted = gIsWolf ? WolfTransform_StartToLink(play, player) : WolfTransform_StartToWolf(play, player);
    if (!isStarted) {
        WolfTransform_ToggleFormInstantly();
    }
}

static void DrawCrystalGetItem(PlayState* play, GetItemEntry* entry) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Matrix_Scale(CRYSTAL_GET_ITEM_SCALE, CRYSTAL_GET_ITEM_SCALE, CRYSTAL_GET_ITEM_SCALE, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sCrystalDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void RegisterCrystal(void) {
    SOHCustomItemDefinition crystal = Z64Items_Define(WOLF_CRYSTAL_KEY, sIconTex, sNameTex);

    crystal.displayName = "Shadow Crystal";
    Z64Items_SetButtons(&crystal, SOH_CUSTOM_ITEM_C_BUTTON | SOH_CUSTOM_ITEM_DPAD);
    crystal.flags |= SOH_CUSTOM_ITEM_INSTANT;
    Z64Items_SetPlacement(&crystal, WOLF_CRYSTAL_PAGE, WOLF_CRYSTAL_SLOT, WOLF_CRYSTAL_WHEEL_PRIORITY);
#if WOLF_IS_MM
    // MM's transformation masks are forms too: the wolf comes from Link's own shape and goes back to it.
    static const char* const sCrystalForms[] = { S2H_FORM_KEY_HUMAN, WOLF_FORM_KEY };
    Z64Items_SetAllowedForms(&crystal, sCrystalForms, ARRAY_COUNT(sCrystalForms));
#endif
    crystal.getItemEntry.drawFunc = DrawCrystalGetItem;
    Z64Items_SetTextbox(&crystal, "You got the %rShadow Crystal%w!&A shard of twilight that&"
                                  "remembers the shape of a&beast.^Use it with %y" WOLF_GLYPH_C "%w to take the form&"
                                  "of a wolf, and again to be&yourself.");
    Z64Items_SetPauseText(&crystal, "%rShadow Crystal&%wPress %y" WOLF_GLYPH_C "%w to become a wolf. As a&"
                                    "wolf: %y" WOLF_GLYPH_B "%w bites, %y" WOLF_GLYPH_C "%w dashes, %y" WOLF_GLYPH_C
                                    "%w with %y" WOLF_GLYPH_Z "%w&hops aside.");
    Z64Items_SetCanUse(&crystal, CanUseShadowCrystal);
    Z64Items_SetAction(&crystal, UseShadowCrystal, NULL);
    Z64Items_SetLogic(&crystal, &sCrystalLogic);
    Z64Items_Register(gApi, &crystal);
}

static uint16_t ResolveWolfEquipment(int32_t equipType, uint16_t value) {
    switch (equipType) {
        case EQUIP_TYPE_SWORD:
            return EQUIP_VALUE_SWORD_NONE;
        case EQUIP_TYPE_SHIELD:
            return EQUIP_VALUE_SHIELD_NONE;
        case EQUIP_TYPE_TUNIC:
            return EQUIP_VALUE_TUNIC_KOKIRI;
        case EQUIP_TYPE_BOOTS:
            return EQUIP_VALUE_BOOTS_KOKIRI;
        default:
            return value;
    }
}

static bool AllowsWolfItem(uint16_t item, const char* customKey) {
    return false;
}

static void RegisterWolfForm(void) {
    SOHFormDefinition wolf = { 0 };

    wolf.structSize = sizeof(wolf);
    wolf.key = WOLF_FORM_KEY;
    wolf.label = "Wolf Link";
    wolf.kind = SOH_FORM_KIND_LINK;
    wolf.item = WOLF_CRYSTAL_KEY;
    wolf.actions = sActions;
    wolf.actionCount = ARRAY_COUNT(sActions);
    wolf.resolveEquipment = ResolveWolfEquipment;
    wolf.allowsButtonItem = AllowsWolfItem;
    wolf.onEnter = EnterWolf;
    wolf.onExit = ExitWolf;
    wolf.update = UpdateWolf;
#if !WOLF_IS_MM
    // 2Ship's form registry has no voice of the form's own for the ocarina's notes.
    wolf.singOcarinaNote = SingWolfHowlNote;
#endif
    gApi->RegisterForm(&wolf);
}

#if WOLF_IS_MM
// MM's randomizer logic lets the wolf's bite stand in for a weapon once the seed holds the crystal.
static void GrantWolfLogic(void) {
    static const Z64LogicSource sCrystal = { WOLF_CRYSTAL_KEY };
    static const char* const sBiting[] = { "CanHitSwitch", "CanAttack", "CanDamage", NULL };

    if (Z64Logic_Init(gApi)) {
        Z64Logic_GrantCapabilities(&sCrystal, sBiting);
    }
}

static bool IsTransformationMask(u8 item) {
    return item >= ITEM_MASK_DEKU && item <= ITEM_MASK_FIERCE_DEITY;
}

static void ReleaseButton(Input* input, u16 button) {
    input->cur.button &= ~button;
    input->press.button &= ~button;
}

// The wolf wears no mask, as in TP; the form registry lets transformation masks through, which would end the wolf.
static void RefuseTransformationMasks(Player* player, Input* input) {
    static const u16 kCButtons[] = { BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT };
    static const u16 kDpadButtons[] = { BTN_DRIGHT, BTN_DLEFT, BTN_DDOWN, BTN_DUP };
    if (!gIsWolf) {
        return;
    }
    for (s32 i = 0; i < ARRAY_COUNT(kCButtons); i++) {
        if (IsTransformationMask(BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT + i))) {
            ReleaseButton(input, kCButtons[i]);
        }
    }
    if (!CVarGetInteger("gEnhancements.Dpad.DpadEquips", 0)) {
        return;
    }
    for (s32 i = 0; i < ARRAY_COUNT(kDpadButtons); i++) {
        if (IsTransformationMask(DPAD_BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_D_RIGHT + i))) {
            ReleaseButton(input, kDpadButtons[i]);
        }
    }
}

static void InitMajoraRules(void) {
    GrantWolfLogic();
    SOH_REGISTER_HOOK(gApi, OnPlayerFilterInput, RefuseTransformationMasks);
}
#endif

SOH_MOD_EXPORT void ModSetApi(const SOHModApi* api) {
    gApi = api;
}

SOH_MOD_EXPORT const SOHModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

SOH_MOD_EXPORT void ModInit(void) {
    WolfExtract_OfferIfMissing(gApi, WOLF_BLOB_PATH);
#if WOLF_IS_MM
    InitMajoraRules();
#endif
    RegisterCrystal();
    InitWolfSkills();
    RegisterWolfForm();
    InitWolfModules();
    RegisterPartnerActor();
    RegisterMenu();
    WOLF_REGISTER_ACTOR_DRAW(gApi, ACTOR_PLAYER, DrawWolfBody);
    SOH_REGISTER_HOOK_FOR_ID(gApi, OnActorResolveGrayscale, ACTOR_PLAYER, DarkenBody);
    SOH_REGISTER_HOOK_FOR_ID(gApi, OnActorPlaySfx, ACTOR_PLAYER, MuteLinkVoice);
    SOH_REGISTER_HOOK(gApi, OnSceneInit, ForgetScene);
    SOH_REGISTER_HOOK(gApi, OnPlayerUpdate, RunEveryFrame);
    SOH_REGISTER_HOOK(gApi, OnGameFrameUpdate, UpdateVoiceLevels);
    if (SOH_MOD_API_HAS(gApi, RegisterAudioMixInGroup)) {
        gApi->RegisterAudioMixInGroup(MixWolfVoice, SOH_AUDIO_GROUP_SFX, NULL);
    }
}
