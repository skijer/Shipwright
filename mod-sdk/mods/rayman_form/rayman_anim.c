#include "rayman_anim.h"

#include <math.h>
#include <stdlib.h>

#include "rayman_rom.h"

#define SH_ANIM_SIZE 32
#define CUT_ENTRY_SIZE 12
#define ANIMS_HEADER_SIZE 16
#define COMPRESSED_FLAG 0x80000000u
#define NTTO_INVISIBLE 0x2
#define NO_NTTO 0xFFFF
#define QUATERNION_ONE 32767.0f
#define ONLY_FRAME_HIERARCHY_COUNT 2
#define ONLY_FRAME_HIERARCHY_START 3
#define ONLY_FRAME_NTTO_ROW 4
#define KEY_FRAME 0
#define KEY_QUATERNION 2
#define KEY_SCALE 4
#define KEY_POSITION 5

typedef struct AnimChannel {
    uint16_t keyCount;
    int16_t id;
    uint32_t firstKey;
} AnimChannel;

typedef struct AnimCut {
    uint16_t endFrame;
    uint16_t startFrame;
    uint16_t onlyFrameCount;
    uint16_t loopFrames;
    uint16_t nttoRows;
    float (*vectors)[3];
    float (*quaternions)[4];
    int16_t (*hierarchies)[2];
    uint16_t hierarchyCount;
    uint16_t* nttoFlags;
    uint8_t* nttoObjects;
    uint16_t nttoCount;
    uint16_t (*onlyFrames)[6];
    AnimChannel* channels;
    uint16_t channelCount;
    uint16_t* channelNtto;
    uint16_t (*keys)[7];
} AnimCut;

typedef struct RaymanAnimation {
    uint32_t cutCount;
    AnimCut* cuts;
} RaymanAnimation;

typedef struct ByteReader {
    const uint8_t* bytes;
    uint32_t position;
} ByteReader;

static RaymanAnimation** sAnimations;
static uint32_t sAnimationCapacity;

static uint16_t TakeU16(ByteReader* reader) {
    const uint16_t value = Rayman_ReadU16(reader->bytes + reader->position);

    reader->position += 2;
    return value;
}

static float TakeF32(ByteReader* reader) {
    const float value = Rayman_ReadF32(reader->bytes + reader->position);

    reader->position += 4;
    return value;
}

static uint8_t* DecompressYay0(const uint8_t* block, uint32_t* outSize) {
    const uint32_t size = Rayman_ReadU32(block + 4);
    uint32_t linkPosition = Rayman_ReadU32(block + 8);
    uint32_t chunkPosition = Rayman_ReadU32(block + 12);
    uint32_t maskPosition = 16;
    uint32_t mask = 0;
    int32_t bitsLeft = 0;
    uint8_t* out = malloc(size);
    uint32_t written = 0;

    if (out == NULL || memcmp(block, "Yay0", 4) != 0) {
        free(out);
        return NULL;
    }
    while (written < size) {
        if (bitsLeft == 0) {
            mask = Rayman_ReadU32(block + maskPosition);
            maskPosition += 4;
            bitsLeft = 32;
        }
        if (mask & 0x80000000u) {
            out[written++] = block[chunkPosition++];
        } else {
            const uint16_t link = Rayman_ReadU16(block + linkPosition);
            const uint32_t distance = (link & 0xFFF) + 1;
            uint32_t count = link >> 12;

            linkPosition += 2;
            if (count == 0) {
                count = block[chunkPosition++] + 18;
            } else {
                count += 2;
            }
            for (uint32_t copied = 0; copied < count && written < size; copied++) {
                out[written] = out[written - distance];
                written++;
            }
        }
        mask <<= 1;
        bitsLeft--;
    }
    *outSize = size;
    return out;
}

static void* AllocateArray(uint32_t count, uint32_t size) {
    return calloc(count > 0 ? count : 1, size);
}

