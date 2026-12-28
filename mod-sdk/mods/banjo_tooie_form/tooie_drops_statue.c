#include "tooie_drops_statue.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "overlays/actors/ovl_En_Elf/z_en_elf.h"
#include "tooie_body.h"
#include "tooie_drops.h"
#include "tooie_music.h"
#include "tooie_render.h"

#define MAX_STATUES 8
// Item_DropCollectible spawns the fairy this far above the drop.
#define FAIRY_SPAWN_RISE 40.0f
#define STATUE_HOVER 6.0f
#define STATUE_BOB 3.0f
#define STATUE_BOB_RADIANS_PER_FRAME 0.15f
#define STATUE_SCALE 0.6f
// Gold shading: the brightness a face keeps when it looks sideways or down.
#define GOLD_SHADE_FLOOR 0.55f
#define STATUE_SPIN_DEGREES_PER_FRAME 4.0f
// EnElf's FAIRY_HEAL_TIMED: 240 frames on screen, 8 hearts when touched within 60 units above Link's feet.
#define STATUE_FRAMES 240
#define STATUE_BLINK_FRAMES 60
#define STATUE_HEAL 128
#define STATUE_REACH_XZ 30.0f
#define STATUE_REACH_BELOW (-20.0f)
#define STATUE_REACH_ABOVE 60.0f
// The full honeycomb's tune (ch/honey.c, func_800FC660(0x80)): Banjo-Tooie's whole-health refill.
#define JINGLE_STATUE 0x80
// While Banjo stands still and no statue is out, his pose is cast in gold again at most this often.
#define SNAPSHOT_REFRESH_FRAMES 100
#define STILL_SPEED 1.0f
#define PAIR_TRANSFORMATION 1

typedef struct Statue {
    Vec3f position;
    int32_t framesLeft;
} Statue;

static const float kGold[3] = { 1.0f, 0.78f, 0.22f };

static Statue sStatues[MAX_STATUES];
static uint32_t sStatueCount;
static BtMesh sSnapshot;
static bool sHasSnapshot;
static uint32_t sSnapshotFrame;
static uint32_t sStatueDraws;

uint32_t TooieDropsStatue_Count(void) {
    return sStatueCount;
}

uint32_t TooieDropsStatue_CountDraws(void) {
    return sStatueDraws;
}

bool TooieDropsStatue_ReadPosition(uint32_t index, Vec3f* outPosition) {
    if (index >= sStatueCount) {
        return false;
    }
    *outPosition = sStatues[index].position;
    return true;
}

static void RemoveStatue(uint32_t index) {
    sStatues[index] = sStatues[--sStatueCount];
}

static void ForgetStatues(int16_t sceneNum) {
    sStatueCount = 0;
}

static bool IsBanjoStandingStill(const BtPlayerState* state) {
    const float speed = sqrtf(state->velocity[0] * state->velocity[0] + state->velocity[2] * state->velocity[2]);

    return state->isGrounded && speed < STILL_SPEED && state->transformation == PAIR_TRANSFORMATION &&
           TooieBody_GetPoseAnimation() < 0;
}

