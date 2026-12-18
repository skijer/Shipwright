#ifndef RAYMAN_BODY_H
#define RAYMAN_BODY_H

#include "rayman_hud.h"
#include "rayman_powerups.h"

void RaymanBody_Register(const SOHModApi* api);
// What A does for Rayman now: his own move's, or the power-up mode's actionLabel.
RaymanActionLabel RaymanBody_GetActionLabel(void);
void RaymanBody_Reset(PlayState* play, Player* player);
// The next entry shows Rayman 2's reappear animation, even while the game still holds the player.
void RaymanBody_Appear(void);
// One frame of Rayman from the controller: sets Link's speeds, and the game's own collision then moves him.
void RaymanBody_Update(PlayState* play, Player* player);
void RaymanBody_Draw(PlayState* play, Player* player);
bool RaymanBody_ToggleSuperHelicopter(const RaymanPowerupContext* context);
// On his feet with no move of his own under way, Rayman may hand a C item to Link.
bool RaymanBody_CanUseItem(void);

// A power-up that moves Rayman by itself while it holds him (swing, wall climb, ceiling hang). Gravity is off in it.
typedef struct RaymanBodyMode {
    const char* name;
    void (*update)(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);
    // True when the mode takes a hit itself and keeps Rayman; NULL lets him flinch out of it.
    bool (*takeHit)(PlayState* play, Player* player);
    bool allowsFist;
    // What A does in the mode, shown on the A button.
    RaymanActionLabel actionLabel;
} RaymanBodyMode;

void RaymanBody_EnterMode(const RaymanBodyMode* mode);
bool RaymanBody_IsInMode(const RaymanBodyMode* mode);
// framesPerSecond 0 plays the animation at its own rate.
void RaymanBody_PlayModeAnim(uint16_t anim, bool loops, float framesPerSecond);
// Holds `anim` still at `frame`, for a mode that plays it its own way (backwards).
void RaymanBody_ShowModeAnimFrame(uint16_t anim, float frame);
bool RaymanBody_HasAnimEnded(void);
int16_t RaymanBody_GetFacing(void);
void RaymanBody_Place(Player* player, Vec3f position, int16_t facing);
// Game units per 1/30 s, as Link's speeds are; the game's collision moves him.
void RaymanBody_SetModeMotion(float speed, int16_t moveYaw, int16_t facing, float verticalVelocity);
// Rayman's own jump from where he is; a negative speed backs him away from where he faces.
void RaymanBody_StartJump(float speed);
void RaymanBody_Fall(void);
// Back to his own moves on his feet, keeping the mode's speed; he falls by himself if there is no ground.
void RaymanBody_Stand(void);

#endif
