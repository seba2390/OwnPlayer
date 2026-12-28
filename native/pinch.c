// Pinching on a trackpad. Blood's window passes on scrolling but not magnifying, so on a Mac this listens
// for those events itself. Everything here runs on the window's thread. Elsewhere it reports nothing.
#include "pinch.h"

#if defined(__APPLE__)
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <objc/message.h>
#include <objc/runtime.h>

#define MAGNIFY_MASK (1ull << 30) // NSEventMaskMagnify

static double factor = 1.0;
static float last_x, last_y;
static int listening;

static double window_height(id window) {
    id view = ((id (*)(id, SEL))objc_msgSend)(window, sel_registerName("contentView"));
    if (!view) return 0.0;
#if defined(__x86_64__)
    CGRect r;
    ((void (*)(CGRect *, id, SEL))objc_msgSend_stret)(&r, view, sel_registerName("bounds"));
#else
    CGRect r = ((CGRect (*)(id, SEL))objc_msgSend)(view, sel_registerName("bounds"));
#endif
    return r.size.height;
}

static void listen(void) {
    listening = 1;
    id (^heard)(id) = ^id(id event) {
        id window = ((id (*)(id, SEL))objc_msgSend)(event, sel_registerName("window"));
        if (!window) return event;
        double by = ((double (*)(id, SEL))objc_msgSend)(event, sel_registerName("magnification"));
        CGPoint at = ((CGPoint (*)(id, SEL))objc_msgSend)(event, sel_registerName("locationInWindow"));
        factor *= fmax(1.0 + by, 0.1);
        last_x = (float)at.x;
        last_y = (float)(window_height(window) - at.y);
        return event;
    };
    ((id (*)(id, SEL, unsigned long long, id))objc_msgSend)(
        (id)objc_getClass("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), MAGNIFY_MASK, (id)heard);
}

float op_pinch_take(float *at) {
    if (!listening) listen();
    float by = (float)factor;
    factor = 1.0;
    at[0] = last_x;
    at[1] = last_y;
    return by;
}
#else
float op_pinch_take(float *at) {
    at[0] = at[1] = 0.0f;
    return 1.0f;
}
#endif
