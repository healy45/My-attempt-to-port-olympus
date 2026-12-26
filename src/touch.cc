#include "touch.h"

#include <algorithm>
#include <ctype.h>
#include <stack>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "game_config.h"
#include "mouse.h"
#include "svga.h"

namespace fallout {

#define TOUCH_PHASE_BEGAN 0
#define TOUCH_PHASE_MOVED 1
#define TOUCH_PHASE_ENDED 2

#define MAX_TOUCHES 10

#define TAP_MAXIMUM_DURATION 75
#define PAN_MINIMUM_MOVEMENT 4
#define LONG_PRESS_MINIMUM_DURATION 500

struct TouchLocation {
    int x;
    int y;
};

struct Touch {
    bool used;
    SDL_FingerID fingerId;
    TouchLocation startLocation;
    Uint32 startTimestamp;
    TouchLocation currentLocation;
    Uint32 currentTimestamp;
    int phase;
};

static Touch touches[MAX_TOUCHES];
static Gesture currentGesture;
static std::stack<Gesture> gestureEventsQueue;

static bool gUseTouchscreenMode = false;
static bool gUsePanMode = false;

// ---------------------------------------------------------------------------
// On-screen buttons.
//
// [touch_buttons]
// enabled=1
// size=11                  ; button height, percent of the screen height
// button1=rclick,93,35     ; key,x,y  (x/y = center, percent of the screen)
// button2=shift,93,48      ; held while touched; "toggle:shift" latches it
// button3=space,93,61
// (button4 .. button8 accept any SDL key name: t, escape, tab, f6, ...)
// ---------------------------------------------------------------------------

#define MAX_SCREEN_BUTTONS 8

// A key stays down at least this long, so scripts that poll key_pressed() do
// not miss a quick tap.
#define SCREEN_BUTTON_MIN_HOLD 150

struct ScreenButton {
    SDL_Scancode key;
    bool rightClick;
    bool toggle;
    int x;
    int y;
    char label[6];
    bool down;
    bool touched;
    SDL_FingerID fingerId;
    Uint32 pressedAt;
};

static ScreenButton gScreenButtons[MAX_SCREEN_BUTTONS];
static int gScreenButtonsCount = 0;
static int gScreenButtonSize = 11;
static bool gScreenButtonsLoaded = false;
static bool gRightClickPending = false;

static bool screenButtonParse(const char* value, ScreenButton* button)
{
    char name[32];
    int x = 0;
    int y = 0;
    if (sscanf(value, "%31[^,],%d,%d", name, &x, &y) != 3) {
        return false;
    }

    *button = {};
    button->x = x;
    button->y = y;

    for (char* ch = name; *ch != '\0'; ch++) {
        *ch = static_cast<char>(toupper(static_cast<unsigned char>(*ch)));
    }

    const char* key = name;
    if (strncmp(key, "TOGGLE:", 7) == 0) {
        button->toggle = true;
        key += 7;
    }

    snprintf(button->label, sizeof(button->label), "%s", key);

    if (strcmp(key, "RCLICK") == 0 || strcmp(key, "RMB") == 0) {
        button->rightClick = true;
        button->toggle = false;
        snprintf(button->label, sizeof(button->label), "RMB");
        return true;
    }

    if (strcmp(key, "SHIFT") == 0) {
        key = "Left Shift";
    } else if (strcmp(key, "CTRL") == 0) {
        key = "Left Ctrl";
    } else if (strcmp(key, "ALT") == 0) {
        key = "Left Alt";
    } else if (strcmp(key, "ESC") == 0) {
        key = "Escape";
    } else if (strcmp(key, "ENTER") == 0) {
        key = "Return";
    }

    button->key = SDL_GetScancodeFromName(key);
    return button->key != SDL_SCANCODE_UNKNOWN;
}

static void screenButtonsLoad()
{
    if (gScreenButtonsLoaded) {
        return;
    }
    gScreenButtonsLoaded = true;

    bool enabled = true;
    configGetBool(&gGameConfig, "touch_buttons", "enabled", &enabled, true);
    if (!enabled) {
        return;
    }

    configGetInt(&gGameConfig, "touch_buttons", "size", &gScreenButtonSize, 11);
    gScreenButtonSize = std::max(5, std::min(gScreenButtonSize, 25));

    static const char* const defaults[MAX_SCREEN_BUTTONS] = {
        "rclick,93,35",
        "shift,93,48",
        "space,93,61",
    };

    for (int index = 0; index < MAX_SCREEN_BUTTONS; index++) {
        char configKey[16];
        snprintf(configKey, sizeof(configKey), "button%d", index + 1);

        char* value = nullptr;
        const char* spec = defaults[index];
        if (configGetString(&gGameConfig, "touch_buttons", configKey, &value) && value != nullptr) {
            spec = value;
        }

        ScreenButton button;
        if (spec != nullptr && screenButtonParse(spec, &button)) {
            gScreenButtons[gScreenButtonsCount++] = button;
        }
    }
}

static SDL_Rect screenButtonRect(const ScreenButton* button)
{
    int height = screenGetHeight() * gScreenButtonSize / 100;
    int width = height * 3 / 2;
    int x = screenGetWidth() * button->x / 100 - width / 2;
    int y = screenGetHeight() * button->y / 100 - height / 2;
    x = std::max(0, std::min(x, screenGetWidth() - width));
    y = std::max(0, std::min(y, screenGetHeight() - height));
    return { x, y, width, height };
}

// Sends a real SDL keyboard event, so the engine sees the key like any other.
static void screenButtonSetKey(ScreenButton* button, bool down)
{
    button->down = down;

    SDL_Event event;
    SDL_zero(event);
    event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.scancode = button->key;
    event.key.keysym.sym = SDL_GetKeyFromScancode(button->key);
    SDL_PushEvent(&event);
}

// Returns true if the finger landed on a button (the game must not see it).
static bool screenButtonsFingerDown(const SDL_TouchFingerEvent* event)
{
    screenButtonsLoad();

    SDL_Point point = {
        static_cast<int>(event->x * screenGetWidth()),
        static_cast<int>(event->y * screenGetHeight()),
    };

    for (int index = 0; index < gScreenButtonsCount; index++) {
        ScreenButton* button = &(gScreenButtons[index]);
        SDL_Rect rect = screenButtonRect(button);
        if (!SDL_PointInRect(&point, &rect)) {
            continue;
        }

        button->touched = true;
        button->fingerId = event->fingerId;
        button->pressedAt = SDL_GetTicks();

        if (button->rightClick) {
            gRightClickPending = true;
        } else if (button->toggle) {
            screenButtonSetKey(button, !button->down);
        } else if (!button->down) {
            screenButtonSetKey(button, true);
        }

        return true;
    }

    return false;
}

static bool screenButtonsOwnFinger(SDL_FingerID fingerId, bool release)
{
    for (int index = 0; index < gScreenButtonsCount; index++) {
        ScreenButton* button = &(gScreenButtons[index]);
        if (button->touched && button->fingerId == fingerId) {
            if (release) {
                button->touched = false;
            }
            return true;
        }
    }
    return false;
}

static void screenButtonsUpdate()
{
    for (int index = 0; index < gScreenButtonsCount; index++) {
        ScreenButton* button = &(gScreenButtons[index]);
        if (button->down && !button->toggle && !button->touched
            && SDL_GetTicks() - button->pressedAt >= SCREEN_BUTTON_MIN_HOLD) {
            screenButtonSetKey(button, false);
        }
    }
}

bool touch_buttons_take_right_click()
{
    bool pending = gRightClickPending;
    gRightClickPending = false;
    return pending;
}

bool touch_buttons_key_held(SDL_Scancode scancode)
{
    for (int index = 0; index < gScreenButtonsCount; index++) {
        if (gScreenButtons[index].down && gScreenButtons[index].key == scancode) {
            return true;
        }
    }
    return false;
}

// 3x5 font, one octal digit per row.
static int screenButtonGlyph(char ch)
{
    static const int letters[26] = {
        025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227,
        011152, 055655, 044447, 057755, 065555, 025552, 065644, 025573, 065655,
        034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247
    };
    static const int digits[10] = {
        075557, 026227, 061247, 061216, 055711, 074616, 034757, 071222, 075757, 075716
    };
    if (ch >= 'A' && ch <= 'Z') return letters[ch - 'A'];
    if (ch >= '0' && ch <= '9') return digits[ch - '0'];
    return 0;
}

void touch_buttons_render(SDL_Renderer* renderer)
{
    screenButtonsLoad();

    Uint8 r;
    Uint8 g;
    Uint8 b;
    Uint8 a;
    SDL_BlendMode blendMode;
    SDL_GetRenderDrawColor(renderer, &r, &g, &b, &a);
    SDL_GetRenderDrawBlendMode(renderer, &blendMode);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    for (int index = 0; index < gScreenButtonsCount; index++) {
        ScreenButton* button = &(gScreenButtons[index]);
        SDL_Rect rect = screenButtonRect(button);
        bool active = button->down || button->touched;

        SDL_SetRenderDrawColor(renderer, active ? 40 : 0, active ? 110 : 0, 0, 130);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0, 200, 0, 190);
        SDL_RenderDrawRect(renderer, &rect);

        int length = static_cast<int>(strlen(button->label));
        if (length == 0) {
            continue;
        }

        int scale = std::max(1, std::min((rect.w - 6) / (length * 4), rect.h / 12));
        int x = rect.x + (rect.w - (length * 4 - 1) * scale) / 2;
        int y = rect.y + (rect.h - 5 * scale) / 2;
        for (int ch = 0; ch < length; ch++) {
            int glyph = screenButtonGlyph(button->label[ch]);
            for (int row = 0; row < 5; row++) {
                for (int column = 0; column < 3; column++) {
                    if (glyph & (1 << ((4 - row) * 3 + 2 - column))) {
                        SDL_Rect pixel = { x + (ch * 4 + column) * scale, y + row * scale, scale, scale };
                        SDL_RenderFillRect(renderer, &pixel);
                    }
                }
            }
        }
    }

