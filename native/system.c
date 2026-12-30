// What a Mac is set to: dark mode and its language, both from CoreFoundation. Other systems are asked in Blood.
// And where stderr goes, on both.
#define _GNU_SOURCE
#include "system.h"

#include <fcntl.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

int32_t op_system_stderr(const uint8_t *path, uint64_t n) {
    char name[4096];
    if (n == 0 || n >= sizeof name || isatty(STDERR_FILENO)) return 0;
    memcpy(name, path, n);
    name[n] = 0;
    int fd = open(name, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (fd < 0) return 0;
    int32_t moved = dup2(fd, STDERR_FILENO) >= 0;
    close(fd);
    return moved;
}

int64_t op_system_ahead(int64_t at) {
    time_t when = (time_t)at;
    struct tm here;
    return localtime_r(&when, &here) ? (int64_t)here.tm_gmtoff : 0;
}

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>
#include <objc/runtime.h>

int32_t op_system_hidden(void) {
    id app = ((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
    if (!app) return 0;
    const unsigned long state = ((unsigned long (*)(id, SEL))objc_msgSend)(app, sel_registerName("occlusionState"));
    return (state & (1ul << 1)) == 0; // NSApplicationOcclusionStateVisible
}

int32_t op_system_dark(void) {
    // The setting is only there in dark mode, also while macOS changes by the time of day.
    CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
    CFPropertyListRef style = CFPreferencesCopyAppValue(CFSTR("AppleInterfaceStyle"), kCFPreferencesCurrentApplication);
    if (!style) return 0;
    int32_t dark = CFGetTypeID(style) == CFStringGetTypeID() && CFStringCompare((CFStringRef)style, CFSTR("Dark"), 0) == kCFCompareEqualTo;
    CFRelease(style);
    return dark;
}

uint64_t op_system_language(uint8_t *into, uint64_t room) {
    CFArrayRef all = CFLocaleCopyPreferredLanguages();
    if (!all) return 0;
    uint64_t n = 0;
    char name[64];
    if (CFArrayGetCount(all) > 0 && CFStringGetCString((CFStringRef)CFArrayGetValueAtIndex(all, 0), name, sizeof name, kCFStringEncodingUTF8)) {
        n = strlen(name);
        if (n > room) n = room;
        memcpy(into, name, n);
    }
    CFRelease(all);
    return n;
}
#else
int32_t op_system_dark(void) { return 0; }
int32_t op_system_hidden(void) { return 0; }
uint64_t op_system_language(uint8_t *into, uint64_t room) {
    (void)into;
    (void)room;
    return 0;
}
#endif
