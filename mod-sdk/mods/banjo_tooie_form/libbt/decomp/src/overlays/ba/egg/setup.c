#include "../../../../../port/generated/entrypoints.h"
#undef _baeggsetup_entrypoint_0
#define baeggsetup_entrypoint_0 baeggsetup_entrypoint_0_shared
#define baeggsetup_entrypoint_1 baeggsetup_entrypoint_1_shared
#undef _baeggsetup_entrypoint_2
#define baeggsetup_entrypoint_2 baeggsetup_entrypoint_2_shared
#undef _baeggsetup_entrypoint_3
#define baeggsetup_entrypoint_3 baeggsetup_entrypoint_3_shared
#define baeggsetup_entrypoint_4 baeggsetup_entrypoint_4_shared
#undef _baeggsetup_entrypoint_5
#define baeggsetup_entrypoint_5 baeggsetup_entrypoint_5_shared
#undef _baeggsetup_entrypoint_6
#define baeggsetup_entrypoint_6 baeggsetup_entrypoint_6_shared
#undef _baeggsetup_entrypoint_7
#define baeggsetup_entrypoint_7 baeggsetup_entrypoint_7_shared
#undef _baeggsetup_entrypoint_8
#define baeggsetup_entrypoint_8 baeggsetup_entrypoint_8_shared
#undef _baeggsetup_entrypoint_9
#define baeggsetup_entrypoint_9 baeggsetup_entrypoint_9_shared
#undef _baeggsetup_entrypoint_10
#define baeggsetup_entrypoint_10 baeggsetup_entrypoint_10_shared

#include "../../../../include/ba/egg/setup.h"
#include "../../../../include/ch/baddiesetup.h"
#include "../../../../include/core1/1E2B200.h"
#include "../../../../include/core2/1E6B900.h"
#include "../../../../include/core2/1E75920.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E9A960.h"
#include "../../../../include/core2/1EB5980.h"
#include "../../../../include/core2/1EC8070.h"
#include "../../../../include/core2/1ECE0B0.h"
#include "../../../../include/core2/1EE7080.h"

extern s32 D_80800860_baeggsetup[];

void func_80094C0C(PlayerState* self, s32 eggType);
void func_8009DAAC(s32* sfxId, f32* pitch);
void func_800F3E84(PlayerState* self, f32 rotation[3]);
void _bababykaz_entrypoint_13(PlayerState* self);
void _cheggnormal_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _cheggfire_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _cheggice_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _chegggrenade_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _cheggclockwork_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId, s32 arg4);
void _chegggolden_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _cheggnormal_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _cheggfire_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _cheggice_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _chegggrenade_entrypoint_3(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _chegggolden_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);
void _cheggproximity_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId);

s32 baeggsetup_entrypoint_0()
{
    return 0x28;
}

s32 func_80800008_baeggsetup(PlayerState* self)
{
    return func_8009E674(self, 2) == 0;
}

void baeggsetup_entrypoint_1(s32 playerId)
{
    PlayerState* self = character_getPlayerState(playerId);
    f32 origin[3];
    f32 velocity[3];
    f32 position[3];

    ml_vec3f_copy(origin, BAEGGSETUP_STATE(self)->origin);
    ml_vec3f_copy(position, BAEGGSETUP_STATE(self)->position);
    ml_vec3f_copy(velocity, BAEGGSETUP_STATE(self)->velocity);
    switch (BAEGGSETUP_STATE(self)->eggType)
    {
        case 1:
            _cheggnormal_entrypoint_1(origin, position, velocity, playerId);
            break;
        case 2:
            _cheggfire_entrypoint_1(origin, position, velocity, playerId);
            break;
        case 3:
            _cheggice_entrypoint_1(origin, position, velocity, playerId);
            break;
        case 4:
            _chegggrenade_entrypoint_2(origin, position, velocity, playerId);
            break;
        case 5:
            _bababykaz_entrypoint_13(self);
            _cheggclockwork_entrypoint_1(origin, position, velocity, playerId, func_80800008_baeggsetup(self));
            break;
        case 7:
            _chegggolden_entrypoint_1(origin, position, velocity, playerId);
            break;
        default:
            break;
    }
}

void baeggsetup_entrypoint_2(PlayerState* self, s32 eggType, f32 height, f32 forward)
{
    f32 origin[3];
    f32 rotation[3];
    f32 velocity[3];
    f32 position[3];
    f32 yaw;

    func_80094C0C(self, eggType);
    player_getCoords(self, position);
    position[1] += height;
    ml_vec3f_copy(origin, position);
    func_800F3E84(self, rotation);
    yaw = ml_normalizeAngle_f(rotation[1] + 180.0f);
    ml_vec3f_getVecFromYaw(velocity, yaw, forward);
    ml_vec3f_add(position, velocity);
    yaw += (rand_f() * 6.0f) - 3.0f;
    ml_vec3f_getVecFromYaw(velocity, yaw, 200.0f);
    velocity[1] = (rand_f() * 20.0f) + 700.0f;
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->origin, origin);
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->position, position);
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->velocity, velocity);
    BAEGGSETUP_STATE(self)->eggType = eggType;
    _chbaddiesetup_entrypoint_1(_baeggsetup_entrypoint_1, self->unk184);
}

