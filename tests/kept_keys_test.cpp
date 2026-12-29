// One press given to the menu by the window guard and by the host's key handler: counted once (src/kept_keys.h).
//   cl /std:c++17 /EHsc /W4 /WX tests\kept_keys_test.cpp
//   g++ -std=c++17 -Wall -Wextra -Werror tests/kept_keys_test.cpp
#include "../src/kept_keys.h"
#include <cstdio>
#include <initializer_list>

// How often one tap is counted, by a host that reads the key at the start of each script frame while the window's messages
// are taken once a frame, `phase` ms after the scripts (GetTickCount's own steps left out).
static int tapCount(int frame, int phase, int down, int len) {
    keptkeys::Pairing p;
    const int up = down + len;
    int n = 0;
    bool was = false, downHere = false, upHere = false, downTold = false, upTold = false;
    for (int s = 0; s < 1500; s += frame) {
        const uint32_t now = uint32_t(1000 + s);
        const bool is = s >= down && s < up;
        if (is && !was) n += p.hostPress(0x28, now);
        if (!is && was) p.hostRelease(0x28, now);
        was = is;
        if (downHere && !downTold) downTold = true, n += p.guardPress(0x28, uint32_t(1000 + down), now, 0, !upHere);
        if (upHere && !upTold) upTold = true, p.guardRelease(0x28, now);
        downHere = s + phase >= down;
        upHere = s + phase >= up;
    }
    return n;
}

static int g_pass = 0, g_fail = 0;
static void check(bool ok, const char* what) {
    ok ? ++g_pass : ++g_fail;
    if (!ok) printf("FAILED: %s\n", what);
}