    SDL_SetRenderDrawColor(renderer, r, g, b, a);
    SDL_SetRenderDrawBlendMode(renderer, blendMode);
}

static int find_touch(SDL_FingerID fingerId)
{
    for (int index = 0; index < MAX_TOUCHES; index++) {
        if (touches[index].fingerId == fingerId) {
            return index;
        }
    }
    return -1;
}

static int find_unused_touch_index()
{
    for (int index = 0; index < MAX_TOUCHES; index++) {
        if (!touches[index].used) {
            return index;
        }
    }
    return -1;
}

static TouchLocation touch_get_start_location_centroid(int* indexes, int length)
{
    TouchLocation centroid;
    centroid.x = 0;
    centroid.y = 0;
    for (int index = 0; index < length; index++) {
        centroid.x += touches[indexes[index]].startLocation.x;
        centroid.y += touches[indexes[index]].startLocation.y;
    }
    centroid.x /= length;
    centroid.y /= length;
    return centroid;
}

static TouchLocation touch_get_current_location_centroid(int* indexes, int length)
{
    TouchLocation centroid;
    centroid.x = 0;
    centroid.y = 0;
    for (int index = 0; index < length; index++) {
        centroid.x += touches[indexes[index]].currentLocation.x;
        centroid.y += touches[indexes[index]].currentLocation.y;
    }
    centroid.x /= length;
    centroid.y /= length;
    return centroid;
}

