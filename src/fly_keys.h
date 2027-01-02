// 0.15.7: what moves you in Noclip, and when it doesn't count. Pure logic, no game calls: tested by tests/fly_keys_test.cpp.
// Seen in game: Noclip went straight up by itself, and turning it off and on didn't stop it. A key or trigger that reads as
// held after it was let go does that, and a new flight took it again.
#pragma once
#include <algorithm>

namespace flykeys {

// One key or trigger. Held when a flight ends and never let go since: the next flight leaves it alone until it has been.
class Input {
public:
    // Every frame while it can be read (not with another program in front: everything reads as let go then).
    void seen(bool held) {
        if (!held) m_carried = m_stale = false;
    }
    void stopped(bool held) { m_carried = held, m_since = 0.; }
    void started(bool held) { m_stale = m_carried && held, m_since = 0.; }
    bool counts(bool held) const { return held && !m_stale; }
    bool carried() const { return m_carried || m_stale; }
    // True once per hold, after SECONDS of it: for the log.
    bool longHeld(bool held, double now, double seconds) {
        if (!held) return m_since = 0., false;
        if (m_since == 0.) return m_since = now, m_said = false;
        if (m_said || now - m_since < seconds) return false;
        return m_said = true;
    }

private:
    bool m_carried = false, m_stale = false, m_said = false;
    double m_since = 0.;
};

// A trigger from 0 to 1: nothing for the first bit (XInput's own threshold), then all of it.
inline float trigger(int v) { return std::clamp((float(v) - 30.f) / 225.f, 0.f, 1.f); }
}  // namespace flykeys