void baeggsetup_entrypoint_3(s32 playerId, s32 eggType, f32 origin[3], f32 position[3], f32 velocity[3])
{
    PlayerState* player = character_getPlayerState(playerId);

    switch (eggType)
    {
        case 1:
            _cheggnormal_entrypoint_2(origin, position, velocity, playerId);
            break;
        case 2:
            _cheggfire_entrypoint_2(origin, position, velocity, playerId);
            break;
        case 3:
            _cheggice_entrypoint_2(origin, position, velocity, playerId);
            break;
        case 4:
            _chegggrenade_entrypoint_3(origin, position, velocity, playerId);
            break;
        case 5:
            _bababykaz_entrypoint_13(player);
            _cheggclockwork_entrypoint_1(origin, position, velocity, playerId, func_80800008_baeggsetup(player));
            break;
        case 6:
            _cheggproximity_entrypoint_1(origin, position, velocity, playerId);
            break;
        case 7:
            _chegggolden_entrypoint_2(origin, position, velocity, playerId);
            break;
        default:
            break;
    }
}

void baeggsetup_entrypoint_4(s32 playerId)
{
    BaEggSetup* setup = BAEGGSETUP_STATE(character_getPlayerState(playerId));

    baeggsetup_entrypoint_3(playerId, setup->eggType, setup->origin, setup->position, setup->velocity);
}

void baeggsetup_entrypoint_5(PlayerState* self, s32 eggType, f32 height, f32 forward)
{
    f32 origin[3];
    f32 rotation[3];
    f32 velocity[3];
    f32 position[3];

    func_80094C0C(self, eggType);
    player_getCoords(self, position);
    position[1] += height;
    ml_vec3f_copy(origin, position);
    func_800F3E84(self, rotation);
    ml_vec3f_getVecFromYaw(velocity, rotation[1], forward);
    ml_vec3f_add(position, velocity);
    ml_vec3f_getVecFromYaw(velocity, rotation[1], 800.0f);
    velocity[1] = 0.0f;
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->origin, origin);
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->position, position);
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->velocity, velocity);
    BAEGGSETUP_STATE(self)->eggType = eggType;
    _chbaddiesetup_entrypoint_1(_baeggsetup_entrypoint_4, self->unk184);
}

void baeggsetup_entrypoint_6(PlayerState* self, s32 eggType, f32 origin[3], f32 position[3], f32 velocity[3])
{
    func_80094C0C(self, eggType);
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->origin, origin);
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->position, position);
    ml_vec3f_copy(BAEGGSETUP_STATE(self)->velocity, velocity);
    BAEGGSETUP_STATE(self)->eggType = eggType;
    _chbaddiesetup_entrypoint_1(_baeggsetup_entrypoint_4, self->unk184);
}

void baeggsetup_entrypoint_7(PlayerState* self, s32* callback)
{
    _chbaddiesetup_entrypoint_1(callback, self->unk184);
}

static void baeggsetup_playSfxAtPlayer(PlayerState* self, s32 sfxId, f32 pitch, s32 volume)
{
    f32 position[3];

    player_getCoords(self, position);
    func_8009DAAC(&sfxId, &pitch);
    func_800C4B64(pitch);
    func_800C4B70(volume);
    func_800C4B7C(sfxId);
    func_8010D930(0xB, -1, position, D_80800860_baeggsetup);
}

void baeggsetup_entrypoint_8(PlayerState* self, s32 eggType)
{
    s32 sfxId;

    switch (eggType)
    {
        case 1:
        case 7:
            sfxId = 0x443E;
            break;
        case 2:
            sfxId = 0x4590;
            break;
        case 3:
            sfxId = 0x4597;
            break;
        case 4:
            sfxId = 0x4591;
            break;
        case 5:
        case 6:
            sfxId = 0x458F;
            break;
        default:
            return;
    }
    baeggsetup_playSfxAtPlayer(self, sfxId, 1.0f, 0x7FFF);
}

void baeggsetup_entrypoint_9(PlayerState* self)
{
    s32 eggType = func_80094510(self);

    if (eggType < 1 || eggType > 7)
    {
        return;
    }
    baeggsetup_playSfxAtPlayer(self, 0x42B, 1.4f, 0x6D60);
}

void baeggsetup_entrypoint_10(PlayerState* self)
{
    f32 position[3];

    player_getCoords(self, position);
    func_800C4B64(1.0f);
    func_800C4B70(0x7FFF);
    func_800C4B7C(0x4A5);
    func_8010D930(0xA, -1, position, D_80800860_baeggsetup);
}