void touch_handle_start(SDL_TouchFingerEvent* event)
{
    // On iOS `fingerId` is an address of underlying `UITouch` object. When
    // `touchesBegan` is called this object might be reused, but with
    // incresed `tapCount` (which is ignored in this implementation).
    if (screenButtonsFingerDown(event)) {
        return;
    }

    int index = find_touch(event->fingerId);
    if (index == -1) {
        index = find_unused_touch_index();
    }

    if (index != -1) {
        Touch* touch = &(touches[index]);
        touch->used = true;
        touch->fingerId = event->fingerId;
        touch->startTimestamp = event->timestamp;
        touch->startLocation.x = static_cast<int>(event->x * screenGetWidth());
        touch->startLocation.y = static_cast<int>(event->y * screenGetHeight());
        touch->currentTimestamp = touch->startTimestamp;
        touch->currentLocation = touch->startLocation;
        touch->phase = TOUCH_PHASE_BEGAN;
    }
}

void touch_handle_move(SDL_TouchFingerEvent* event)
{
    if (screenButtonsOwnFinger(event->fingerId, false)) {
        return;
    }

    int index = find_touch(event->fingerId);
    if (index != -1) {
        Touch* touch = &(touches[index]);
        touch->currentTimestamp = event->timestamp;
        touch->currentLocation.x = static_cast<int>(event->x * screenGetWidth());
        touch->currentLocation.y = static_cast<int>(event->y * screenGetHeight());
        touch->phase = TOUCH_PHASE_MOVED;
    }
}