static bool EnsureSnapshotCapacity(void) {
    if (sSnapshot.triangles != NULL) {
        return true;
    }
    sSnapshot.triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
    sSnapshot.capacity = (sSnapshot.triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    return sSnapshot.triangles != NULL;
}

// Solid gold: the textures go and each vertex takes the gold, darker where it faces away from the sky.
static void GildSnapshot(void) {
    for (uint32_t index = 0; index < sSnapshot.triangleCount; index++) {
        BtMeshTriangle* triangle = &sSnapshot.triangles[index];

        triangle->textureIndex = -1;
        triangle->flags &= ~(uint32_t)(BT_MESH_TRANSLUCENT | BT_MESH_ENVIRONMENT_MAPPED);
        for (int32_t corner = 0; corner < 3; corner++) {
            BtMeshVertex* vertex = &triangle->vertices[corner];
            const float shade = GOLD_SHADE_FLOOR + (1.0f - GOLD_SHADE_FLOOR) * fmaxf(vertex->normal[1], 0.0f);

            for (int32_t channel = 0; channel < 3; channel++) {
                vertex->color[channel] = kGold[channel] * shade;
            }
            vertex->color[3] = 1.0f;
        }
    }
}

// The statue is Banjo himself cast in gold, so it shows the pair as the player last saw them standing.
static void CastBanjo(PlayState* play, bool isUrgent) {
    BtPlayerState state;
    BtView view;
    const BtMesh* mesh = TooieBody_GetMesh();
    const bool isDue = !sHasSnapshot || play->gameplayFrames - sSnapshotFrame >= SNAPSHOT_REFRESH_FRAMES;

    if (mesh == NULL || !TooieBody_ReadState(&state, &view) || !EnsureSnapshotCapacity()) {
        return;
    }
    if (!isUrgent && (!isDue || sStatueCount > 0 || !IsBanjoStandingStill(&state))) {
        return;
    }
    sSnapshot.modelId = mesh->modelId;
    sSnapshot.transform = mesh->transform;
    sSnapshot.triangleCount = MIN(mesh->triangleCount, sSnapshot.capacity);
    memcpy(sSnapshot.triangles, mesh->triangles, sSnapshot.triangleCount * sizeof(BtMeshTriangle));
    GildSnapshot();
    sHasSnapshot = true;
    sSnapshotFrame = play->gameplayFrames;
}

static void TurnFairyIntoStatue(void* actorRef) {
    Actor* fairy = (Actor*)actorRef;

    if (fairy->params != FAIRY_HEAL_TIMED || !TooieDrops_AreTooieDropsShown() || sStatueCount == MAX_STATUES ||
        gPlayState == NULL) {
        return;
    }
    if (!sHasSnapshot) {
        CastBanjo(gPlayState, true);
    }
    sStatues[sStatueCount].position =
        (Vec3f){ fairy->world.pos.x, fairy->world.pos.y - FAIRY_SPAWN_RISE + STATUE_HOVER, fairy->world.pos.z };
    sStatues[sStatueCount].framesLeft = STATUE_FRAMES;
    sStatueCount++;
    Actor_Kill(fairy);
}

static bool IsTouching(const Statue* statue, const Player* player) {
    const float dx = statue->position.x - player->actor.world.pos.x;
    const float dz = statue->position.z - player->actor.world.pos.z;
    const float dy = statue->position.y - player->actor.world.pos.y;

    return sqrtf(dx * dx + dz * dz) < STATUE_REACH_XZ && dy > STATUE_REACH_BELOW && dy < STATUE_REACH_ABOVE;
}

static void UpdateStatues(void) {
    PlayState* play = gPlayState;

    if (play == NULL) {
        return;
    }

    Player* player = GET_PLAYER(play);

    if (TooieDrops_AreTooieDropsShown()) {
        CastBanjo(play, false);
    }
    for (uint32_t index = sStatueCount; index-- > 0;) {
        Statue* statue = &sStatues[index];

        if (!Player_InCsMode(play) && gSaveContext.health > 0 && IsTouching(statue, player)) {
            Health_ChangeBy(play, STATUE_HEAL);
            TooieMusic_PlayJingle(JINGLE_STATUE);
            RemoveStatue(index);
        } else if (--statue->framesLeft <= 0) {
            RemoveStatue(index);
        }
    }
}

// Banjo's own transform (his facing and the model's scale), shrunk and spun about the vertical axis.
static void MakeStatueTransform(PlayState* play, BtModelTransform* transform) {
    const float yaw = fmodf(play->gameplayFrames * STATUE_SPIN_DEGREES_PER_FRAME, 360.0f) * TOOIE_RADIANS_PER_DEGREE;
    const float spin[3][3] = { { cosf(yaw), 0.0f, -sinf(yaw) }, { 0.0f, 1.0f, 0.0f }, { sinf(yaw), 0.0f, cosf(yaw) } };
    const float* cast = sSnapshot.transform.matrix;

    *transform = sSnapshot.transform;
    for (int32_t column = 0; column < 4; column++) {
        for (int32_t row = 0; row < 3; row++) {
            float value = 0.0f;

            for (int32_t inner = 0; inner < 3; inner++) {
                value += spin[inner][row] * cast[column * 4 + inner];
            }
            transform->matrix[column * 4 + row] = value * STATUE_SCALE;
        }
    }
}

static void DrawStatues(Actor* actor, PlayState* play) {
    BtModelTransform transform;

    if (!sHasSnapshot || sStatueCount == 0) {
        return;
    }
    MakeStatueTransform(play, &transform);
    for (uint32_t index = 0; index < sStatueCount; index++) {
        const Statue* statue = &sStatues[index];
        const bool isBlinkedOut = statue->framesLeft < STATUE_BLINK_FRAMES && (play->gameplayFrames & 2);
        const float bob = sinf(play->gameplayFrames * STATUE_BOB_RADIANS_PER_FRAME + index) * STATUE_BOB;
        const Vec3f position = { statue->position.x, statue->position.y + bob, statue->position.z };

        if (!isBlinkedOut) {
            TooieRender_DrawFadedMesh(play, &sSnapshot, position, &transform, 1.0f);
            sStatueDraws++;
        }
    }
}

void TooieDropsStatue_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorInit, ACTOR_EN_ELF, TurnFairyIntoStatue);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, UpdateStatues);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorDrawEnd, ACTOR_PLAYER, DrawStatues);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetStatues);
}
