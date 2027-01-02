// Kerosene simulator: known bad files (0.15.7), the menu's side. KEROSENE_SIM_BLOCKLIST=1, 2, 3, 4 on the same folder, each a
// start of the game (tests/sim/run_sim.sh); blocklist_fixture.mjs makes the lists. The real folders, threads and servers are
// tests\blocklist's, on Windows.
//   1  first start without internet and the Workshop never turned on; then files there and the list: a notice, the warning
//      page (not in a mission, and back at the next start until it's confirmed)
//   2  the warning again, offline, by keyboard; confirmed; a forged list and the catalog as the list are refused
//   3  a newer list: Put Back; the Workshop doesn't install a file that's on it; the switch off
//   4  an item the Workshop installed is on a newer list: its record, its row and its page say so
#include "kerosene.h"
#include "blocklist.h"
#include "workshop_harness.h"

#include <sys/stat.h>
#include <fstream>
#include <sstream>

namespace weatherfix { void testUseImage(void* base); }
namespace ui { std::string testRowValue(int menu, const char* key); std::string testSelectedLabel(); }

bool blocklistTest(int phase, WsHarness& h) {
    const char* e = getenv("KEROSENE_SIM_WORKSHOP_FIXTURE");
    if (!e) return false;
    const std::string fx = e, mods = h.root + "mods/", kd = mods + "Kerosene/";
    { std::ifstream k(fx + "/PUBLIC_KEY"); std::string key; k >> key; setenv("KEROSENE_SIM_WORKSHOP_KEY", key.c_str(), 1); }
    auto webIs = [&](const char* n) { setenv("KEROSENE_SIM_NET_ROOT", (fx + "/" + n).c_str(), 1); };
    auto has = [](const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; };
    auto put = [](const std::string& p, const std::string& t) { std::ofstream(p, std::ios::binary) << t; };
    auto slurp = [](const std::string& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); };
    auto row = [&](const std::string& s) { for (auto& x : h.labels()) if (x.rfind(s, 0) == 0) return true; return false; };
    auto count = [](const std::vector<std::string>& v, const std::string& s, size_t from = 0) { int n = 0; for (size_t i = from; i < v.size(); ++i) n += v[i].find(s) != std::string::npos; return n; };
    auto val = [&](const char* key) { return ui::testRowValue(ui::currentMenu(), key); };
    auto home = [&] { for (int i = 0; i < 12 && ui::isOpen(); ++i) h.tap(VK_BACK), h.frames(2); h.frames(3); };
    auto advanced = [&] { home(); h.tap(VK_F7); h.frames(5); return h.open("Settings") && h.open("Advanced"); };
    uint8_t* const img = h.image();
    weatherfix::testUseImage(nullptr);

    if (phase == 1) {
        printf("== 0.15.7 known bad files: the first start, without internet, the Workshop never turned on\n");
        setenv("KEROSENE_SIM_NET_OFFLINE", "1", 1);
        put(mods + "Bad.asi", "bad one");
        h.attach();
        h.frames(200);
        h.check(has(mods + "Bad.asi") && !ui::isOpen() && count(*h.notes, "malware") == 0 && count(*h.notes, "MALWARE") == 0, "no list: nothing is moved, nothing opens, no error");
        h.check(count(*h.notes, "kerosene.gg") == 0 && count(*h.notes, "list") == 0, "and no notice about it");
        h.check(count(*h.logs, "no list from kerosene.gg this time") == 1, "the log has one line");
        h.check(advanced() && row("Block Known Bad Files") && h.open("Blocked Files") && row("Nothing Was Moved") && val("Known Bad Files") == "no list yet", "Settings > Advanced > Blocked Files opens and says so");
        home();
        unsetenv("KEROSENE_SIM_NET_OFFLINE");
        webIs("bl1");
        weatherfix::testUseImage(img);
        printf("-- the internet comes back in the middle of a mission\n");
        h.frames(20);
        img[0x098F84A8] = 1;
        put(mods + "Two.asi", "bad two");
        put(mods + "Fine.asi", "a fine file");
        const size_t n0 = h.notes->size();
        h.frames(60 * 60 * 16);  // asked again a quarter of an hour later
        h.check(!has(mods + "Bad.asi") && !has(mods + "Two.asi") && has(mods + "Fine.asi"), "both are out of the mods folder, the fine one stays");
        h.check(count(*h.notes, "Bad.asi is KNOWN MALWARE. It was moved out of the mods folder.", n0) == 1 && count(*h.notes, "Two.asi is on the list of blocked files.", n0) == 1, "a notice for each");
        h.check(!ui::isOpen(), "no page in the middle of a mission");
        img[0x098F84A8] = 0;
        h.frames(60 * 4);
        h.check(ui::isOpen() && h.title() == "Malware Warning", util::fmt("free roam: the warning page (%s)", h.title().c_str()));
        h.check(val("Known Malware") == "Bad.asi" && val("Did It Run?") == "Can't tell" && val("What Kerosene Did") == "Moved", "which file, whether it ran, what was done");
        for (const char* r : {"1. Close the Game Now", "2. Scan Your PC", "3. Change Your Passwords", "4. Sign Out Everywhere", "What Kerosene Can't Tell You", "I Have Read This"}) h.check(row(r), util::fmt("its row: %s", r));
        h.shot("bl_warning");
        h.tap(VK_BACK); h.frames(60 * 10);
        h.check(h.title() != "Malware Warning", "closed without confirming: it doesn't come back in this game");
        h.check(advanced() && h.open("Blocked Files") && row("Read the Warning") && row("Bad.asi") && row("Two.asi"), "Blocked Files has both, and the warning");
        h.shot("bl_page");
        h.check(h.open("Two.asi") && val("Why") == "Blocked" && row("SHA-256") && row("Put Back") && !row("I Have Read This"), "a blocked file's page");
        h.check(val("When").size() == 16, "when it was");
        h.shot("bl_file");
        for (int i = 0; i < 2; ++i) h.open("Put Back"), h.frames(10);
        h.check(!has(mods + "Two.asi"), "Put Back does nothing while it's on the list");
        home();
        h.check(!has(kd + "workshop/cache"), "the Workshop still asked for nothing");
        h.frames(200);
        return true;
    }
    if (phase == 2) {
        printf("== 0.15.7 known bad files: a later start, without internet\n");
        setenv("KEROSENE_SIM_NET_OFFLINE", "1", 1);
        put(mods + "Again.dll", "bad one");
        h.attach();
        h.frames(300);
        h.check(!has(mods + "Again.dll"), "the saved list still protects");
        h.check(!ui::isOpen(), "a game whose missions can't be told: no page by itself");
        h.tap(VK_F7); h.frames(60 * 4);
        h.check(ui::isOpen() && h.title() == "Malware Warning", "the warning that wasn't confirmed is back");
        h.check(count(*h.logs, "~r~") == 0, "no text of the list brings a game code along");
        h.check(h.select("I Have Read This", 40) && ui::testSelectedLabel() == "I Have Read This", "down to its last row by keyboard");
        h.tap(VK_RETURN); h.frames(30);
        h.check(h.title() != "Malware Warning", "confirmed: it's gone");
        home();
        h.frames(300);
        h.check(!ui::isOpen(), "and stays gone");
        printf("-- servers that lie\n");
        unsetenv("KEROSENE_SIM_NET_OFFLINE");
        put(mods + "Two.asi", "bad two");
        h.frames(200);
        h.check(!has(mods + "Two.asi"), "a file that lands while the game runs");
        webIs("blforged");
        size_t l0 = h.logs->size();
        h.frames(60 * 60 * 16);
        h.check(count(*h.logs, "isn't signed by kerosene.gg", l0) == 1, "a forged list is refused");
        webIs("blcat");
        h.frames(60 * 60 * 16);
        h.check(blocklist::status()->sequence == 100, "the Workshop's catalog isn't taken for the list, its good signature and all");
        h.frames(200);
        return true;
    }
    if (phase == 3) {
        printf("== 0.15.7 known bad files: a newer list\n");
        webIs("bl2");
        weatherfix::testUseImage(img);
        h.attach();
        h.frames(300);
        h.check(blocklist::status()->sequence == 200 && !ui::isOpen(), "list 200, and no warning that was confirmed");
        h.check(advanced() && h.open("Blocked Files") && h.open("Two.asi"), "the file that was taken off the list");
        h.check(h.open("Put Back") && !has(mods + "Two.asi"), "Put Back asks for a second press");
        h.tap(VK_RETURN); h.frames(60);
        h.check(has(mods + "Two.asi") && slurp(mods + "Two.asi") == "bad two" && count(*h.notes, "Two.asi is back in the mods folder"), "and puts it back");
        home();
        h.tap(VK_F7); h.frames(5);
        size_t n0 = h.notes->size();
        h.check(h.open("Workshop") && h.open("Turn On the Workshop"), "the Workshop, turned on");
        h.frames(10);
        h.check(h.open("Addons") && h.open("Hello Addon") && h.open("Install"), "an addon with a file that's on the list");
        h.frames(5); h.tap(VK_RETURN); h.frames(30);
        h.check(!has(mods + "Hello.asi") && count(*h.notes, "has a known bad file in it", n0) == 1, "isn't installed");
        printf("-- the switch\n");
        h.check(advanced() && h.open("Block Known Bad Files"), "Settings > Advanced > Block Known Bad Files: off");
        h.frames(60);
        put(mods + "Bad.asi", "bad one");
        h.frames(300);
        h.check(has(mods + "Bad.asi") && slurp(kd + "settings.ini").find("block_bad_files=0") != std::string::npos, "off: nothing is moved, and it's saved");
        h.check(h.open("Blocked Files") && val("Known Bad Files") == "off", "its page says off");
        h.tap(VK_BACK); h.frames(3);
        webIs("bl3");
        h.check(h.open("Block Known Bad Files"), "on again");
        h.frames(200);
        h.check(!has(mods + "Bad.asi"), "on: the file is moved");
        h.frames(60 * 60 * 181);  // three hours later
        h.check(blocklist::status()->sequence == 300, "asked again three hours later");
        for (int i = 0; i < 3 && ui::isOpen() && h.title() == "Malware Warning"; ++i) h.open("I Have Read This"), h.frames(10);
        home();
        h.tap(VK_F7); h.frames(5);
        h.check(h.open("Workshop") && h.open("Addons") && h.open("Hello Addon") && h.open("Install"), "the addon that's off the list now");
        h.frames(5); h.tap(VK_RETURN); h.frames(60);
        h.check(has(mods + "Hello.asi") && slurp(kd + "workshop/installed.json").find("test.hello-addon") != std::string::npos, "is installed");
        h.frames(200);
        return true;
    }
    printf("== 0.15.7 known bad files: an item of the Workshop's is on the list\n");
    webIs("bl4");
    weatherfix::testUseImage(img);
    h.attach();
    h.frames(300);
    h.check(!has(mods + "Hello.asi") && blocklist::status()->sequence == 400, "its file is moved");
    h.check(slurp(kd + "workshop/installed.json").find("\"blocked\"") != std::string::npos, "installed.json says so");
    for (int i = 0; i < 3 && ui::isOpen() && h.title() == "Malware Warning"; ++i) h.open("I Have Read This"), h.frames(10);
    home();
    h.tap(VK_F7); h.frames(5);
    h.check(h.open("Workshop") && h.open("Installed") && val("Hello Addon") == "Known bad file moved", util::fmt("Workshop > Installed: %s", val("Hello Addon").c_str()));
    h.check(h.open("Hello Addon") && row("A Known Bad File Was Moved"), "its page too");
    if (row("Reinstall")) h.open("Reinstall"), h.frames(5), h.tap(VK_RETURN), h.frames(60);
    h.check(!has(mods + "Hello.asi"), "Reinstall doesn't bring it back");
    printf("-- Unload Kerosene\n");
    h.check(advanced() && h.open("Unload Kerosene"), "Unload Kerosene");
    h.frames(30);
    put(mods + "Bad.asi", "bad one");
    h.frames(300);
    h.check(has(mods + "Bad.asi") && !blocklist::running(), "nothing of it goes on");
    return true;
}
