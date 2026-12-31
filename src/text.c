//
// Fit texts in a given width
//

#include <string.h>
#include <stdio.h>
#include "retrodream.h"
#include "drawing.h"
#include "text.h"

#define DOTS "..."
// in frames
#define SCROLL_PAUSE 60
#define SCROLL_STEP 8

// number of characters which fit in width
static size_t count_start(const char *text, float width) {
    size_t count = 0;
    float used = 0;
    while (text[count] != '\0' && (used += draw_char_width(text[count])) <= width) {
        count++;
    }
    return count;
}

static size_t count_end(const char *text, float width) {
    const size_t len = strlen(text);
    size_t count = 0;
    float used = 0;
    while (count < len && (used += draw_char_width(text[len - count - 1])) <= width) {
        count++;
    }
    return count;
}

void text_shorten(char *dst, size_t size, const char *text, float width, int side) {
    if (text[count_start(text, width)] == '\0') {
        snprintf(dst, size, "%s", text);
        return;
    }
    width -= 3 * draw_char_width('.');
    if (side == TEXT_END) {
        snprintf(dst, size, DOTS"%s", text + strlen(text) - count_end(text, width));
    } else {
        snprintf(dst, size, "%.*s"DOTS, (int) count_start(text, width), text);
    }
}

void text_scroll(char *dst, size_t size, const char *text, float width, int frame) {
    size_t start = 0;
    if (text[count_start(text, width)] != '\0') {
        // from the start to the end of the text, with a pause on both sides
        const int last = (int) (strlen(text) - count_end(text, width));
        const int step = (frame % (2 * SCROLL_PAUSE + last * SCROLL_STEP) - SCROLL_PAUSE) / SCROLL_STEP;
        start = step < 0 ? 0 : step > last ? last : step;
    }
    snprintf(dst, size, "%.*s", (int) count_start(text + start, width), text + start);
}
