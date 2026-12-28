// What a Mac is set to: dark mode and its language, both from CoreFoundation. Other systems are asked in Blood.
#include "system.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <string.h>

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
uint64_t op_system_language(uint8_t *into, uint64_t room) {
    (void)into;
    (void)room;
    return 0;
}
#endif
