// Kerosene - what moves you in Noclip (src/fly_keys.h): a key that reads as held after it was let go.
//
//   cl /nologo /std:c++17 /EHsc /utf-8 /W4 /WX /I. tests\fly_keys_test.cpp
#include "src/fly_keys.h"

#include <cmath>
#include <cstdio>

static int g_fail = 0;
static void check(bool ok, const char* what) {
    if (!ok) ++g_fail;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

int main() {
    using flykeys::Input;
    {
        Input k;
        k.seen(true);
        k.started(true);
        check(k.counts(true), "held before the first flight (jumping, then Noclip on): counts");
        check(!k.counts(false), "not held: doesn't");
    }
    {
        Input k;
        k.started(false);
        k.seen(true);
        check(k.counts(true), "pressed in flight: counts");
        k.stopped(true);
        k.seen(true);
        k.started(true);
        check(!k.counts(true), "stuck through off and on: no longer moves you");
        for (int i = 0; i < 100; ++i) k.seen(true);
        check(!k.counts(true) && k.carried(), "and stays ignored while it reads as held");
        k.seen(false);
        k.seen(true);
        check(k.counts(true) && !k.carried(), "let go and pressed again: counts");
    }
    {
        Input k;
        k.started(false);
        k.stopped(true);
        k.seen(false);
        k.seen(true);
        k.started(true);
        check(k.counts(true), "let go between two flights, then held: counts at once");
    }
    {
        Input k;
        k.started(false);
        k.stopped(false);
        k.seen(true);
        k.started(true);
        check(k.counts(true), "pressed after the last flight and held into the next: counts at once");
    }
    {
        Input k;
        bool any = false;
        for (double t = 1.; t < 4.9; t += .1) any = any || k.longHeld(true, t, 4.);
        check(!any, "held under 4 s: nothing to log");
        int n = 0;
        for (double t = 4.9; t < 60.; t += .1) n += k.longHeld(true, t, 4.);
        check(n == 1, "held for a minute: one line");
        k.longHeld(false, 60., 4.);
        n = 0;
        for (double t = 61.; t < 70.; t += .1) n += k.longHeld(true, t, 4.);
        check(n == 1, "held again: one more");
    }
    check(flykeys::trigger(0) == 0.f && flykeys::trigger(30) == 0.f, "a trigger at rest, or nearly: nothing");
    check(flykeys::trigger(31) > 0.f && flykeys::trigger(31) < 0.01f, "then from nothing, no jump");
    check(std::fabs(flykeys::trigger(255) - 1.f) < 1e-6f, "pulled all the way: all of it");
    std::printf("%s\n", g_fail ? "FAILED" : "all ok");
    return g_fail != 0;
}
