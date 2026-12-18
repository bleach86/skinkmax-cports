/*
 * screen_skinkmax.cpp
 *
 * xu4 on Skink Max: the screen and input, in place of screen_glv.cpp.
 * The 320x200 screen in the framebuffer's 320x200 mode, doubled by the
 * hardware (libskinkmax, drawn by gpu_skinkmax.cpp); the keyboard of the
 * virtual terminal the game runs on, read raw (libskinkmax) and turned
 * into xu4's keys as a US keyboard types them; and libskinkmax's pads:
 * the D-pad and left stick as the arrow keys, A Enter, B Escape,
 * X Space.
 *
 * This file is part of XU4.
 *
 * XU4 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 */

#include <string.h>
#include <linux/input.h>

#include <libskinkmax.h>

#include "config.h"
#include "context.h"
#include "error.h"
#include "event.h"
#include "gpu_skinkmax.h"
#include "gpu.h"
#include "settings.h"
#include "screen.h"
#include "u4.h"
#include "xu4.h"


#define PAD_LIMIT   4
#define PAD_REPEAT_DELAY    400     // msec
#define PAD_REPEAT_INTERVAL 150

struct Pad {
    SM_Pad* sm;
    int dirHeld;                    // U4 key of the direction held, or 0.
    uint32_t repeatAt;
};

struct ScreenSkinkMax {
    Controller* waitCon;
    updateScreenCallback update;
    SoftGpu gpu;
    int shift, ctrl, alt;
    Pad pad[PAD_LIMIT];
    int padCount;
};

#define SA  ((ScreenSkinkMax*) xu4.screenSys)

extern uint32_t getTicks();
extern void msecSleep(uint32_t);
extern void soundTick();

//----------------------------------------------------------------------------
// The keyboard: Linux keycodes as a US keyboard types them.

static const char keyPlain[KEY_SLASH + 1] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=', 8, 9,
    'q','w','e','r','t','y','u','i','o','p','[',']', 13, 0, 'a','s',
    'd','f','g','h','j','k','l',';','\'','`', 0,'\\','z','x','c','v',
    'b','n','m',',','.','/'
};

static const char keyShifted[KEY_SLASH + 1] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+', 8, 9,
    'Q','W','E','R','T','Y','U','I','O','P','{','}', 13, 0, 'A','S',
    'D','F','G','H','J','K','L',':','"','~', 0,'|','Z','X','C','V',
    'B','N','M','<','>','?'
};

static void deliverKey(int key)
{
    ScreenSkinkMax* sa = SA;
    Controller* controller = sa->waitCon;
    if (! controller)
        controller = xu4.eventHandler->getController();
    if (xu4.verbose)
        printf("key event: translated = %d\n", key);
    if (controller->notifyKeyPressed(key) && sa->update)
        (*sa->update)();
}

static void keyEvent(int code, int pressed)
{
    ScreenSkinkMax* sa = SA;
    int key;

    switch (code) {
        case KEY_LEFTSHIFT:
        case KEY_RIGHTSHIFT:
            sa->shift = pressed;
            return;
        case KEY_LEFTCTRL:
        case KEY_RIGHTCTRL:
            sa->ctrl = pressed;
            return;
        case KEY_LEFTALT:
        case KEY_RIGHTALT:
            sa->alt = pressed;
            return;
    }
    if (! pressed)
        return;

    switch (code) {
        case KEY_UP:        key = U4_UP;            break;
        case KEY_DOWN:      key = U4_DOWN;          break;
        case KEY_LEFT:      key = U4_LEFT;          break;
        case KEY_RIGHT:     key = U4_RIGHT;         break;
        case KEY_BACKSPACE:
        case KEY_DELETE:    key = U4_BACKSPACE;     break;
        case KEY_PAUSE:     key = U4_PAUSE;         break;
        case KEY_KPENTER:   key = U4_KEYPAD_ENTER;  break;
        case KEY_SPACE:     key = U4_SPACE;         break;
        default:
            if (code >= KEY_F1 && code <= KEY_F10)
                key = U4_FKEY + (code - KEY_F1);
            else if (code == KEY_F11 || code == KEY_F12)
                key = U4_FKEY + 10 + (code - KEY_F11);
            else if (code <= KEY_SLASH) {
                key = (sa->shift ? keyShifted : keyPlain)[code];
                if (! key)
                    return;
                // Ctrl with a letter: its control character, as X gives.
                if (sa->ctrl && key >= 'a' && key <= 'z')
                    key -= 'a' - 1;
                else if (sa->ctrl && key >= 'A' && key <= 'Z')
                    key -= 'A' - 1;
            } else
                return;

            if (sa->alt)
                key += U4_ALT;
            break;
    }
    deliverKey(key);
}

//----------------------------------------------------------------------------
// Pads.

static void padsOpen(ScreenSkinkMax* sa)
{
    for (int i = 0; i < SM_PadCount() && sa->padCount < PAD_LIMIT; i++) {
        SM_Pad* sm = SM_PadOpen(i);
        if (! sm)
            continue;
        Pad* p = sa->pad + sa->padCount++;
        memset(p, 0, sizeof(*p));
        p->sm = sm;
    }
}

// -1, 0 or 1: the axis past a third of its travel from the middle.
static int axisDir(int v)
{
    if (v < -32768 / 3)
        return -1;
    if (v > 32767 / 3)
        return 1;
    return 0;
}

