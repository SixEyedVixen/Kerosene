// One key press that reaches the menu twice: from Kerosene's window guard, which kept its message from the game (ui.cpp,
// guardProc), and from the host's key handler, where the host reads the keyboard another way. Which copy comes first
// depends on the host, and one that hears its keys from the window's messages never gives the second. The two are told
// to be one press by the key's state, not by how close they come: a frame can take long.
// Script thread only. Times in ms (GetTickCount, GetMessageTime).
#pragma once
#include <cstdint>

namespace keptkeys {
constexpr uint32_t kLate = 250;  // a copy this long after the other's key was let go is another press
constexpr uint32_t kStep = 20;   // the clock's own steps

// Whether Alt is held at a key message, from its lParam. Not every WM_SYSKEYDOWN has Alt: F10 alone comes as one too.
constexpr bool altHeld(bool sysKey, long long lParam) { return sysKey && (lParam & (1LL << 29)) != 0; }

class Pairing {
    struct Key {
        uint32_t gUpAt = 0, hAt = 0, hUpAt = 0;
        uint8_t gPassed = 0;                // the presses of the key the window had got when the guard kept this one
        bool gOpen = false, gDown = false;  // a press the guard gave, with no copy from the host yet; its key is down
        bool hOpen = false, hDown = false;  // the same for the host's
    };
    Key k_[256];

public:
    // The guard kept a press whose message is from pressedAt. false: the host gave this very press already.
    // passed: a count of the key's presses the guard let through to the window, as it was then. held: the guard has
    // no release of this press yet. The window takes its messages once a frame, so the host can have shown the whole tap
    // before that release is here: a press the host has let go already is an earlier one only if it began earlier.
    bool guardPress(int vk, uint32_t pressedAt, uint32_t now, uint8_t passed = 0, bool held = false) {
        Key& k = k_[vk & 0xFF];
        // The host's press is this one if it came no earlier than the key went down, and is still held or just let go.
        const uint32_t slack = held && !k.hDown ? 0 : kStep;
        const bool same = k.hOpen && int32_t(k.hAt + slack - pressedAt) >= 0 && (k.hDown || now - k.hUpAt < kLate);
        k.hOpen = false;
        k.gDown = true;
        k.gPassed = passed;
        k.gOpen = !same;
        return !same;
    }
    void guardRelease(int vk, uint32_t now) {
        Key& k = k_[vk & 0xFF];
        k.gDown = false;
        k.gUpAt = now;
    }
    // The host's handler gave a press. false: the guard gave this very press already. passed: that count now.
    // A press the window got since the kept one is the one the host shows here, whichever way it hears
    // its keys (one that reads the keyboard itself and missed the kept tap sees the key as it is now): its own.
    bool hostPress(int vk, uint32_t now, uint8_t passed = 0) {
        Key& k = k_[vk & 0xFF];
        const bool same = k.gOpen && passed == k.gPassed && (k.gDown || now - k.gUpAt < kLate);
        k.gOpen = false;
        k.hDown = true;
        k.hOpen = !same;
        k.hAt = now;
        return !same;
    }
    void hostRelease(int vk, uint32_t now) {
        Key& k = k_[vk & 0xFF];
        k.hDown = false;
        k.hUpAt = now;
    }
    // The host gave a press of the key at `at` or after, still held: a release the guard kept at `at` is an older
    // press's.
    bool hostPressedSince(int vk, uint32_t at) const {
        const Key& k = k_[vk & 0xFF];
        return k.hDown && int32_t(k.hAt - at) >= 0;
    }
};
}  // namespace keptkeys