void touch_handle_end(SDL_TouchFingerEvent* event)
{
    if (screenButtonsOwnFinger(event->fingerId, true)) {
        return;
    }

    int index = find_touch(event->fingerId);
    if (index != -1) {
        Touch* touch = &(touches[index]);
        touch->currentTimestamp = event->timestamp;
        touch->currentLocation.x = static_cast<int>(event->x * screenGetWidth());
        touch->currentLocation.y = static_cast<int>(event->y * screenGetHeight());
        touch->phase = TOUCH_PHASE_ENDED;
    }
}

void touch_process_gesture()
{
    screenButtonsUpdate();

    Uint32 sequenceStartTimestamp = -1;
    int sequenceStartIndex = -1;

    // Find start of sequence (earliest touch).
    for (int index = 0; index < MAX_TOUCHES; index++) {
        if (touches[index].used) {
            if (sequenceStartTimestamp > touches[index].startTimestamp) {
                sequenceStartTimestamp = touches[index].startTimestamp;
                sequenceStartIndex = index;
            }
        }
    }

    if (sequenceStartIndex == -1) {
        return;
    }

    Uint32 sequenceEndTimestamp = -1;
    if (touches[sequenceStartIndex].phase == TOUCH_PHASE_ENDED) {
        sequenceEndTimestamp = touches[sequenceStartIndex].currentTimestamp;

        // Find end timestamp of sequence.
        for (int index = 0; index < MAX_TOUCHES; index++) {
            if (touches[index].used
                && touches[index].startTimestamp >= sequenceStartTimestamp
                && touches[index].startTimestamp <= sequenceEndTimestamp) {
                if (touches[index].phase == TOUCH_PHASE_ENDED) {
                    if (sequenceEndTimestamp < touches[index].currentTimestamp) {
                        sequenceEndTimestamp = touches[index].currentTimestamp;

                        // Start over since we can have fingers missed.
                        index = -1;
                    }
                } else {
                    // Sequence is current.
                    sequenceEndTimestamp = -1;
                    break;
                }
            }
        }
    }

    int active[MAX_TOUCHES];
    int activeCount = 0;

    int ended[MAX_TOUCHES];
    int endedCount = 0;

    // Split participating fingers into two buckets - active fingers (currently
    // on screen) and ended (lifted up).
    for (int index = 0; index < MAX_TOUCHES; index++) {
        if (touches[index].used
            && touches[index].currentTimestamp >= sequenceStartTimestamp
            && touches[index].currentTimestamp <= sequenceEndTimestamp) {
            if (touches[index].phase == TOUCH_PHASE_ENDED) {
                ended[endedCount++] = index;
            } else {
                active[activeCount++] = index;
            }

            // If this sequence is over, unmark participating finger as used.
            if (sequenceEndTimestamp != -1) {
                touches[index].used = false;
            }
        }
    }

    if (currentGesture.type == kPan || currentGesture.type == kLongPress) {
        if (currentGesture.state != kEnded) {
            // For continuous gestures we want number of fingers to remain the
            // same as it was when gesture was recognized.
            if (activeCount == currentGesture.numberOfTouches && endedCount == 0) {
                TouchLocation centroid = touch_get_current_location_centroid(active, activeCount);
                currentGesture.state = kChanged;
                currentGesture.x = centroid.x;
                currentGesture.y = centroid.y;
                gestureEventsQueue.push(currentGesture);
            } else {
                currentGesture.state = kEnded;
                gestureEventsQueue.push(currentGesture);
            }
        }

        // Reset continuous gesture if when current sequence is over.
        if (currentGesture.state == kEnded && sequenceEndTimestamp != -1) {
            currentGesture.type = kUnrecognized;
        }
    } else {
        if (activeCount == 0 && endedCount != 0) {
            // For taps we need all participating fingers to be both started
            // and ended simultaneously (within predefined threshold).
            Uint32 startEarliestTimestamp = -1;
            Uint32 startLatestTimestamp = 0;
            Uint32 endEarliestTimestamp = -1;
            Uint32 endLatestTimestamp = 0;

            for (int index = 0; index < endedCount; index++) {
                startEarliestTimestamp = std::min(startEarliestTimestamp, touches[ended[index]].startTimestamp);
                startLatestTimestamp = std::max(startLatestTimestamp, touches[ended[index]].startTimestamp);
                endEarliestTimestamp = std::min(endEarliestTimestamp, touches[ended[index]].currentTimestamp);
                endLatestTimestamp = std::max(endLatestTimestamp, touches[ended[index]].currentTimestamp);
            }

            if (startLatestTimestamp - startEarliestTimestamp <= TAP_MAXIMUM_DURATION
                && endLatestTimestamp - endEarliestTimestamp <= TAP_MAXIMUM_DURATION) {
                TouchLocation currentCentroid = touch_get_current_location_centroid(ended, endedCount);

                currentGesture.type = kTap;
                currentGesture.state = kEnded;
                currentGesture.numberOfTouches = endedCount;
                currentGesture.x = currentCentroid.x;
                currentGesture.y = currentCentroid.y;
                gestureEventsQueue.push(currentGesture);

                // Reset tap gesture immediately.
                currentGesture.type = kUnrecognized;
            }
        } else if (activeCount != 0 && endedCount == 0) {
            TouchLocation startCentroid = touch_get_start_location_centroid(active, activeCount);
            TouchLocation currentCentroid = touch_get_current_location_centroid(active, activeCount);

            // Disambiguate between pan and long press.
            if (abs(currentCentroid.x - startCentroid.x) >= PAN_MINIMUM_MOVEMENT
                || abs(currentCentroid.y - startCentroid.y) >= PAN_MINIMUM_MOVEMENT) {
                currentGesture.type = kPan;
                currentGesture.state = kBegan;
                currentGesture.numberOfTouches = activeCount;
                currentGesture.x = currentCentroid.x;
                currentGesture.y = currentCentroid.y;
                gestureEventsQueue.push(currentGesture);
            } else if (SDL_GetTicks() - touches[active[0]].startTimestamp >= LONG_PRESS_MINIMUM_DURATION) {
                currentGesture.type = kLongPress;
                currentGesture.state = kBegan;
                currentGesture.numberOfTouches = activeCount;
                currentGesture.x = currentCentroid.x;
                currentGesture.y = currentCentroid.y;
                gestureEventsQueue.push(currentGesture);
            }

            if (gUseTouchscreenMode) {
                mouseHideCursor();
                _mouse_set_position(currentCentroid.x, currentCentroid.y);
                mouseShowCursor();
            }
        }
    }
}

bool touch_get_gesture(Gesture* gesture)
{
    if (gestureEventsQueue.empty()) {
        return false;
    }

    *gesture = gestureEventsQueue.top();
    gestureEventsQueue.pop();

    return true;
}

void touch_set_touchscreen_mode(const bool value)
{
    gUseTouchscreenMode = value;
}

bool touch_get_touchscreen_mode()
{
    return gUseTouchscreenMode;
}

void touch_set_pan_mode(const bool value)
{
    gUsePanMode = value;
}

bool touch_get_pan_mode()
{
    return gUsePanMode;
}
} // namespace fallout