static void padDirection(Pad* p, int key)
{
    if (key == p->dirHeld)
        return;
    p->dirHeld = key;
    if (key) {
        p->repeatAt = getTicks() + PAD_REPEAT_DELAY;
        deliverKey(key);
    }
}

static void padEvent(SM_Pad*, int type, int code, int value, void* user)
{
    Pad* p = (Pad*) user;

    if (type == EV_ABS) {
        int d;
        switch (code) {
            case ABS_X:
                d = axisDir(value);
                goto horiz;
            case ABS_HAT0X:
                d = value;
            horiz:
                padDirection(p, d < 0 ? U4_LEFT :
                                d > 0 ? U4_RIGHT :
                                (p->dirHeld == U4_LEFT ||
                                 p->dirHeld == U4_RIGHT) ? 0 :
                                p->dirHeld);
                break;
            case ABS_Y:
                d = axisDir(value);
                goto vert;
            case ABS_HAT0Y:
                d = value;
            vert:
                padDirection(p, d < 0 ? U4_UP :
                                d > 0 ? U4_DOWN :
                                (p->dirHeld == U4_UP ||
                                 p->dirHeld == U4_DOWN) ? 0 :
                                p->dirHeld);
                break;
        }
    } else if (type == EV_KEY && value) {
        switch (code) {
            case BTN_SOUTH: deliverKey(U4_ENTER); break;
            case BTN_EAST:  deliverKey(U4_ESC);   break;
            case BTN_WEST:  deliverKey(U4_SPACE); break;
            case BTN_DPAD_UP:    deliverKey(U4_UP);    break;
            case BTN_DPAD_DOWN:  deliverKey(U4_DOWN);  break;
            case BTN_DPAD_LEFT:  deliverKey(U4_LEFT);  break;
            case BTN_DPAD_RIGHT: deliverKey(U4_RIGHT); break;
        }
    }
}

static void padsRead(ScreenSkinkMax* sa)
{
    for (int i = 0; i < sa->padCount; i++) {
        Pad* p = sa->pad + i;
        SM_PadPoll(p->sm, padEvent, p);
        if (p->dirHeld && (int32_t) (getTicks() - p->repeatAt) >= 0) {
            p->repeatAt += PAD_REPEAT_INTERVAL;
            deliverKey(p->dirHeld);
        }
    }
}

//----------------------------------------------------------------------------

extern int screenInitState(ScreenState*, const Settings*, int dw, int dh);

void screenInit_sys(const Settings* settings, ScreenState* state, int reset) {
    ScreenSkinkMax* sa;
    const char* gpuError;

    if (reset) {
        sa = SA;
        gpu_free(&sa->gpu);
    } else {
        xu4.screenSys = sa = new ScreenSkinkMax;
        memset(sa, 0, sizeof(ScreenSkinkMax));
        xu4.gpu = &sa->gpu;

        if (SM_FbSetMode(U4_SCREEN_W, U4_SCREEN_H, 32) != 0)
            errorFatal("Unable to set the framebuffer's %dx%d mode",
                       U4_SCREEN_W, U4_SCREEN_H);
        padsOpen(sa);
    }

    // One pixel for one: the hardware doubles them.
    Settings one = *settings;
    one.scale = 1;
    one.fullscreen = 0;
    one.filter = FILTER_POINT;
    screenInitState(state, &one, U4_SCREEN_W, U4_SCREEN_H);

    gpuError = gpu_init(&sa->gpu, state->aspectW, state->aspectH, 1,
                        FILTER_POINT);
    if (gpuError)
        errorFatal("Unable to start the renderer (%s)", gpuError);
}

void screenDelete_sys() {
    ScreenSkinkMax* sa = SA;

    gpu_free(&sa->gpu);
    for (int i = 0; i < sa->padCount; i++)
        SM_PadClose(sa->pad[i].sm);
    // The console stays until the game exits (libskinkmax puts it back then):
    // switching modules deletes the screen and makes it again.

    delete sa;
    xu4.screenSys = NULL;
}

void screenIconify() {
}

extern void screenRender();

void screenSwapBuffers() {
    screenRender();
    gpu_present(&SA->gpu);
    soundTick();
}

void screenWait(int numberOfAnimationFrames) {
    screenUploadToGPU();
    screenSwapBuffers();
    msecSleep((1000 * numberOfAnimationFrames) /
              xu4.settings->screenAnimationFramesPerSecond);
}

void screenSetMouseCursor(MouseCursor cursor) {
    (void) cursor;
}

void screenShowMouseCursor(bool visible) {
    (void) visible;
}

/*
 * \param waitCon  Input events are passed to this controller if not NULL.
 *                 Otherwise EventHandler::getController() (the currently
 *                 active one) will be used.
 */
void EventHandler::handleInputEvents(Controller* waitCon,
                                     updateScreenCallback update) {
    ScreenSkinkMax* sa = SA;
    Controller* prevCon = sa->waitCon;
    updateScreenCallback prevUpdate = sa->update;

    sa->waitCon = waitCon;
    sa->update  = update;

    SM_PollKeyboard(keyEvent);
    padsRead(sa);

    sa->waitCon = prevCon;
    sa->update  = prevUpdate;
}

/**
 * Sets the key-repeat characteristics of the keyboard: the console's own.
 */
int EventHandler::setKeyRepeat(int delay, int interval) {
    (void) delay;
    (void) interval;
    return 0;
}
