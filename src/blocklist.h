// Kerosene - known bad files (0.15.7): a signed list from kerosene.gg of files known to be bad, matched by SHA-256 on this
// PC only, and moved out of the mods folder into Kerosene\quarantine\. docs/WORKSHOP.md has the whole design.
//
//   blocklist.cpp        the list, the matching, the quarantine and the folder watch, on threads of their own. No natives,
//                        no menu: tests\blocklist runs it on real folders, real threads and a broken server.
//   blocklist_menu.cpp   the switch, the notices, the warning page and the page with what was moved (UI fiber)
//
// It only stops files that are already on the list. A bad file that is in the mods folder when the game starts is loaded by
// ViceHook before Kerosene runs: it has run once by the time it's moved, and nothing here says otherwise.
#pragma once

#include "core.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace blocklist {
using Sha = std::array<uint8_t, 32>;
enum class Kind : uint8_t { Blocked, Malware };  // taken down for another reason; malware, confirmed by a person

struct Entry {
    Sha sha{};
    uint64_t size = 0;
    bool sized = false;
    Kind kind = Kind::Blocked;
    std::string name, reason;  // only shown, already cleaned (showable)
};
struct List {
    uint64_t sequence = 0;
    std::vector<Entry> files;     // by hash
    std::vector<uint64_t> sizes;  // every size on it
    bool allSized = true;         // then only a file of one of these sizes has to be read
    const Entry* find(const Sha& sha) const;
    bool sizeFits(uint64_t size) const;
};
constexpr uint64_t kListMax = 1u << 20;
constexpr size_t kEntriesMax = 10000;
// blocklist.json's text. The caller has checked its signature. False: refused, *err says why.
bool parse(const std::string& text, List* out, std::string* err);
// A text from the list, or a file's name, as it may be shown: no control, direction or formatting characters, not too long.
std::string showable(const std::string& s, size_t chars);

enum class State : uint8_t {
    Moved,   // in the quarantine
    Stuck,   // still where it was: it couldn't be moved
    RanOnly  // it ran, and the file itself was already gone (or another one) when it was looked for
};
enum class Ran : uint8_t { No, Yes, Unknown };
enum class Why : uint8_t { None, InUse, NoRights, NoQuarantine };  // Stuck: why
struct Found {
    std::string id;        // its name in the quarantine
    std::string file;      // where it was, from the mods folder ("sub\\Bad.asi")
    std::string sha, name, reason, when;
    uint64_t size = 0, sequence = 0;  // sequence: the list that had it
    Kind kind = Kind::Blocked;
    State state = State::Moved;
    Ran ran = Ran::Unknown;
    Why why = Why::None;
    bool told = false;     // the player confirmed the warning
    bool inQuarantine = false, canPutBack = false;
    bool now = false;      // found in this game (false: read from its record)
    bool listed = true;    // on the list in use, or found with one in this game. False: kind, name and reason say nothing
};
// What the worker has for the menu. A new one each time something changes.
struct Status {
    uint64_t sequence = 0;       // the list in use (0: none)
    std::string seen;            // "<sequence> <sha256>" of the newest list accepted, for settings.ini
    size_t entries = 0;
    bool loaded = false;         // the saved list and the quarantine were read
    unsigned checks = 0;         // times the whole mods folder was looked through
    std::vector<Found> found;
};
enum class PutBack : uint8_t { Done, Exists, Failed };
struct Event {
    enum What : uint8_t { Log, NewFind, Running, WorkshopFile, PutBackDone } what = Log;
    std::string text;            // Log: the line. NewFind: the id. WorkshopFile, PutBackDone: the file
    std::vector<uint64_t> modules;  // Running: the modules its code runs in
    bool gone = false;           // WorkshopFile: moved away (false: put back)
    PutBack result = PutBack::Done;
};

struct Options {
    std::wstring mods;           // the mods folder, with a backslash at its end
    std::string seen;            // Status::seen from last time
    bool on = true;              // the switch. Off: only the records are read
    bool stay = false;           // keep watching. Only with a ViceHook that says when it unloads Kerosene (see stop)
    bool poll = false;           // notifications can't be relied on here (Wine): look every kPoll too
    std::vector<const void*> core;  // an address in each module that is never moved (Kerosene, ViceHook)
};
constexpr unsigned kPollMs = 30000;
// UI fiber, all of these. None waits for the disk or the network, except stop(true).
bool start(const Options& o);    // the worker; false while the last one still ends
bool running();
void stop(bool wait, unsigned ms = 2000);  // wait: the check it's in is finished first, for ms at most
void release();                  // DllMain's detach: the handles go (no thread of ours is left then)
bool waiting();                  // something was asked that a worker has to do
void putBack(const std::string& id);
void confirm(const std::vector<std::string>& ids);
std::shared_ptr<const Status> status();
bool take(Event* e);
bool blocked(const std::string& shaHex, std::string* reason = nullptr);  // on the list in use
// Asks kerosene.gg for the list, on a thread that ends by itself after kFetchMs at most.
constexpr unsigned kFetchMs = 20000;
enum class Asked : uint8_t { Never, Now, Answered, Failed };
bool ask(bool wine = false);     // wine: requests can't be broken off there, so no step of one may take long
Asked asked();
#ifndef _WIN32
void simStep();                  // the simulator has no threads: a worker's round, here
#endif

// blocklist_menu.cpp
bool& enabled();                 // Settings > Advanced > Block Known Bad Files
int buildMenu();                 // the pages (before the Workshop's and Settings, which link to them)
int page();                      // Settings > Advanced > Blocked Files
void tick(double now);
void unload();                   // Unload Kerosene: no more of any of it until the next start
void readSettings(const util::Ini& ini);
void writeSettings(util::Ini& ini);
std::string diagnosticSummary();
}  // namespace blocklist
