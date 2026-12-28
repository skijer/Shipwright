#include "tooie_pose_table.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define POSE(link, tooie, playback) \
    { #link, TOOIE_ANIM_##tooie, TOOIE_POSE_##playback, 0, 100, 0, 0 }
#define POSE_CONCERT(link, tooie, playback, first, last, cue) \
    { #link, TOOIE_ANIM_##tooie, TOOIE_POSE_##playback, first, last, 0, 0, TOOIE_CONCERT_##cue }
#define POSE_SPLIT(link, tooie, playback, first, last, linkFirst, linkLast) \
    { #link, TOOIE_ANIM_##tooie, TOOIE_POSE_##playback, first, last, linkFirst, linkLast }

// The Link animations Banjo answers with a clip of his own, because it beats him copying Link (tooie_link_retarget.c).
static const TooiePose kPoses[] = {
    // Getting an item under water.
    POSE(link_swimmer_swim_get, SWIM_IDLE, LOOP),

    // Ocarina.
    // Banjo carries no instrument in Banjo-Tooie: Kazooie pops out of the backpack and sings the song, unless the
    // Banjo-Kazooie ROM lends them the concert's instruments.
    POSE_CONCERT(link_normal_okarina_start, KAZOOIE_PECK, FOLLOW_LINK, 0, 25, START),
    POSE_CONCERT(link_normal_okarina_swing, KAZOOIE_PECK, LOOP, 0, 100, PLAY),
    POSE_CONCERT(link_normal_okarina_end, KAZOOIE_PECK, FOLLOW_LINK, 75, 100, END),

    // Ladders, vines, ledges and crawlspaces.
    POSE(link_normal_Fclimb_startA, CLIMB_IDLE, FOLLOW_LINK),
    POSE(link_normal_Fclimb_startB, CLIMB_IDLE, FOLLOW_LINK),
    POSE(link_normal_Fclimb_upL, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_Fclimb_upR, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_Fclimb_hold2upL, CLIMB_IDLE, LOOP),
    POSE(link_normal_Fclimb_sideL, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_Fclimb_sideR, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_climb_startA, CLIMB_IDLE, FOLLOW_LINK),
    POSE(link_normal_climb_startB, CLIMB_IDLE, FOLLOW_LINK),
    POSE(link_normal_climb_upL, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_climb_upR, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_climb_up, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_climb_down, CLIMB_MOVE, FOLLOW_LINK),
    POSE(clink_normal_climb_startA, CLIMB_IDLE, FOLLOW_LINK),
    POSE(clink_normal_climb_startB, CLIMB_IDLE, FOLLOW_LINK),
    POSE(clink_normal_climb_upL, CLIMB_MOVE, FOLLOW_LINK),
    POSE(clink_normal_climb_upR, CLIMB_MOVE, FOLLOW_LINK),
    POSE(link_normal_jump_climb_hold, LEDGE_CLIMB, FOLLOW_LINK),
    POSE(link_normal_jump_climb_hold_free, LEDGE_CLIMB, FOLLOW_LINK),
    POSE(link_normal_jump_climb_up, LEDGE_CLIMB, FOLLOW_LINK),
    POSE(link_normal_jump_climb_up_free, LEDGE_CLIMB, FOLLOW_LINK),
    POSE(link_normal_100step_up, LEDGE_CLIMB, FOLLOW_LINK),
    POSE(link_normal_150step_up, LEDGE_CLIMB, FOLLOW_LINK),
    // Link crawls on with the entry clip held at its last frame: from there Banjo creeps (tooie_poses.c).
    POSE_SPLIT(link_child_tunnel_start, CROUCH_ENTER, FOLLOW_LINK, 0, 100, 0, 78),
    POSE(link_child_tunnel_end, CROUCH_ENTER, FOLLOW_LINK),
};

static bool CoversFrame(const TooiePose* pose, float linkFrame) {
    if (linkFrame < pose->linkFirstFrame) {
        return false;
    }
    return pose->linkLastFrame == 0 || linkFrame <= pose->linkLastFrame;
}

const TooiePose* TooiePoseTable_Find(const char* linkAnimation, float linkFrame) {
    for (size_t index = 0; index < sizeof(kPoses) / sizeof(kPoses[0]); index++) {
        const TooiePose* pose = &kPoses[index];

        if (strcmp(pose->linkAnimation, linkAnimation) == 0 && CoversFrame(pose, linkFrame)) {
            return pose;
        }
    }
    return NULL;
}