static bool ParseCut(const uint8_t* data, AnimCut* cut) {
    ByteReader reader = { data, 0 };
    uint16_t header[18];

    for (int32_t field = 0; field < ARRAY_COUNT(header); field++) {
        header[field] = TakeU16(&reader);
    }

    const uint16_t vectorCount = header[1];
    const uint16_t quaternionCount = header[2];
    const uint16_t keyCount = header[8];

    cut->hierarchyCount = header[3];
    cut->nttoCount = header[4];
    cut->nttoRows = header[5];
    cut->channelCount = header[6];
    cut->loopFrames = header[7];
    cut->startFrame = header[11];
    cut->onlyFrameCount = header[12] - header[11];
    if (cut->channelCount > RAYMAN_MAX_CHANNELS) {
        return false;
    }
    cut->vectors = AllocateArray(vectorCount, sizeof(*cut->vectors));
    cut->quaternions = AllocateArray(quaternionCount, sizeof(*cut->quaternions));
    cut->hierarchies = AllocateArray(cut->hierarchyCount, sizeof(*cut->hierarchies));
    cut->nttoFlags = AllocateArray(cut->nttoCount, sizeof(*cut->nttoFlags));
    cut->nttoObjects = AllocateArray(cut->nttoCount, sizeof(*cut->nttoObjects));
    cut->onlyFrames = AllocateArray(cut->onlyFrameCount, sizeof(*cut->onlyFrames));
    cut->channels = AllocateArray(cut->channelCount, sizeof(*cut->channels));
    cut->channelNtto = AllocateArray(cut->channelCount * cut->nttoRows, sizeof(*cut->channelNtto));
    cut->keys = AllocateArray(keyCount, sizeof(*cut->keys));
    if (cut->vectors == NULL || cut->quaternions == NULL || cut->hierarchies == NULL || cut->nttoFlags == NULL ||
        cut->nttoObjects == NULL || cut->onlyFrames == NULL || cut->channels == NULL || cut->channelNtto == NULL ||
        cut->keys == NULL) {
        return false;
    }
    for (uint16_t index = 0; index < vectorCount; index++) {
        for (int32_t axis = 0; axis < 3; axis++) {
            cut->vectors[index][axis] = TakeF32(&reader);
        }
    }
    for (uint16_t index = 0; index < quaternionCount; index++) {
        for (int32_t axis = 0; axis < 4; axis++) {
            cut->quaternions[index][axis] = (int16_t)TakeU16(&reader) / QUATERNION_ONE;
        }
    }
    for (uint16_t index = 0; index < cut->hierarchyCount; index++) {
        cut->hierarchies[index][0] = (int16_t)TakeU16(&reader);
        cut->hierarchies[index][1] = (int16_t)TakeU16(&reader);
    }
    for (uint16_t index = 0; index < cut->nttoCount; index++) {
        cut->nttoFlags[index] = TakeU16(&reader);
        cut->nttoObjects[index] = data[reader.position];
        reader.position += 2;
    }
    for (uint16_t index = 0; index < cut->onlyFrameCount; index++) {
        for (int32_t field = 0; field < 6; field++) {
            cut->onlyFrames[index][field] = TakeU16(&reader);
        }
    }

    uint32_t nextKey = 0;

    for (uint16_t index = 0; index < cut->channelCount; index++) {
        cut->channels[index].keyCount = TakeU16(&reader);
        cut->channels[index].id = (int16_t)TakeU16(&reader);
        cut->channels[index].firstKey = nextKey;
        nextKey += cut->channels[index].keyCount;
        reader.position += 4;
    }
    for (uint32_t index = 0; index < (uint32_t)cut->channelCount * cut->nttoRows; index++) {
        cut->channelNtto[index] = TakeU16(&reader);
    }
    for (uint16_t index = 0; index < keyCount; index++) {
        for (int32_t field = 0; field < 7; field++) {
            cut->keys[index][field] = TakeU16(&reader);
        }
    }
    return nextKey <= keyCount;
}

static bool DecodeRomAnimation(uint16_t romIndex, AnimCut* cut) {
    const uint8_t* anims = RaymanRom_GetAnims();
    const uint32_t raw = Rayman_ReadU32(anims + ANIMS_HEADER_SIZE + romIndex * 4);
    const uint32_t start = raw & ~COMPRESSED_FLAG;
    const uint32_t end = Rayman_ReadU32(anims + ANIMS_HEADER_SIZE + (romIndex + 1) * 4) & ~COMPRESSED_FLAG;

    if (start >= RaymanRom_GetAnimsSize() || end > RaymanRom_GetAnimsSize() || end <= start) {
        return false;
    }
    if (!(raw & COMPRESSED_FLAG)) {
        return ParseCut(anims + start, cut);
    }

    uint32_t size = 0;
    uint8_t* data = DecompressYay0(anims + start, &size);

    if (data == NULL) {
        return false;
    }

    const bool isParsed = ParseCut(data, cut);

    free(data);
    return isParsed;
}

