// Kerosene - known bad files (0.15.7), the menu's side: the switch, the notices, the warning page and the page with what was
// moved. Everything here runs on the UI fiber and never touches the disk or the network: blocklist.cpp does, on its threads.
#include "kerosene.h"
#include "blocklist.h"
#include "workshop.h"

#include <algorithm>
#include <ctime>
#include <optional>
#include <set>

namespace blocklist {
namespace {
constexpr double kFirstAsk = 5.0;           // after the start
constexpr double kAskAgain = 3 * 3600.0;
constexpr double kAskFailed = 15 * 60.0;    // no answer: sooner, so a connection that comes back is used
constexpr double kCalm = 2.0;               // how long nothing may be going on before the warning page opens
constexpr double kSameNotice = 60.0;        // a file that keeps coming back is said once a minute

bool g_on = true;
std::string g_seen;                         // settings.ini: the newest list accepted (Status::seen)
bool g_ready = false, g_stay = false, g_over = false;
bool g_ranOn = false;                       // what the worker was last started with
double g_startedAt = -1e9, g_askAt = -1, g_calmSince = -1;
bool g_stopping = false;                    // the worker was told to end, for the switch
bool g_askSoon = false;                     // the switch went on: ask as soon as the last request is through
bool g_wasOpen = false;                     // the menu, a frame ago
std::shared_ptr<const Status> g_shownStatus;
std::set<std::string> g_warned;             // warnings the page was opened for in this game
std::set<std::string> g_atStartSaid;
std::map<std::string, double> g_saidAt;     // a file's hash: when its last notice was
std::vector<std::string> g_notices;         // for when clean recording mode is over

int g_page = -1, g_one = -1, g_warning = -1;
std::string g_oneId, g_armed;
double g_armedAt = -1e9;

// Not through util::notify: a text with "couldn't" in it is one of the warnings that are hidden unless they're switched on,
// and this has to be seen.
void notice(const std::string& text) {
    util::log("blocklist: notice: %s", text.c_str());
    g_notices.push_back(text);
}
std::string shown(const Found& f) { return showable(f.file, 120); }
std::optional<Found> find(const std::string& id) {  // a copy: the worker may replace its status at any time
    const auto s = status();
    for (const Found& f : s->found)
        if (f.id == id) return f;
    return std::nullopt;
}
bool warns(const Found& f) { return f.kind == Kind::Malware && !f.told; }

std::string stateText(const Found& f) {
    return i18n::tr(f.state == State::Moved ? f.inQuarantine ? "Moved" : "Moved, gone since" : f.state == State::Stuck ? "Still there" : "Not in the folder");
}
std::string ranText(const Found& f) { return i18n::tr(f.ran == Ran::Yes ? "Yes" : f.ran == Ran::No ? "No" : "Can't tell"); }
std::string ranDesc(const Found& f) {
    return i18n::tr(f.ran == Ran::Yes  ? f.now ? "It was loaded in this game, so its code already ran before Kerosene could act."
                                               : "It was loaded in an earlier game, so its code ran before Kerosene could act."
                    : f.ran == Ran::No ? "Kerosene saw it arrive in the mods folder while the game ran, and the game didn't load it."
                                       : "It may have run before Kerosene found it, in this game or in an earlier one.");
}
std::string didDesc(const Found& f) {
    if (f.state == State::Moved)
        return util::fmt(i18n::tr("It was moved out of the mods folder into Kerosene\\quarantine, under a name that nothing loads (%s.quarantined). It wasn't deleted.").c_str(), f.id.c_str());
    if (f.state == State::RanOnly)
        return i18n::tr("Its file isn't in the mods folder (any more), so there was nothing Kerosene could move.");
    return i18n::tr(f.why == Why::InUse ? "It couldn't be moved: another program has it open. Close the game and delete it from the mods folder yourself. Kerosene tries again at the next start too."
                    : f.why == Why::NoQuarantine ? "It couldn't be moved: Kerosene can't write to its own folder in the mods folder. Close the game and delete the file yourself."
                                                 : "It couldn't be moved: Windows doesn't allow it. Close the game and delete it from the mods folder yourself. Kerosene tries again at the next start too.");
}

// ---- the pages --------------------------------------------------------------------------------------------------------
void readIt(const std::vector<std::string>& ids) {
    confirm(ids);
    for (const std::string& id : ids) g_warned.insert(id);
}
void whatToDo(ui::Menu& m) {
    m.info("1. Close the Game Now", "What already runs can't be stopped from here. Closing the game ends what runs inside it.")
        .info("2. Scan Your PC", "Run a full scan with Windows Security: Start > Windows Security > Virus & threat protection > Scan options > Full scan.")
        .info("3. Change Your Passwords", "From ANOTHER DEVICE, such as your phone: this PC may still be watched. Start with your email, then Discord, Steam and your bank.")
        .info("4. Sign Out Everywhere", "From that other device too: in each account's settings, sign out of all devices. A stolen sign-in works without your password.");
}
void buildWarning(ui::Menu& m) {
    m.items.clear();
    std::vector<std::string> ids;
    const auto s = status();
    bool ran = false;
    for (const Found& f : s->found) {
        if (!warns(f)) continue;
        ids.push_back(f.id);
        ran = ran || f.ran != Ran::No;
    }
    if (ids.empty()) {
        m.info("Nothing New", "There is no warning you haven't read.");
        return;
    }
    for (const Found& f : s->found) {
        if (!warns(f)) continue;
        m.info("Known Malware", util::fmt(i18n::tr("%s is known malware: a person checked this exact file and confirmed it. %s").c_str(), shown(f).c_str(), f.reason.c_str()),
               [n = showable(f.file, 40)] { return n; })
            .info("Did It Run?", ranDesc(f), [t = ranText(f)] { return t; })
            .info("What Kerosene Did", didDesc(f), [t = stateText(f)] { return t; });
    }
    if (ran) whatToDo(m);
    m.info("What Kerosene Can't Tell You", ids.size() > 1 ? "Kerosene only looked at these files. It can't see what else they did, or what else came with them."
                                                         : "Kerosene only looked at this one file. It can't see what else it did, or what else came with it.");
    m.action("I Have Read This", "The warning doesn't come back for what's listed here. You find it again in Settings > Advanced > Blocked Files.", [ids] {
        readIt(ids);
        ui::pop();
    });
}
void putBackPressed(const std::string& id) {
    const double now = util::now();
    if (g_armed != id || now - g_armedAt > 4.0) {
        g_armed = id;
        g_armedAt = now;
        return util::notify("Press again to put it back in the mods folder");
    }
    g_armed.clear();
    putBack(id);
}
void buildOne(ui::Menu& m) {
    m.items.clear();
    const auto p = find(g_oneId);
    if (!p) {
        m.info("Not Here Any More", "This file isn't in the list of moved files any more.");
        return;
    }
    const Found f = *p;
    m.info("File", f.file == shown(f) ? "Where it was, from the mods folder." : showable(f.file, 400), [n = shown(f)] { return n; })
        .info("Why", !f.listed ? i18n::tr("It was on the list of known bad files when it was found. The list Kerosene has now doesn't have it, or there is no list now.")
                     : f.kind == Kind::Malware ? util::fmt(i18n::tr("Known malware: a person checked this exact file and confirmed it. %s").c_str(), f.reason.c_str())
                                              : util::fmt(i18n::tr("It was taken down and is blocked. %s").c_str(), f.reason.c_str()),
              [f] { return i18n::tr(!f.listed ? "Not on the list now" : f.kind == Kind::Malware ? "Malware" : "Blocked"); })
        .info("Did It Run?", ranDesc(f), [f] { return ranText(f); })
        .info("What Kerosene Did", didDesc(f), [f] { return stateText(f); });
    if (!f.when.empty()) m.info("When", "When Kerosene found it.", [w = f.when] { return w; });
    if (!f.name.empty()) m.info("Listed As", "The name this file has in the list.", [n = f.name] { return n; });
    m.info("SHA-256", f.sha, [h = f.sha.substr(0, 12) + "..."] { return h; });
    if (f.kind == Kind::Malware && f.ran != Ran::No) whatToDo(m);
    if (f.canPutBack)
        m.action("Put Back", "A newer list doesn't have this file any more. It goes back to where it was, unless there is a file of that name now.", [id = f.id] { putBackPressed(id); });
    else if (f.inQuarantine)
        m.info("Put Back", "Only when a newer list doesn't have this file any more.").na();
    if (warns(f)) m.action("I Have Read This", "The warning about this file doesn't come back.", [id = f.id] { readIt({id}); });
}
std::string listText() {
    if (!g_on) return i18n::tr("off");
    const auto s = status();
    if (!s->sequence) return i18n::tr(asked() == Asked::Now ? "asking..." : "no list yet");
    return util::fmt(i18n::tr(s->entries == 1 ? "%zu file" : "%zu files").c_str(), s->entries);
}
std::string listDesc() {
    const auto s = status();
    std::string d = i18n::tr("The signed list from kerosene.gg. It's matched on this PC only, and the saved one works without internet.");
    const time_t t = time_t(s->sequence);  // the website numbers its lists by their time
    struct tm u{};
    if (s->sequence > 1600000000u && s->sequence < 32503680000ull) {
#ifdef _WIN32
        gmtime_s(&u, &t);
#else
        gmtime_r(&t, &u);
#endif
        char b[32];
        if (strftime(b, sizeof b, "%Y-%m-%d", &u)) d += " " + util::fmt(i18n::tr("This one is from %s.").c_str(), b);
    }
    return d;
}
void buildPage(ui::Menu& m) {
    m.items.clear();
    const auto s = status();
    if (std::any_of(s->found.begin(), s->found.end(), warns))
        m.link("Read the Warning", g_warning, "Known malware was in your mods folder: what it means and what to do now.");
    if (s->found.empty())
        m.info("Nothing Was Moved", !g_on          ? "Block Known Bad Files is off: nothing is checked."
                                    : !s->sequence ? "Kerosene doesn't have the list yet, so nothing was checked. It asks for it again by itself."
                                    : !s->checks   ? "The mods folder wasn't looked through yet."
                                                   : "No file from the list of known bad files was found in the mods folder. That only means none that's on the list.");
    for (const Found& f : s->found)
        m.link(showable(f.file.substr(f.file.find_last_of('\\') + 1), 60), g_one,
               !f.listed ? i18n::tr("It isn't on the list Kerosene has now.") : util::fmt(i18n::tr(f.kind == Kind::Malware ? "Known malware. %s" : "Blocked. %s").c_str(), f.reason.c_str()), [id = f.id] { g_oneId = id; })
            .val([t = stateText(f)] { return t; });
    m.info("Known Bad Files", listDesc(), [] { return listText(); });
}

// ---- what the worker left ------------------------------------------------------------------------------------------------
void tellFind(const Found& f, double now) {
    const auto it = g_saidAt.find(f.sha);
    if (it != g_saidAt.end() && now - it->second < kSameNotice) return;
    g_saidAt[f.sha] = now;
    const std::string what = util::fmt(i18n::tr(f.kind == Kind::Malware ? "%s is KNOWN MALWARE." : "%s is on the list of blocked files.").c_str(), shown(f).c_str());
    const char* did = f.state == State::Moved ? "It was moved out of the mods folder."
                      : f.state == State::RanOnly ? "Its file isn't in the mods folder (any more)."
                                                  : "It couldn't be moved: close the game and delete it yourself.";
    const char* ran = f.ran == Ran::Yes ? f.now ? "It already ran in this game: close the game." : "It ran in an earlier game." : f.ran == Ran::No ? "The game didn't load it." : "It may have run before.";
    notice(what + " " + i18n::tr(did) + " " + i18n::tr(ran) + " " + i18n::tr("Settings > Advanced > Blocked Files"));
}
void stopModules(const Event& e) {
    for (uint64_t base : e.modules) {
        // Its module isn't taken out of the game: its code may be running right now. Its scripts end, and its hooks stay.
#ifdef _WIN32
        HMODULE m = nullptr;  // it may have gone since the worker saw it
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(uintptr_t(base)), &m) ||
            uint64_t(uintptr_t(m)) != base)
            continue;
#endif
        const bool addon = addons::switchOffModule(base, "a known bad file");
#ifdef _WIN32
        scriptUnregister(m);
#endif
        util::log("blocklist: %s runs at %llX: its scripts are stopped%s. What it did before stays done", showable(e.text, 200).c_str(), static_cast<unsigned long long>(base),
                  addon ? " and the addon is switched off" : "");
    }
}
void drain(double now) {
    Event e;
    for (int i = 0; i < 32 && take(&e); ++i) {
        switch (e.what) {
        case Event::Log: util::log("%s", e.text.c_str()); break;
        case Event::Running: stopModules(e); break;
        case Event::WorkshopFile: workshop::fileBlocked(e.text, e.gone); break;
        case Event::NewFind:
            if (const auto f = find(e.text)) tellFind(*f, now);
            break;
        case Event::PutBackDone:
            notice(util::fmt(i18n::tr(e.result == PutBack::Done     ? "%s is back in the mods folder"
                                      : e.result == PutBack::Exists ? "%s wasn't put back: there is a file of that name already"
                                                                    : "%s couldn't be put back").c_str(), showable(e.text, 120).c_str()));
            break;
        }
    }
    const auto s = status();
    if (s != g_shownStatus) {
        g_shownStatus = s;
        if (s->loaded && !s->seen.empty() && s->seen != g_seen) {
            g_seen = s->seen;
            settingsm::save();
        }
        const int at = ui::isOpen() ? ui::currentMenu() : -1;
        if (at >= 0 && (at == g_page || at == g_one || at == g_warning)) ui::refresh();
    }
}
// Is it a moment for a page of its own? Never in a mission, an activity, a cutscene or a fade, and not while driving or with the
// police after you. On a game whose missions can't be told, only in the moment the player opens the menu.
enum class Moment : uint8_t { No, Calm, Opened };
Moment moment(bool opened) {
    const Ped me = game::me();
    if (!me.valid() || ui::hidden() || ui::textInputActive() || nativeWardrobe::menuOpen()) return Moment::No;
    const int mission = weatherfix::missionNow();
    if (mission == 1 || weatherfix::missionOn()) return Moment::No;
    if (mission < 0) return opened ? Moment::Opened : Moment::No;
    const bool calm = !PED::IS_PED_DEAD_OR_DYING(me, TRUE) && !CAM::IS_SCREEN_FADED_OUT() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() && !AUDIO::_0x5729033625EDA6F2() &&
           ENTITY::GET_ENTITY_SPEED(me) < 3.f && PLAYER::GET_PLAYER_WANTED_LEVEL(me) <= 0 && !PED::IS_PED_SHOOTING(me);
    return calm ? Moment::Calm : Moment::No;
}
void warnings(double now) {
    const bool opened = ui::isOpen() && !g_wasOpen;
    g_wasOpen = ui::isOpen();
    std::vector<std::string> fresh;
    for (const Found& f : g_shownStatus->found)
        if (warns(f) && !g_warned.count(f.id)) fresh.push_back(f.id);
    if (fresh.empty()) return void(g_calmSince = -1);
    if (ui::isOpen() && ui::currentMenu() == g_warning) {  // it's being read: another one is added to it
        for (const std::string& id : fresh) g_warned.insert(id);
        return;
    }
    for (const std::string& id : fresh)  // one from before this start
        if (g_atStartSaid.insert(id).second)
            if (const auto f = find(id)) tellFind(*f, now);
    const Moment is = moment(opened);
    if (is == Moment::No) return void(g_calmSince = -1);
    if (g_calmSince < 0) g_calmSince = now;
    if (is == Moment::Calm && now - g_calmSince < kCalm) return;
    for (const std::string& id : fresh) g_warned.insert(id);
    if (!ui::isOpen()) ui::open();
    ui::push(g_warning);
}
void unloading() { stop(true); }  // before ViceHook unloads Kerosene, its own reload key included
}  // namespace

