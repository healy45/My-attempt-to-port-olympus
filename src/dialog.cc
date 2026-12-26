#include "dialog.h"

#include <string.h>

#include "color.h"
#include "datafile.h"
#include "draw.h"
#include "game.h"
#include "input.h"
#include "kb.h"
#include "memory_manager.h"
#include "scheduler.h"
#include "mouse.h"
#include "movie.h"
#include "platform_compat.h"
#include "svga.h"
#include "text_font.h"
#include "window.h"
#include "window_manager.h"

namespace fallout {

// 0x501623
const float flt_501623 = 31.0;

// 0x501627
const float flt_501627 = 31.0;

// 0x5184B4 tods
int _tods = -1;

// 0x5184B8 topDialogLine
int _topDialogLine = 0;

// 0x5184BC topDialogReply
int _topDialogReply = 0;

// 0x5184E4 replyWinDrawCallback.
DialogFunc1* _replyWinDrawCallback = nullptr;

// 0x5184E8 optionsWinDrawCallback
DialogFunc2* _optionsWinDrawCallback = nullptr;

// 0x5184EC defaultBorderX
int gDialogBorderX = 7;

// 0x5184F0 defaultBorderY
int gDialogBorderY = 7;

// 0x5184F4 defaultSpacing
int gDialogOptionSpacing = 5;

// 0x5184F8 replyRGBset
int _replyRGBset = 0;

// 0x5184FC optionRGBset
int _optionRGBset = 0;

// 0x518500 exitDialog
int _exitDialog = 0;

// 0x518504 inDialog
int _inDialog = 0;

// 0x518508 mediaFlag
int _mediaFlag = 2;

// 0x56DAE0 dialog
STRUCT_56DAE0 _dialog[4];

// Reply flags.
//
// 0x56DB60 defaultOption
short word_56DB60;

// 0x56DB64 w_option_win
int dword_56DB64;

// 0x56DB68 h_option_win
int dword_56DB68;

// 0x56DB6C x_option_win
int dword_56DB6C;

// 0x56DB70 y_option_win
int dword_56DB70;

// 0x56DB74 pcx_option_win
char* off_56DB74;

// 0x56DB7C
int dword_56DB7C;

// 0x56DB80 heightFrom
int dword_56DB80;

// 0x56DB84
int dword_56DB84;

// 0x56DB88
int dword_56DB88;

// 0x56DB8C
char* off_56DB8C;

// 0x56DB90 replyPlaying
int _replyPlaying;

// 0x56DB94 replyWin
int _replyWin = -1;

// 0x56DB98 replyG
int gDialogReplyColorG;

// 0x56DB9C replyB
int gDialogReplyColorB;

// 0x56DBA4 optionG
int gDialogOptionColorG;

// 0x56DBA8 replyR
int gDialogReplyColorR;

// 0x56DBAC optionB
int gDialogOptionColorB;

// 0x56DBB0 optionR
int gDialogOptionColorR;

// 0x56DBB4 downButton
int _downButton;

// 0x56DBB8
int dword_56DBB8;

// 0x56DBBC
int dword_56DBBC;

// 0x56DBC0
char* off_56DBC0;

// 0x56DBC4
char* off_56DBC4;

// 0x56DBC8
char* off_56DBC8;

// 0x56DBCC
char* off_56DBCC;

// 0x56DBD0 replyTitleDefault
char* gDialogReplyTitle;

// 0x56DBD4 upButton
int _upButton;

// 0x56DBD8
int dword_56DBD8;

// 0x56DBDC
int dword_56DBDC;

// 0x56DBE0 mem
char* off_56DBE0;

// 0x56DBE4
char* off_56DBE4;

// 0x56DBE8
char* off_56DBE8;

// 0x56DBEC
char* off_56DBEC;

// 0x42F434 getReply
STRUCT_56DAE0_FIELD_4* _getReply()
{
    STRUCT_56DAE0_FIELD_4* v0;
    STRUCT_56DAE0_FIELD_4_FIELD_C* v1;

    v0 = &(_dialog[_tods].field_4[_dialog[_tods].field_C]);
    if (v0->field_C == nullptr) {
        v0->field_14 = 1;
        v1 = (STRUCT_56DAE0_FIELD_4_FIELD_C*)internal_malloc_safe(sizeof(STRUCT_56DAE0_FIELD_4_FIELD_C), __FILE__, __LINE__); // "..\\int\\DIALOG.C", 789
    } else {
        v0->field_14++;
        v1 = (STRUCT_56DAE0_FIELD_4_FIELD_C*)internal_realloc_safe(v0->field_C, sizeof(STRUCT_56DAE0_FIELD_4_FIELD_C) * v0->field_14, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 793
    }
    v0->field_C = v1;

    return v0;
}

// Adds a new reply (a "node") to the current dialog level and makes it the
// current one, so following say_option calls attach to it.
//
// Replaces the missing `_replyAddNew` of the original engine.
static void _replyAddNew(const char* name, const char* text)
{
    STRUCT_56DAE0* dialog = &(_dialog[_tods]);

    int index = dialog->field_8;
    STRUCT_56DAE0_FIELD_4* replies;
    if (dialog->field_4 == nullptr) {
        replies = (STRUCT_56DAE0_FIELD_4*)internal_malloc_safe(sizeof(STRUCT_56DAE0_FIELD_4), __FILE__, __LINE__);
    } else {
        replies = (STRUCT_56DAE0_FIELD_4*)internal_realloc_safe(dialog->field_4, sizeof(STRUCT_56DAE0_FIELD_4) * (index + 1), __FILE__, __LINE__);
    }

    dialog->field_4 = replies;
    dialog->field_8 = index + 1;
    dialog->field_C = index;

    STRUCT_56DAE0_FIELD_4* reply = &(replies[index]);
    memset(reply, 0, sizeof(*reply));

    if (text != nullptr) {
        char* textCopy = (char*)internal_malloc_safe(strlen(text) + 1, __FILE__, __LINE__);
        strcpy(textCopy, text);
        reply->field_0 = textCopy;
    }

    if (name != nullptr) {
        reply->field_4 = (char*)internal_malloc_safe(strlen(name) + 1, __FILE__, __LINE__);
        strcpy(reply->field_4, name);
    }

    // field_10 is unused by the rest of the code, so it carries the text
    // alignment (say_reply_flags) of this reply.
    reply->field_10 = word_56DB60;
    reply->field_18 = windowGetFont();
}

// ---------------------------------------------------------------------------
// Script dialog user interface (say_start / say_reply / say_option / say_end).
//
// Scripts such as Olympus' Hand Made System build their own reply and option
// windows with say_reply_window / say_option_window and expect the engine to
// draw the text and report which option was clicked.
// ---------------------------------------------------------------------------

// Text colour of each dialog level, taken from the script's setTextColor at
// say_start. The global say_reply_color/say_option_color values are not used
// because the game's own dialog screen leaves them set to gray.
static Color gScriptDialogColors[4];

#define DIALOG_OPTION_EVENT_BASE 2000
#define DIALOG_CONTINUE_EVENT 3000
#define DIALOG_MAX_OPTION_BUTTONS 64

typedef struct DialogUi {
    int replyWindow;
    int optionWindow;
    int replyWidth;
    int replyHeight;
    int optionWidth;
    int optionHeight;
    unsigned char* replyBackground;
    int replyBackgroundWidth;
    int replyBackgroundHeight;
    unsigned char* optionBackground;
    int optionBackgroundWidth;
    int optionBackgroundHeight;
    int buttons[DIALOG_MAX_OPTION_BUTTONS];
    int buttonCount;
    int continueButton;
} DialogUi;

static ColorWithFlags dialogGetTextColor()
{
    return gScriptDialogColors[_tods & 3] | DRAW_TEXT_FLAG_NO_BG;
}

// Word-wraps `text` into the given width and (optionally) prints it. Returns
// the height in pixels taken by the text.
static int dialogPrintText(int win, char* text, int font, int x, int y, int width, int maxY, ColorWithFlags color, int alignment, bool draw)
{
    if (text == nullptr || text[0] == '\0' || width <= 0) {
        return 0;
    }

    if (alignment < TEXT_ALIGNMENT_LEFT || alignment > TEXT_ALIGNMENT_CENTER) {
        alignment = TEXT_ALIGNMENT_LEFT;
    }

    int oldFont = windowGetFont();
    windowSetFont(font);

    int linesCount = 0;
    char** lines = windowWordWrap(text, width, 0, &linesCount);
    int lineHeight = fontGetLineHeight();

    if (draw && lines != nullptr) {
        for (int index = 0; index < linesCount; index++) {
            windowPrintBuf(win, lines[index], static_cast<int>(strlen(lines[index])), width, maxY, x, y + index * lineHeight, color, static_cast<TextAlignment>(alignment));
        }
    }

    if (lines != nullptr) {
        windowFreeWordList(lines, linesCount);
    }

    windowSetFont(oldFont);

    return linesCount * lineHeight;
}

static unsigned char* dialogLoadImage(const char* path, int* width, int* height)
{
    *width = 0;
    *height = 0;

    if (path == nullptr || path[0] == '\0') {
        return nullptr;
    }

    return datafileRead(const_cast<char*>(path), width, height);
}

static void dialogPaintBackground(int win, int width, int height, unsigned char* image, int imageWidth, int imageHeight)
{
    unsigned char* buffer = windowGetBuffer(win);
    if (buffer == nullptr) {
        return;
    }

    memset(buffer, 0, width * height);

    if (image != nullptr) {
        int copyWidth = imageWidth < width ? imageWidth : width;
        int copyHeight = imageHeight < height ? imageHeight : height;
        blitBufferToBuffer(image, copyWidth, copyHeight, imageWidth, buffer, width);
    }
}

static void dialogDestroyButtons(DialogUi* ui)
{
    for (int index = 0; index < ui->buttonCount; index++) {
        buttonDestroy(ui->buttons[index]);
    }
    ui->buttonCount = 0;

    if (ui->continueButton != -1) {
        buttonDestroy(ui->continueButton);
        ui->continueButton = -1;
    }
}

// Opens the reply and option windows requested by the script (or reasonable
// defaults when it did not request any).
static void dialogOpenWindows(DialogUi* ui)
{
    ui->replyWindow = -1;
    ui->optionWindow = -1;
    ui->buttonCount = 0;
    ui->continueButton = -1;

    ui->replyWidth = dword_56DB7C;
    ui->replyHeight = dword_56DB80;
    int replyX = dword_56DB84;
    int replyY = dword_56DB88;

    ui->optionWidth = dword_56DB64;
    ui->optionHeight = dword_56DB68;
    int optionX = dword_56DB6C;
    int optionY = dword_56DB70;

    if (ui->replyWidth <= 0 || ui->replyHeight <= 0) {
        ui->replyWidth = 400;
        ui->replyHeight = 150;
        replyX = 20;
        replyY = 20;
    }

    if (ui->optionWidth <= 0 || ui->optionHeight <= 0) {
        ui->optionWidth = 400;
        ui->optionHeight = 200;
        optionX = 20;
        optionY = 180;
    }

    ui->replyBackground = dialogLoadImage(off_56DB8C, &(ui->replyBackgroundWidth), &(ui->replyBackgroundHeight));
    ui->optionBackground = dialogLoadImage(off_56DB74, &(ui->optionBackgroundWidth), &(ui->optionBackgroundHeight));

    ui->replyWindow = windowCreate(replyX, replyY, ui->replyWidth, ui->replyHeight, static_cast<ColorWithFlags>(256), WINDOW_MOVE_ON_TOP);
    ui->optionWindow = windowCreate(optionX, optionY, ui->optionWidth, ui->optionHeight, static_cast<ColorWithFlags>(256), WINDOW_MOVE_ON_TOP);
}

static void dialogCloseWindows(DialogUi* ui)
{
    dialogDestroyButtons(ui);

    if (ui->optionWindow != -1) {
        windowDestroy(ui->optionWindow);
        ui->optionWindow = -1;
    }

    if (ui->replyWindow != -1) {
        windowDestroy(ui->replyWindow);
        ui->replyWindow = -1;
    }

    if (ui->replyBackground != nullptr) {
        internal_free_safe(ui->replyBackground, __FILE__, __LINE__);
        ui->replyBackground = nullptr;
    }

    if (ui->optionBackground != nullptr) {
        internal_free_safe(ui->optionBackground, __FILE__, __LINE__);
        ui->optionBackground = nullptr;
    }
}

// Draws the reply text and its options, and creates one button per visible
// option. Options that do not fit in the option window are not shown (scripts
// that need paging, like the Hand Made System, add their own MORE/BACK options).
static void dialogRender(DialogUi* ui, STRUCT_56DAE0_FIELD_4* reply)
{
    dialogDestroyButtons(ui);

    if (ui->replyWindow != -1) {
        dialogPaintBackground(ui->replyWindow, ui->replyWidth, ui->replyHeight, ui->replyBackground, ui->replyBackgroundWidth, ui->replyBackgroundHeight);

        // say_reply_title goes above the reply text.
        int titleHeight = dialogPrintText(ui->replyWindow,
            gDialogReplyTitle,
            reply->field_18,
            gDialogBorderX,
            gDialogBorderY,
            ui->replyWidth - gDialogBorderX * 2,
            ui->replyHeight,
            dialogGetTextColor(),
            TEXT_ALIGNMENT_CENTER,
            true);

        dialogPrintText(ui->replyWindow,
            static_cast<char*>(reply->field_0),
            reply->field_18,
            gDialogBorderX,
            gDialogBorderY + titleHeight,
            ui->replyWidth - gDialogBorderX * 2,
            ui->replyHeight,
            dialogGetTextColor(),
            reply->field_10,
            true);
    }

    if (ui->optionWindow != -1) {
        dialogPaintBackground(ui->optionWindow, ui->optionWidth, ui->optionHeight, ui->optionBackground, ui->optionBackgroundWidth, ui->optionBackgroundHeight);

        int textWidth = ui->optionWidth - gDialogBorderX * 2;
        int bottom = ui->optionHeight - gDialogBorderY;
        int y = gDialogBorderY;

        for (int index = 0; index < reply->field_14 && index < DIALOG_MAX_OPTION_BUTTONS; index++) {
            STRUCT_56DAE0_FIELD_4_FIELD_C* option = &(reply->field_C[index]);

            int height = dialogPrintText(ui->optionWindow, option->field_0, option->field_18, gDialogBorderX, y, textWidth, ui->optionHeight, dialogGetTextColor(), option->field_1A, false);
            if (height == 0) {
                continue;
            }

            if (y + height > bottom && index > 0) {
                break;
            }

            dialogPrintText(ui->optionWindow, option->field_0, option->field_18, gDialogBorderX, y, textWidth, ui->optionHeight, dialogGetTextColor(), option->field_1A, true);

            ui->buttons[ui->buttonCount] = buttonCreate(ui->optionWindow,
                gDialogBorderX,
                y,
                textWidth,
                height,
                -1,
                -1,
                -1,
                DIALOG_OPTION_EVENT_BASE + index,
                nullptr,
                nullptr,
                nullptr,
                BUTTON_FLAG_TRANSPARENT);
            if (ui->buttons[ui->buttonCount] != -1) {
                ui->buttonCount++;
            }

            y += height + gDialogOptionSpacing;
        }
    }

    // A reply without options is just a message: let the player dismiss it
    // by tapping it.
    if (reply->field_14 == 0 && ui->replyWindow != -1) {
        ui->continueButton = buttonCreate(ui->replyWindow, 0, 0, ui->replyWidth, ui->replyHeight, -1, -1, -1, DIALOG_CONTINUE_EVENT, nullptr, nullptr, nullptr, BUTTON_FLAG_TRANSPARENT);
    }

    if (ui->replyWindow != -1) {
        windowRefresh(ui->replyWindow);
    }

    if (ui->optionWindow != -1) {
        windowRefresh(ui->optionWindow);
    }
}

// 0x42F4C0 replyAddOption
void _replyAddOption(const char* a1, const char* a2, int a3)
{
    STRUCT_56DAE0_FIELD_4* v18;
    int v17;
    char* v14;
    char* v15;

    v18 = _getReply();
    v17 = v18->field_14 - 1;
    v18->field_C[v17].kind = 2;

    if (a1 != nullptr) {
        v14 = (char*)internal_malloc_safe(strlen(a1) + 1, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 805
        strcpy(v14, a1);
        v18->field_C[v17].field_0 = v14;
    } else {
        v18->field_C[v17].field_0 = nullptr;
    }

    if (a2 != nullptr) {
        v15 = (char*)internal_malloc_safe(strlen(a2) + 1, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 810
        strcpy(v15, a2);
        v18->field_C[v17].string = v15;
    } else {
        v18->field_C[v17].string = nullptr;
    }

    v18->field_C[v17].field_18 = windowGetFont();
    v18->field_C[v17].field_1A = word_56DB60;
    v18->field_C[v17].field_14 = a3;
}

// 0x42F624 replyAddOptionProc
void _replyAddOptionProc(const char* a1, int a2, int a3)
{
    STRUCT_56DAE0_FIELD_4* v5;
    int v13;
    char* v11;

    v5 = _getReply();
    v13 = v5->field_14 - 1;

    v5->field_C[v13].kind = 1;

    if (a1 != nullptr) {
        v11 = (char*)internal_malloc_safe(strlen(a1) + 1, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 830
        strcpy(v11, a1);
        v5->field_C[v13].field_0 = v11;
    } else {
        v5->field_C[v13].field_0 = nullptr;
    }

    v5->field_C[v13].proc = a2;

    v5->field_C[v13].field_18 = windowGetFont();
    v5->field_C[v13].field_1A = word_56DB60;
    v5->field_C[v13].field_14 = a3;
}

// 0x42F714 optionFree
void _optionFree(STRUCT_56DAE0_FIELD_4_FIELD_C* a1)
{
    if (a1->field_0 != nullptr) {
        internal_free_safe(a1->field_0, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 844
    }

    if (a1->kind == 2) {
        if (a1->string != nullptr) {
            internal_free_safe(a1->string, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 846
        }
    }
}

// 0x42F754 replyFree
void _replyFree()
{
    int i;
    int j;
    STRUCT_56DAE0* ptr;
    STRUCT_56DAE0_FIELD_4* v6;

    ptr = &(_dialog[_tods]);
    for (i = 0; i < ptr->field_8; i++) {
        v6 = &(_dialog[_tods].field_4[i]);

        if (v6->field_C != nullptr) {
            for (j = 0; j < v6->field_14; j++) {
                _optionFree(&(v6->field_C[j]));
            }

            internal_free_safe(v6->field_C, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 857
        }

        if (v6->field_8 != nullptr) {
            internal_free_safe(v6->field_8, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 860
        }

        if (v6->field_4 != nullptr) {
            internal_free_safe(v6->field_4, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 862
        }

        if (v6->field_0 != nullptr) {
            internal_free_safe(v6->field_0, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 864
        }
    }

    if (ptr->field_4 != nullptr) {
        internal_free_safe(ptr->field_4, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 867
    }
}

// 0x42FB94 endDialog
int _endDialog()
{
    if (_tods == -1) {
        return -1;
    }

    _topDialogReply = _dialog[_tods].field_10;
    _replyFree();

    if (gDialogReplyTitle != nullptr) {
        internal_free_safe(gDialogReplyTitle, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 986
        gDialogReplyTitle = nullptr;
    }

    --_tods;

    return 0;
}

// 0x42FC70 printLine
void _printLine(int win, char** strings, int strings_num, int a4, int a5, int a6, int a7, ColorWithFlags color, TextAlignment textAlignment)
{
    int i;
    int v11;

    for (i = 0; i < strings_num; i++) {
        v11 = a7 + i * fontGetLineHeight();
        windowPrintBuf(win, strings[i], strlen(strings[i]), a4, a5 + a7, a6, v11, color, textAlignment);
    }
}

// 0x42FCF0 printStr
void _printStr(int win, char* a2, int a3, int a4, int a5, int a6, ColorWithFlags color, TextAlignment textAlignment, int a9)
{
    char** strings;
    int strings_num;

    strings = windowWordWrap(a2, a3, 0, &strings_num);
    _printLine(win, strings, strings_num, a3, a4, a5, a6, color, textAlignment);
    windowFreeWordList(strings, strings_num);
}

// 0x430104 abortReply
int _abortReply(int a1)
{
    int result;
    int y;
    int x;

    if (_replyPlaying == 2) {
        return _moviePlaying() == 0;
    } else if (_replyPlaying == 3) {
        return 1;
    }

    result = 1;
    if (a1) {
        if (_replyWin != -1) {
            if ((mouseGetEvent() & MouseButtonEvent::LeftButtonUp) == MouseButtonEvent::None) {
                result = 0;
            } else {
                mouseGetPosition(&x, &y);

                if (windowGetAtPoint(x, y) != _replyWin) {
                    result = 0;
                }
            }
        }
    }
    return result;
}

// 0x430180 endReply
void _endReply()
{
    if (_replyPlaying != 2) {
        if (_replyPlaying == 1) {
            if (!(_mediaFlag & 2) && _replyWin != -1) {
                windowDestroy(_replyWin);
                _replyWin = -1;
            }
        } else if (_replyPlaying != 3 && _replyWin != -1) {
            windowDestroy(_replyWin);
            _replyWin = -1;
        }
    }
}

// 0x4301E8 drawStr
void _drawStr(int win, char* str, int font, int width, int height, int left, int top, ColorWithFlags color, TextAlignment textAlignment, int a10)
{
    int old_font;
    Rect rect;

    old_font = windowGetFont();
    windowSetFont(font);

    _printStr(win, str, width, height, left, top, color, textAlignment, a10);

    rect.left = left;
    rect.top = top;
    rect.right = width + left;
    rect.bottom = height + top;
    windowRefreshRect(win, &rect);
    windowSetFont(old_font);
}

// 0x430D40 dialogStart
int _dialogStart(Program* a1)
{
    STRUCT_56DAE0* ptr;

    if (_tods == 3) {
        return 1;
    }

    _tods++;

    ptr = &(_dialog[_tods]);
    gScriptDialogColors[_tods & 3] = scriptWindowGetTextColor();

    ptr->field_0 = a1;
    ptr->field_4 = nullptr;
    ptr->field_8 = 0;
    ptr->field_C = -1;
    ptr->field_10 = -1;
    ptr->field_14 = 1;
    ptr->field_18 = 1;

    return 0;
}

// 0x430DB8 dialogRestart
int _dialogRestart()
{
    if (_tods == -1) {
        return 1;
    }

    _dialog[_tods].field_10 = 0;

    return 0;
}

// 0x430DE4 dialogGotoReply
int _dialogGotoReply(const char* a1)
{
    STRUCT_56DAE0* ptr;
    STRUCT_56DAE0_FIELD_4* v5;
    int i;

    if (_tods == -1) {
        return 1;
    }

    if (a1 != nullptr) {
        ptr = &(_dialog[_tods]);
        for (i = 0; i < ptr->field_8; i++) {
            v5 = &(ptr->field_4[i]);
            if (v5->field_4 != nullptr && compat_stricmp(v5->field_4, a1) == 0) {
                ptr->field_10 = i;
                return 0;
            }
        }

        return 1;
    }

    _dialog[_tods].field_10 = 0;

    return 0;
}

// 0x430E84 dialogTitle
int dialogSetReplyTitle(const char* a1)
{
    if (gDialogReplyTitle != nullptr) {
        internal_free_safe(gDialogReplyTitle, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2561
    }

    if (a1 != nullptr) {
        gDialogReplyTitle = (char*)internal_malloc_safe(strlen(a1) + 1, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2564
        strcpy(gDialogReplyTitle, a1);
    } else {
        gDialogReplyTitle = nullptr;
    }

    return 0;
}

// 0x430EFC dialogReply
int _dialogReply(const char* a1, const char* a2)
{
    if (_tods == -1) {
        return 1;
    }

    _replyAddNew(a1, a2);

    return 0;
}

// 0x430F04 dialogOption
int _dialogOption(const char* a1, const char* a2)
{
    if (_dialog[_tods].field_C == -1) {
        return 0;
    }

    _replyAddOption(a1, a2, 0);

    return 0;
}

// 0x430F38 dialogOptionProc
int _dialogOptionProc(const char* a1, int a2)
{
    if (_dialog[_tods].field_C == -1) {
        return 1;
    }

    _replyAddOptionProc(a1, a2, 0);

    return 0;
}

// 0x430FD4 dialogMessage
int dialogMessage(const char* a1, const char* a2, int timeout)
{
    // TODO: say_message is not implemented; no-op instead of a script error.
    return 0;
}

// say_end: shows the current reply with its options and processes the
// player's choices until the script (or an option) ends the dialog.
//
// Options come in two kinds: a node name (jump to the reply with that name)
// or a script procedure (executed in the dialog's program, which can then call
// say_goto_reply, say_restart or say_quit).
//
// 0x431088
int dialogGo(int a1)
{
    if (_tods == -1) {
        return -1;
    }

    const int level = _tods;
    Program* program = _dialog[level].field_0;

    if (_dialog[level].field_8 == 0) {
        _endDialog();
        return 0;
    }

    int startReply = _dialog[level].field_10;
    if (a1 != 0) {
        startReply = (a1 >> 16) & 0xFFFF;
    }

    if (startReply < 0 || startReply >= _dialog[level].field_8) {
        startReply = 0;
    }

    _dialog[level].field_10 = startReply;

    const int oldInDialog = _inDialog;
    const int oldExitDialog = _exitDialog;
    _inDialog = 1;
    _exitDialog = 0;

    DialogUi ui;
    memset(&ui, 0, sizeof(ui));
    dialogOpenWindows(&ui);

    while (_exitDialog == 0 && _game_user_wants_to_quit == GAME_QUIT_REQUEST_NONE) {
        STRUCT_56DAE0* dialog = &(_dialog[level]);

        int current = dialog->field_10;
        if (current < 0 || current >= dialog->field_8) {
            break;
        }

        STRUCT_56DAE0_FIELD_4* reply = &(dialog->field_4[current]);
        bool hasOptions = reply->field_14 > 0;
        bool hasText = reply->field_0 != nullptr && static_cast<char*>(reply->field_0)[0] != '\0';

        dialogRender(&ui, reply);

        if (hasOptions && ui.buttonCount == 0) {
            // Nothing could be clicked: leave instead of waiting forever.
            break;
        }

        if (!hasOptions && !hasText) {
            // Empty reply without options (for example a "exit" node).
            break;
        }

        int selected = -1;
        bool dismissed = false;
        while (selected == -1 && !dismissed && _exitDialog == 0 && _game_user_wants_to_quit == GAME_QUIT_REQUEST_NONE) {
            int input = inputGetInput();
            if (input >= DIALOG_OPTION_EVENT_BASE && input < DIALOG_OPTION_EVENT_BASE + DIALOG_MAX_OPTION_BUTTONS) {
                selected = input - DIALOG_OPTION_EVENT_BASE;
            } else if (input == KEY_ESCAPE || (!hasOptions && (input == DIALOG_CONTINUE_EVENT || input == KEY_RETURN))) {
                dismissed = true;
            }

            // Present the frame. Without this the screen never changes and
            // the game looks frozen while the dialog waits for input.
            scheduler.finishUpdate();
        }

        if (selected == -1) {
            break;
        }

        // Copy what we need: the script may add replies (and reallocate the
        // array) while it runs.
        STRUCT_56DAE0_FIELD_4_FIELD_C* option = &(reply->field_C[selected]);
        int kind = option->kind;
        int proc = option->proc;
        char* nodeName = nullptr;
        if (kind == 2 && option->string != nullptr) {
            nodeName = strdup_safe(option->string, __FILE__, __LINE__);
        }

        if (kind == 1) {
            const int repliesBefore = _dialog[level].field_8;
            const int currentBefore = _dialog[level].field_10;

            programExecuteProcedure(program, proc);

            if (_dialog[level].field_8 > repliesBefore) {
                // The procedure said a new reply: show it.
                _dialog[level].field_10 = repliesBefore;
            } else if (_dialog[level].field_10 == currentBefore) {
                // No new reply and no jump (for example the Hand Made
                // System's Node_Exit): the dialog is over.
                break;
            }
        } else {
            bool found = nodeName != nullptr && nodeName[0] != '\0' && _dialogGotoReply(nodeName) == 0;
            if (nodeName != nullptr) {
                internal_free_safe(nodeName, __FILE__, __LINE__);
            }

            if (!found) {
                break;
            }
        }
    }

    dialogCloseWindows(&ui);

    _topDialogLine = 0;

    while (_tods >= level) {
        _endDialog();
    }

    _inDialog = oldInDialog;
    _exitDialog = oldExitDialog;

    return 0;
}

// 0x431184 dialogGetExitPoint
int _dialogGetExitPoint()
{
    return _topDialogLine + (_topDialogReply << 16);
}

// 0x431198 dialogQuit
int _dialogQuit()
{
    if (_inDialog) {
        _exitDialog = 1;
    } else {
        _endDialog();
    }

    return 0;
}

// 0x4311B8 dialogSetOptionWindow
int dialogSetOptionWindow(int a1, int a2, int a3, int a4, char* a5)
{
    dword_56DB6C = a1;
    dword_56DB70 = a2;
    dword_56DB64 = a3;
    dword_56DB68 = a4;
    off_56DB74 = a5;
    return 0;
}

// 0x4311E0 dialogSetReplyWindow
int dialogSetReplyWindow(int a1, int a2, int a3, int a4, char* a5)
{
    dword_56DB84 = a1;
    dword_56DB88 = a2;
    dword_56DB7C = a3;
    dword_56DB80 = a4;
    off_56DB8C = a5;

    return 0;
}

// 0x431208 dialogSetBorder
int dialogSetBorder(int a1, int a2)
{
    gDialogBorderX = a1;
    gDialogBorderY = a2;

    return 0;
}

// 0x431218 dialogSetScrollUp
int _dialogSetScrollUp(int a1, int a2, char* a3, char* a4, char* a5, char* a6, int a7)
{
    _upButton = a1;
    dword_56DBD8 = a2;

    if (off_56DBE0 != nullptr) {
        internal_free_safe(off_56DBE0, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2750
    }
    off_56DBE0 = a3;

    if (off_56DBE4 != nullptr) {
        internal_free_safe(off_56DBE4, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2752
    }
    off_56DBE4 = a4;

    if (off_56DBE8 != nullptr) {
        internal_free_safe(off_56DBE8, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2754
    }
    off_56DBE8 = a5;

    if (off_56DBEC != nullptr) {
        internal_free_safe(off_56DBEC, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2756
    }
    off_56DBEC = a6;

    dword_56DBDC = a7;

    return 0;
}

// 0x4312C0 dialogSetScrollDown
int _dialogSetScrollDown(int a1, int a2, char* a3, char* a4, char* a5, char* a6, int a7)
{
    _downButton = a1;
    dword_56DBB8 = a2;

    if (off_56DBC0 != nullptr) {
        internal_free_safe(off_56DBC0, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2765
    }
    off_56DBC0 = a3;

    if (off_56DBC4 != nullptr) {
        internal_free_safe(off_56DBC4, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2767
    }
    off_56DBC4 = a4;

    if (off_56DBC8 != nullptr) {
        internal_free_safe(off_56DBC8, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2769
    }
    off_56DBC8 = a5;

    if (off_56DBCC != nullptr) {
        internal_free_safe(off_56DBCC, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2771
    }
    off_56DBCC = a6;

    dword_56DBBC = a7;

    return 0;
}

// 0x431368 dialogSetSpacing
int dialogSetOptionSpacing(int value)
{
    gDialogOptionSpacing = value;

    return 0;
}

// 0x431370 dialogSetOptionColor
int dialogSetOptionColor(float a1, float a2, float a3)
{
    gDialogOptionColorR = (int)(a1 * flt_501623);
    gDialogOptionColorG = (int)(a2 * flt_501623);
    gDialogOptionColorB = (int)(a3 * flt_501623);

    _optionRGBset = 1;

    return 0;
}

// 0x4313C8 dialogSetReplyColor
int dialogSetReplyColor(float a1, float a2, float a3)
{
    gDialogReplyColorR = (int)(a1 * flt_501627);
    gDialogReplyColorG = (int)(a2 * flt_501627);
    gDialogReplyColorB = (int)(a3 * flt_501627);

    _replyRGBset = 1;

    return 0;
}

// 0x431420 dialogSetOptionFlags
int _dialogSetOptionFlags(int flags)
{
    word_56DB60 = flags & 0xFFFF;

    return 1;
}

// 0x431430
void dialogInit()
{
}

// 0x431434 dialogClose
void _dialogClose()
{
    if (off_56DBE0) {
        internal_free_safe(off_56DBE0, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2818
    }

    if (off_56DBE4) {
        internal_free_safe(off_56DBE4, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2819
    }

    if (off_56DBE8) {
        internal_free_safe(off_56DBE8, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2820
    }

    if (off_56DBEC) {
        internal_free_safe(off_56DBEC, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2821
    }

    if (off_56DBC0) {
        internal_free_safe(off_56DBC0, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2823
    }

    if (off_56DBC4) {
        internal_free_safe(off_56DBC4, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2824
    }

    if (off_56DBC8) {
        internal_free_safe(off_56DBC8, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2825
    }

    if (off_56DBCC) {
        internal_free_safe(off_56DBCC, __FILE__, __LINE__); // "..\\int\\DIALOG.C", 2826
    }
}

// 0x431518 dialogGetDialogDepth
int _dialogGetDialogDepth()
{
    return _tods;
}

// 0x431520 dialogRegisterWinDrawCallbacks
void _dialogRegisterWinDrawCallbacks(DialogFunc1* a1, DialogFunc2* a2)
{
    _replyWinDrawCallback = a1;
    _optionsWinDrawCallback = a2;
}

// 0x431530 dialogToggleMediaFlag
int _dialogToggleMediaFlag(int a1)
{
    if ((a1 & _mediaFlag) == a1) {
        _mediaFlag &= ~a1;
    } else {
        _mediaFlag |= a1;
    }

    return _mediaFlag;
}

// 0x431554 dialogGetMediaFlag
int _dialogGetMediaFlag()
{
    return _mediaFlag;
}

} // namespace fallout