static RaymanAnimation* DecodeAnimation(uint16_t shAnim) {
    const uint8_t* cutTable = RaymanRom_GetCutTable();
    RaymanAnimation* animation = calloc(1, sizeof(RaymanAnimation));
    uint16_t index = shAnim;

    if (animation == NULL) {
        return NULL;
    }
    while (index != RAYMAN_NO_INDEX && animation->cutCount < 16) {
        const uint8_t* entry = cutTable + index * CUT_ENTRY_SIZE;
        AnimCut* grown = realloc(animation->cuts, (animation->cutCount + 1) * sizeof(AnimCut));

        if (grown == NULL) {
            break;
        }
        animation->cuts = grown;

        AnimCut* cut = &animation->cuts[animation->cutCount];

        memset(cut, 0, sizeof(*cut));
        cut->endFrame = Rayman_ReadU16(entry + 2);
        if (!DecodeRomAnimation(index, cut)) {
            break;
        }
        animation->cutCount++;
        index = Rayman_ReadU16(entry + 6);
    }
    return animation;
}

static uint32_t GetAnimationCount(void) {
    return RaymanRom_GetShAnimsSize() / SH_ANIM_SIZE;
}

static const RaymanAnimation* GetAnimation(uint16_t shAnim) {
    const uint32_t shAnimCount = GetAnimationCount();

    if (shAnim >= shAnimCount) {
        return NULL;
    }
    if (sAnimations == NULL) {
        sAnimations = calloc(shAnimCount, sizeof(RaymanAnimation*));
        sAnimationCapacity = (sAnimations != NULL) ? shAnimCount : 0;
    }
    if (shAnim >= sAnimationCapacity) {
        return NULL;
    }
    if (sAnimations[shAnim] == NULL) {
        sAnimations[shAnim] = DecodeAnimation(shAnim);
    }
    return sAnimations[shAnim];
}

// Another player's game may send any number, so an unknown animation has no frames.
uint16_t RaymanAnim_GetFrameCount(uint16_t shAnim) {
    if (shAnim >= GetAnimationCount()) {
        return 0;
    }
    return Rayman_ReadU16(RaymanRom_GetShAnims() + shAnim * SH_ANIM_SIZE);
}

float RaymanAnim_GetFramesPerSecond(uint16_t shAnim) {
    return Rayman_ReadU16(RaymanRom_GetShAnims() + shAnim * SH_ANIM_SIZE + 2);
}

// OpenSpace stores the transpose of the textbook rotation for its quaternions.
static void MakeLocalMatrix(const float position[3], const float quaternion[4], const float scale[3],
                            RaymanMatrix* out) {
    const float length = sqrtf(quaternion[0] * quaternion[0] + quaternion[1] * quaternion[1] +
                               quaternion[2] * quaternion[2] + quaternion[3] * quaternion[3]);
    const float inverse = (length > 0.0f) ? 1.0f / length : 1.0f;
    const float x = quaternion[0] * inverse;
    const float y = quaternion[1] * inverse;
    const float z = quaternion[2] * inverse;
    const float w = quaternion[3] * inverse;
    const float rotation[3][3] = {
        { 1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + z * w), 2.0f * (x * z - y * w) },
        { 2.0f * (x * y - z * w), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z + x * w) },
        { 2.0f * (x * z + y * w), 2.0f * (y * z - x * w), 1.0f - 2.0f * (x * x + y * y) },
    };

    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 3; column++) {
            out->m[row][column] = rotation[row][column] * scale[column];
        }
        out->m[row][3] = position[row];
    }
}

static void MultiplyMatrices(const RaymanMatrix* parent, const RaymanMatrix* child, RaymanMatrix* out) {
    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 4; column++) {
            float value = (column == 3) ? parent->m[row][3] : 0.0f;

            for (int32_t inner = 0; inner < 3; inner++) {
                value += parent->m[row][inner] * child->m[inner][column];
            }
            out->m[row][column] = value;
        }
    }
}

static void Lerp(const float* from, const float* to, float amount, int32_t count, float* out) {
    for (int32_t index = 0; index < count; index++) {
        out[index] = from[index] + (to[index] - from[index]) * amount;
    }
}

static const AnimCut* SelectCut(const RaymanAnimation* animation, float frame) {
    for (uint32_t index = 0; index < animation->cutCount; index++) {
        if (frame < animation->cuts[index].endFrame) {
            return &animation->cuts[index];
        }
    }
    return &animation->cuts[animation->cutCount - 1];
}