int main() {
    const int kDown = 0x28, kF5 = 0x74;
    {  // a host that reads the keyboard itself, the guard's copy first
        keptkeys::Pairing p;
        check(p.guardPress(kDown, 1000, 1005), "the guard's press, nothing from the host yet: counted");
        check(!p.hostPress(kDown, 1010), "the host's copy of it, the key still held: not counted again");
        p.guardRelease(kDown, 1100);
        p.hostRelease(kDown, 1100);
        check(p.guardPress(kDown, 1200, 1205), "the next press: counted");
        check(!p.hostPress(kDown, 1900), "its copy after a frame of 0.7 s, the key still held: not counted again");
    }
    {  // a quick tap: let go before the host's copy comes
        keptkeys::Pairing p;
        check(p.guardPress(kDown, 1000, 1016), "a tap from the guard: counted");
        p.guardRelease(kDown, 1016);
        check(!p.hostPress(kDown, 1032), "the host's copy of the tap, just after its release: not counted again");
        p.hostRelease(kDown, 1032);
        check(p.hostPress(kDown, 1048), "a second press from the host right after: counted (the tap had its copy)");
    }
    {  // the host's copy first
        keptkeys::Pairing p;
        check(p.hostPress(kDown, 1000), "the host's press first: counted");
        check(!p.guardPress(kDown, 990, 1005), "the guard's copy of it (the key went down just before): not counted again");
        p.hostRelease(kDown, 1100);
        p.guardRelease(kDown, 1100);
        check(p.hostPress(kDown, 1300), "the next press, the host's first again: counted");
        p.hostRelease(kDown, 1310);
        check(!p.guardPress(kDown, 1295, 1320), "the guard's copy of that tap: not counted again");
    }
    {  // a host that hears its keys from the window: it never gives a press the guard kept
        keptkeys::Pairing p;
        check(p.hostPress(kF5, 1000), "the key that opens the menu, not kept: the host's, counted");
        p.hostRelease(kF5, 1050);
        check(p.guardPress(kF5, 1090, 1100), "pressed again 90 ms later, kept this time: another press, counted");
        p.guardRelease(kF5, 1150);
        check(p.guardPress(kF5, 1200, 1210), "and again: counted");
        p.guardRelease(kF5, 1260);
        check(p.hostPress(kF5, 1700), "the host's press of that key long after the kept one was let go: counted");
    }
    {  // each key by itself
        keptkeys::Pairing p;
        check(p.guardPress(kDown, 1000, 1005), "Down from the guard: counted");
        check(p.hostPress(kF5, 1006), "F5 from the host meanwhile: counted");
        check(!p.hostPress(kDown, 1010), "Down's copy from the host: not counted again");
    }
    {  // a host fed by the window, after a kept tap: its next press went to the window, so it is no copy
        keptkeys::Pairing p;
        check(p.guardPress(kF5, 1000, 1005, 3), "the key that closes the menu, kept: counted");
        p.guardRelease(kF5, 1050);
        check(p.hostPress(kF5, 1100, 4), "pressed again at once, the window got that press: the host's, counted");
    }
    {  // a host that reads the keyboard itself and missed a kept tap: the press it shows next is the window's new one
        keptkeys::Pairing p;
        check(p.guardPress(kDown, 1000, 1005, 0), "the guard's press: counted");
        check(!p.hostPress(kDown, 1010, 0), "the host's copy with the key still kept: not counted again");
        p.guardRelease(kDown, 1100);
        p.hostRelease(kDown, 1100);
        check(p.guardPress(kDown, 1200, 1205, 0), "a tap from the guard: counted");
        p.guardRelease(kDown, 1216);
        check(p.hostPress(kDown, 1232, 1), "the host's press just after, one having gone to the window since: that one, counted");
        p.hostRelease(kDown, 1300);
        check(p.guardPress(kDown, 1400, 1405, 1), "another tap from the guard: counted");
        p.guardRelease(kDown, 1416);
        check(!p.hostPress(kDown, 1432, 1), "its copy just after, nothing to the window since: not counted again");
    }
    {  // the guard's release comes after the host's next press of the key
        keptkeys::Pairing p;
        check(p.guardPress(kDown, 1000, 1005), "the guard's press: counted");
        check(!p.hostPress(kDown, 1010), "the host's copy: not counted again");
        check(!p.hostPressedSince(kDown, 1095), "let go at 1095, the host's press is older: the release is the key's");
        p.hostRelease(kDown, 1100);
        check(p.hostPress(kDown, 1120), "pressed again, the host's first: counted");
        check(p.hostPressedSince(kDown, 1095), "the guard's release from 1095 comes now: the key is held anew");
        p.guardRelease(kDown, 1130);
        check(!p.guardPress(kDown, 1115, 1130), "the guard's copy of the new press: not counted again");
    }
    {  // the host's press is over, the kept one is still held: two presses
        keptkeys::Pairing p;
        check(p.hostPress(kF5, 1060), "the key that opens the menu, shown late by the host: counted");
        p.hostRelease(kF5, 1060);
        check(p.guardPress(kF5, 1070, 1075, 0, true), "pressed again at once and kept, still held: another press, counted");
    }
    {  // the host showed a whole tap before the window's release message was taken: one press
        keptkeys::Pairing p;
        check(p.hostPress(kDown, 1120), "a tap from 1100 to 1150, the host's press at 1120: counted");
        p.hostRelease(kDown, 1160);
        check(!p.guardPress(kDown, 1100, 1160, 0, true), "its message, the release still on its way: not counted again");
        p.guardRelease(kDown, 1200);
        check(p.guardPress(kDown, 1260, 1280, 0, true), "the next press: counted");
    }
    for (int frame : {8, 16, 25, 40, 66, 83}) {  // 120 down to 12 script frames a second
        bool once = true;
        for (int phase = 1; phase < frame; ++phase)
            for (int len : {30, 50, 80, 110, 200})
                for (int down = 200; down < 200 + frame; ++down) once = once && tapCount(frame, phase, down, len) == 1;
        check(once, "a tap of any length, whenever the window takes its messages: counted once");
    }
    // Alt, from a key message: F10 alone is a WM_SYSKEYDOWN without it.
    check(!keptkeys::altHeld(true, 0x00440001), "F10 alone: no Alt");
    check(keptkeys::altHeld(true, 0x20440001), "Alt+F10: Alt");
    check(!keptkeys::altHeld(true, 0xC0440001LL), "F10 let go: no Alt");
    check(!keptkeys::altHeld(false, 0x20120001), "AltGr with a letter (WM_KEYDOWN): not as Alt");
    {  // the kept key's release is still to come when the host shows a press the window got since
        keptkeys::Pairing p;
        check(p.guardPress(kF5, 1000, 1005, 3), "a kept press: counted");
        check(p.hostPress(kF5, 1040, 4), "the host's press, one having gone to the window since: that one, counted");
    }
    {  // the host's next press in the clock step of the guard's release
        keptkeys::Pairing p;
        check(p.guardPress(kDown, 1000, 1005), "the guard's press: counted");
        check(!p.hostPress(kDown, 1010), "the host's copy: not counted again");
        p.hostRelease(kDown, 1095);
        check(p.hostPress(kDown, 1095), "pressed again, the host's first: counted");
        check(p.hostPressedSince(kDown, 1095), "the guard's release from that same step: the key is held anew");
    }
    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
