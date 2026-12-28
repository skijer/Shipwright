#include "tooie_pause_info.h"

#include <stdio.h>
#include <string.h>

#include "tooie_form_info.h"
#include "tooie_text.h"

#define PADDING 7
#define PORTRAIT_SIZE 34
#define TITLE_SCALE 0.75f
#define TITLE_TOP 7
#define SUBTITLE_TOP 22
#define BODY_TOP (PADDING + PORTRAIT_SIZE + 5)
#define ROW_HEIGHT 8.5f
#define USE_GAP 1.0f
#define CONTINUATION_INDENT 6.0f
#define WORD_GAP 4.0f
#define TALK_TICKS_PER_FRAME 6
#define LINE_SIZE 128
// A colon further in is part of the sentence, not a key.
#define MAX_KEY_LENGTH 24
#define PROMPT_HEIGHT 13

static const Color_RGBA8 kTitleColor = { 255, 255, 255, 255 };
static const Color_RGBA8 kSubtitleColor = { 200, 220, 255, 255 };
static const Color_RGBA8 kKeyColor = { 255, 255, 255, 255 };
static const Color_RGBA8 kBodyColor = { 240, 240, 240, 255 };
static const Color_RGBA8 kSpeakerColor = { 255, 255, 255, 255 };

typedef struct UseLayout {
    float left;
    float right;
    float top;
} UseLayout;

static void DrawPlain(Gfx** gfx, const char* text, float left, float top) {
    const TooieText line = {
        .text = text,
        .x = left,
        .top = top,
        .align = TOOIE_TEXT_LEFT,
        .color = kBodyColor,
        .hasShadow = true,
    };

    TooieText_Draw(gfx, &line);
}

static float DrawKey(Gfx** gfx, const char* use, size_t keyLength, float left, float top) {
    char key[LINE_SIZE];
    const TooieText text = {
        .text = key,
        .x = left,
        .top = top,
        .align = TOOIE_TEXT_LEFT,
        .color = kKeyColor,
        .fill = TOOIE_TEXT_FILL_GOLD,
        .hasShadow = true,
    };

    snprintf(key, sizeof(key), "%.*s", (int)keyLength, use);
    TooieText_Draw(gfx, &text);
    return TooieText_Measure(key, 0.0f) + WORD_GAP;
}

static size_t FindKeyLength(const char* use) {
    const char* colon = strchr(use, ':');

    if (colon == NULL || colon - use >= MAX_KEY_LENGTH) {
        return 0;
    }
    return (size_t)(colon - use) + 1;
}

// Words fill each row up to the right edge; later rows of a use start a little in.
static float DrawUse(Gfx** gfx, const char* use, UseLayout layout) {
    const size_t keyLength = FindKeyLength(use);
    float x = layout.left + ((keyLength > 0) ? DrawKey(gfx, use, keyLength, layout.left, layout.top) : 0.0f);
    float top = layout.top;
    char row[LINE_SIZE] = "";
    char candidate[LINE_SIZE];

    for (const char* word = use + keyLength + strspn(use + keyLength, " "); *word != '\0'; word += strspn(word, " ")) {
        const size_t wordLength = strcspn(word, " ");

        snprintf(candidate, sizeof(candidate), "%s%s%.*s", row, (row[0] != '\0') ? " " : "", (int)wordLength, word);
        if (row[0] != '\0' && x + TooieText_Measure(candidate, 0.0f) > layout.right) {
            DrawPlain(gfx, row, x, top);
            top += ROW_HEIGHT;
            x = layout.left + CONTINUATION_INDENT;
            snprintf(row, sizeof(row), "%.*s", (int)wordLength, word);
        } else {
            memcpy(row, candidate, sizeof(row));
        }
        word += wordLength;
    }
    DrawPlain(gfx, row, x, top);
    return top + ROW_HEIGHT + USE_GAP;
}

static void DrawSpeaker(Gfx** gfx, const TooieFormInfo* info, const TooiePauseInfoView* view) {
    const uint32_t frames = TooiePauseStyle_CountFrames(info->speakerSprite);
    const uint32_t frame = (frames > 1) ? (view->frame / TALK_TICKS_PER_FRAME) % frames : 0;

    TooiePauseStyle_DrawSprite(gfx, info->speakerSprite, frame, view->box.left + PADDING, view->box.top + PADDING,
                               PORTRAIT_SIZE, kSpeakerColor);
}

static void DrawHeading(Gfx** gfx, const TooieFormInfo* info, const TooiePauseInfoView* view) {
    const float left = view->box.left + PADDING * 2 + PORTRAIT_SIZE;
    const float width = view->box.left + view->box.width - PADDING - left;
    const TooieText title = {
        .text = view->title,
        .x = left,
        .top = view->box.top + TITLE_TOP,
        .maxWidth = width,
        .align = TOOIE_TEXT_LEFT,
        .color = kTitleColor,
        .scale = TITLE_SCALE,
        .fill = TOOIE_TEXT_FILL_GOLD,
        .hasShadow = true,
    };
    const TooieText subtitle = {
        .text = info->subtitle,
        .x = left,
        .top = view->box.top + SUBTITLE_TOP,
        .maxWidth = width,
        .align = TOOIE_TEXT_LEFT,
        .color = kSubtitleColor,
        .hasShadow = true,
    };

    TooieText_Draw(gfx, &title);
    TooieText_Draw(gfx, &subtitle);
}

static void DrawBackPrompt(Gfx** gfx, const TooieBox* box) {
    const float right = box->left + box->width - PADDING;
    const float top = box->top + box->height - PROMPT_HEIGHT;

    TooiePauseStyle_DrawPrompt(gfx, TOOIE_SPRITE_B_BUTTON, "Back", right - TooiePauseStyle_MeasurePrompt("Back"), top);
}

void TooiePauseInfo_Draw(Gfx** gfx, const TooiePauseInfoView* view) {
    const TooieFormInfo* info = TooieFormInfo_Get(view->form);
    UseLayout layout = {
        view->box.left + PADDING,
        view->box.left + view->box.width - PADDING,
        view->box.top + BODY_TOP,
    };

    TooiePauseStyle_DrawTextbox(gfx, view->box);
    if (info == NULL) {
        return;
    }
    DrawSpeaker(gfx, info, view);
    DrawHeading(gfx, info, view);
    for (int32_t index = 0; index < TOOIE_FORM_INFO_MAX_USES && info->uses[index] != NULL; index++) {
        layout.top = DrawUse(gfx, info->uses[index], layout);
    }
    DrawBackPrompt(gfx, &view->box);
}