static void EvaluateChannel(const AnimCut* cut, const AnimChannel* channel, float frame, RaymanMatrix* out) {
    const uint16_t(*keys)[7] = &cut->keys[channel->firstKey];
    uint32_t selected = 0;

    for (uint32_t index = 0; index < channel->keyCount; index++) {
        if (keys[index][KEY_FRAME] > frame) {
            break;
        }
        selected = index;
    }

    const bool isLastKey = selected + 1 >= channel->keyCount;
    const uint32_t next = isLastKey ? 0 : selected + 1;
    const float span = isLastKey ? (float)(cut->loopFrames - 1 + keys[next][KEY_FRAME] - keys[selected][KEY_FRAME])
                                 : (float)(keys[next][KEY_FRAME] - keys[selected][KEY_FRAME]);
    const float amount = (span > 0.0f) ? CLAMP((frame - keys[selected][KEY_FRAME]) / span, 0.0f, 1.0f) : 0.0f;
    float position[3];
    float scale[3];
    float quaternion[4];

    Lerp(cut->vectors[keys[selected][KEY_POSITION]], cut->vectors[keys[next][KEY_POSITION]], amount, 3, position);
    Lerp(cut->vectors[keys[selected][KEY_SCALE]], cut->vectors[keys[next][KEY_SCALE]], amount, 3, scale);
    Lerp(cut->quaternions[keys[selected][KEY_QUATERNION]], cut->quaternions[keys[next][KEY_QUATERNION]], amount, 4,
         quaternion);
    MakeLocalMatrix(position, quaternion, scale, out);
}

static int32_t FindChannelById(const AnimCut* cut, int16_t id) {
    for (uint16_t index = 0; index < cut->channelCount; index++) {
        if (cut->channels[index].id == id) {
            return index;
        }
    }
    return -1;
}

static void ResolveWorld(const int32_t* parents, const RaymanMatrix* locals, int32_t channel, bool* isResolved,
                         RaymanPose* pose) {
    if (isResolved[channel]) {
        return;
    }
    isResolved[channel] = true;
    if (parents[channel] < 0) {
        pose->world[channel] = locals[channel];
        return;
    }
    ResolveWorld(parents, locals, parents[channel], isResolved, pose);
    MultiplyMatrices(&pose->world[parents[channel]], &locals[channel], &pose->world[channel]);
}

bool RaymanAnim_EvaluatePose(uint16_t shAnim, float frame, RaymanPose* pose) {
    const RaymanAnimation* animation = GetAnimation(shAnim);
    const uint16_t frameCount = RaymanAnim_GetFrameCount(shAnim);

    if (animation == NULL || animation->cutCount == 0 || frameCount == 0) {
        return false;
    }
    frame = fmodf(fmaxf(frame, 0.0f), (float)frameCount);

    const AnimCut* cut = SelectCut(animation, frame);
    const int32_t onlyFrame = CLAMP((int32_t)frame - cut->startFrame, 0, cut->onlyFrameCount - 1);
    const uint16_t* rowInfo = cut->onlyFrames[onlyFrame];
    RaymanMatrix locals[RAYMAN_MAX_CHANNELS];
    int32_t parents[RAYMAN_MAX_CHANNELS];
    bool isResolved[RAYMAN_MAX_CHANNELS] = { false };

    pose->channelCount = cut->channelCount;
    for (uint16_t channel = 0; channel < cut->channelCount; channel++) {
        const uint16_t ntto = cut->channelNtto[channel * cut->nttoRows + rowInfo[ONLY_FRAME_NTTO_ROW]];
        const bool isVisible = ntto != NO_NTTO && ntto < cut->nttoCount && !(cut->nttoFlags[ntto] & NTTO_INVISIBLE);

        EvaluateChannel(cut, &cut->channels[channel], frame, &locals[channel]);
        pose->objectIndex[channel] = isVisible ? cut->nttoObjects[ntto] : RAYMAN_NO_OBJECT;
        parents[channel] = -1;
    }
    for (uint16_t link = 0; link < rowInfo[ONLY_FRAME_HIERARCHY_COUNT]; link++) {
        const uint32_t hierarchy = rowInfo[ONLY_FRAME_HIERARCHY_START] + link;

        if (hierarchy >= cut->hierarchyCount) {
            break;
        }

        const int32_t child = FindChannelById(cut, cut->hierarchies[hierarchy][0]);
        const int32_t parent = FindChannelById(cut, cut->hierarchies[hierarchy][1]);

        if (child >= 0 && parent >= 0 && child != parent) {
            parents[child] = parent;
        }
    }
    for (uint16_t channel = 0; channel < cut->channelCount; channel++) {
        ResolveWorld(parents, locals, channel, isResolved, pose);
    }
    return true;
}