bool& enabled() { return g_on; }
int page() { return g_page; }
int buildMenu() {
    g_page = ui::create("Blocked Files");
    g_one = ui::create("Blocked File");
    g_warning = ui::create("Malware Warning");
    for (int id : {g_page, g_one, g_warning}) ui::get(id).remember = false;
    ui::get(g_page).rebuild = buildPage;
    ui::get(g_one).rebuild = buildOne;
    ui::get(g_warning).rebuild = buildWarning;
    return g_page;
}

void tick(double now) {
    if (g_over) return;
    if (!g_ready) {
        g_ready = true;
        g_stay = util::onPluginUnload(&unloading);
        g_askAt = now + kFirstAsk;
        g_shownStatus = status();
#ifndef _WIN32
        g_stay = true;
#endif
        if (!g_stay) util::log("blocklist: this ViceHook doesn't say when it unloads plugins: the mods folder is looked through every 30 seconds instead of watched");
    }
    if (running()) {
        if (g_ranOn != g_on) stop(false), g_stopping = true;  // the switch: the worker starts again as it's set now
    } else if (g_stopping || g_startedAt < -1e8 || g_ranOn != g_on || waiting() || (g_on && now - g_startedAt >= kPollMs / 1000.0)) {
        Options o;
        o.mods = util::moduleDir();
        o.seen = g_seen;
        o.on = g_on;
        o.stay = g_stay;
        o.poll = wine::detected();
        o.core = {reinterpret_cast<const void*>(&blocklist::tick), reinterpret_cast<const void*>(&logLine)};
        const bool again = g_startedAt > -1e8 && (g_stopping || !g_ranOn);  // the switch went on
        g_startedAt = now;
        if (g_on && again) g_askSoon = true;
        g_stopping = false;
        g_ranOn = g_on;
        start(o);
    }
#ifndef _WIN32
    simStep();
#endif
    static Asked was = Asked::Never;
    const Asked is = asked();
    if (is != was && is != Asked::Now) g_askAt = now + (is == Asked::Failed ? kAskFailed : kAskAgain);
    was = is;
    if (g_askSoon && is != Asked::Now) {  // what ended the last request was the switch, not the connection
        g_askSoon = false;
        if (is != Asked::Answered) g_askAt = std::min(g_askAt, now);
    }
    if (g_on && is != Asked::Now && now >= g_askAt) {
        g_askAt = now + kAskFailed;
        was = Asked::Now;
        if (!ask(wine::detected())) was = asked(), g_askAt = now + 5;  // the last request's thread isn't through yet
    }
    drain(now);
    if (!ui::hidden() && !g_notices.empty()) {
        ui::notice(g_notices.front(), false);
        g_notices.erase(g_notices.begin());
    }
    warnings(now);
}
void unload() {
    g_over = true;
    stop(false);
}

void readSettings(const util::Ini& ini) {
    g_on = ini.geti("block_bad_files", 1) != 0;
    g_seen = util::trim(ini.get("blocklist_seen", ""));
}
void writeSettings(util::Ini& ini) {
    ini.seti("block_bad_files", g_on);
    ini.set("blocklist_seen", g_seen);
}
std::string diagnosticSummary() {
    const auto s = status();
    std::string out = util::fmt("  enabled=%s list=%llu entries=%zu found=%zu\n", g_on ? "yes" : "no", static_cast<unsigned long long>(s->sequence), s->entries, s->found.size());
    for (const Found& f : s->found)
        out += util::fmt("  - %s [%s] %s, ran: %s, %s\n", shown(f).c_str(), f.kind == Kind::Malware ? "malware" : "blocked", f.state == State::Moved ? "moved" : f.state == State::Stuck ? "not moved" : "not in the folder",
                         f.ran == Ran::Yes ? "yes" : f.ran == Ran::No ? "no" : "unknown", f.sha.c_str());
    return out;
}
}  // namespace blocklist
