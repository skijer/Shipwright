#include "rayman_hands.h"

#include "rayman_model.h"
#include "rayman_parts.h"

bool RaymanHands_Find(const RaymanPose* pose, Vec3f position, int16_t yaw, RaymanHands* hands) {
    bool hasRight = false;
    bool hasLeft = false;

    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const RaymanPartGroup group = RaymanParts_GetGroup(pose->objectIndex[channel]);

        if (group == RAYMAN_PART_RIGHT_HAND) {
            hands->right = RaymanModel_GetChannelPosition(pose, channel, position, yaw);
            hasRight = true;
        } else if (group == RAYMAN_PART_LEFT_HAND) {
            hands->left = RaymanModel_GetChannelPosition(pose, channel, position, yaw);
            hasLeft = true;
        }
    }
    return hasRight && hasLeft;
}

Vec3f RaymanHands_GetMiddle(const RaymanHands* hands) {
    return (Vec3f){ (hands->right.x + hands->left.x) * 0.5f, (hands->right.y + hands->left.y) * 0.5f,
                    (hands->right.z + hands->left.z) * 0.5f };
}
