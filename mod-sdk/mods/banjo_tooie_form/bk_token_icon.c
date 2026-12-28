#include "bk_token_icon.h"

#include "bk_bytes.h"
#include "bk_rom.h"
#include "bk_sprite.h"

// ch/mumbotoken.c: ASSET_41A_SPRITE_MUMBO_TOKEN, a turn that starts face on.
#define SPRITE_MUMBO_TOKEN 0x41A

static uint8_t ExpandChannel(uint32_t value5) {
    return (uint8_t)(value5 * 255 / 31);
}

static void PaintFrame(const BkSprite* sprite, uint8_t* outRgba) {
    const BkSpriteFrame* frame = &sprite->frames[0];

    for (int32_t texel = 0; texel < BK_TOKEN_ICON_SIZE * BK_TOKEN_ICON_SIZE; texel++) {
        const uint8_t pair = frame->pixels[texel / 2];
        const uint8_t index = (texel % 2 == 0) ? pair >> 4 : pair & 0xF;
        const uint16_t color = BkBytes_U16(frame->palette + index * 2);

        outRgba[texel * 4] = ExpandChannel((color >> 11) & 0x1F);
        outRgba[texel * 4 + 1] = ExpandChannel((color >> 6) & 0x1F);
        outRgba[texel * 4 + 2] = ExpandChannel((color >> 1) & 0x1F);
        outRgba[texel * 4 + 3] = (color & 1) ? 255 : 0;
    }
}

bool BkTokenIcon_Paint(uint8_t* outRgba) {
    BkSprite sprite;

    if (!BkRom_LoadOnce() || !BkSprite_Load(&sprite, SPRITE_MUMBO_TOKEN)) {
        return false;
    }

    const bool isIconSized = sprite.width == BK_TOKEN_ICON_SIZE && sprite.height == BK_TOKEN_ICON_SIZE;

    if (isIconSized) {
        PaintFrame(&sprite, outRgba);
    }
    BkSprite_Free(&sprite);
    return isIconSized;
}
