// Kerosene - known bad files (0.15.7): the list, the matching, the quarantine and the folder watch. See blocklist.h.
//
// Two threads, both below normal priority, both with their own reference to Kerosene.asi, so neither ever runs code that
// was unloaded. The fetch thread asks kerosene.gg and ends. The worker does everything that touches the disk: it reads the
// saved list (its signature is checked each time), looks through the mods folder, and then sleeps until Windows says that
// something in there changed. The game's and the menu's thread only ever take over what they left (status, take).
//
// A file is only moved by what it is, never by its name:
//   - it's opened with no one else allowed to write to it, hashed through that handle, and renamed through the same handle.
//     So what is moved is what was hashed, whatever happens to the name meanwhile;
//   - where that handle really leads has to be inside the mods folder. Links and junctions aren't followed;
//   - what this game runs Kerosene with (Kerosene, ViceHook, its loader) is never moved, by the hash of the files that are
//     loaded. A bad file that only calls itself Kerosene.asi has another hash;
//   - nothing in the quarantine is ever overwritten, and nothing is ever deleted.
#include "blocklist.h"
#include "workshop.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwctype>
#include <deque>
#include <mutex>
#include <set>

#ifdef _WIN32
#include <tlhelp32.h>
#include <psapi.h>
#include <winioctl.h>
#else
#include <filesystem>
#endif

namespace instance { bool otherCopyOwns(); }

namespace blocklist {
// =======================================================================================================================
//  the list
// =======================================================================================================================
const Entry* List::find(const Sha& sha) const {
    const auto it = std::lower_bound(files.begin(), files.end(), sha, [](const Entry& e, const Sha& s) { return e.sha < s; });
    return it != files.end() && it->sha == sha ? &*it : nullptr;
}
bool List::sizeFits(uint64_t size) const { return !allSized || std::binary_search(sizes.begin(), sizes.end(), size); }

std::string showable(const std::string& s, size_t chars) {
    std::string out;
    size_t n = 0;
    for (size_t i = 0; i < s.size() && n < chars;) {
        const uint8_t c = uint8_t(s[i]);
        const size_t len = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        uint32_t u = len == 1 ? c : len == 2 ? c & 0x1F : len == 3 ? c & 0x0F : c & 0x07;
        bool ok = len != 0 && i + len <= s.size();
        for (size_t k = 1; ok && k < len; ++k) {
            ok = (uint8_t(s[i + k]) & 0xC0) == 0x80;
            u = u << 6 | (uint8_t(s[i + k]) & 0x3F);
        }
        if (!ok || (len == 3 && (u < 0x800 || (u >= 0xD800 && u < 0xE000))) || (len == 4 && (u < 0x10000 || u > 0x10FFFF))) {
            ++i;  // not UTF-8
            continue;
        }
        i += len;
        // Control characters, what turns the direction of a text round or shows nothing, and what starts a code in a game text.
        if (u < 0x20 || (u >= 0x7F && u < 0xA0) || u == 0xAD || u == 0x61C || (u >= 0x200B && u <= 0x200F) || (u >= 0x2028 && u <= 0x202E) ||
            (u >= 0x2060 && u <= 0x206F) || u == 0xFEFF || (u >= 0xFFF0 && u <= 0xFFFF) || u >= 0xE0000 || u == '~' || u == '<' || u == '>' ||
            u == '`' || u == '^')
            continue;
        out.append(s, i - len, len);
        ++n;
    }
    return util::trim(out);
}

bool parse(const std::string& text, List* out, std::string* err) {
    if (text.size() > kListMax) return *err = "it's too big", false;
    json::Value v;
    if (!json::parse(text, &v, err)) return false;
    // One signing key signs the Workshop's catalog too: each says what it is, and one that says both is neither.
    if (v.type != json::Value::Object || v.n("kerosene_blocklist") != 1 || v.get("kerosene_workshop")) return *err = "it isn't a list of bad files", false;
    int marks = 0;
    for (const auto& m : v.obj) marks += m.first == "kerosene_blocklist" || m.first == "sequence" || m.first == "files";
    const json::Value* files = v.get("files");
    const double seq = v.n("sequence", -1);
    if (marks != 3 || !files || files->type != json::Value::Array || !(seq >= 1 && seq < 9e15) || seq != double(uint64_t(seq)))
        return *err = "it isn't written as a list of bad files is", false;
    if (files->arr.size() > kEntriesMax) return *err = "it has too many entries", false;
    List l;
    l.sequence = uint64_t(seq);
    for (const json::Value& f : files->arr) {
        if (f.type != json::Value::Object) return *err = "an entry isn't one", false;
        const std::string kind = f.s("kind");
        if (kind != "malware" && kind != "blocked") continue;  // a later Kerosene's
        Entry e;
        e.kind = kind == "malware" ? Kind::Malware : Kind::Blocked;
        if (!wcrypto::unhex(util::lower(f.s("sha256")), e.sha.data(), 32)) return *err = "an entry has no SHA-256", false;
        if (const json::Value* size = f.get("size")) {
            if (size->type != json::Value::Number || !(size->num >= 0 && size->num < 9e15) || size->num != double(uint64_t(size->num)))
                return *err = "an entry's size isn't one", false;
            e.size = uint64_t(size->num);
            e.sized = true;
        }
        e.name = showable(f.s("name"), 64);
        e.reason = showable(f.s("reason"), 200);
        l.files.push_back(std::move(e));
    }
    // The same file twice: as malware if either says so.
    std::stable_sort(l.files.begin(), l.files.end(), [](const Entry& a, const Entry& b) { return a.sha != b.sha ? a.sha < b.sha : a.kind > b.kind; });
    for (size_t i = 1; i < l.files.size(); ++i)
        if (l.files[i].sha == l.files[i - 1].sha && (!l.files[i].sized || !l.files[i - 1].sized || l.files[i].size != l.files[i - 1].size))
            l.files[i].sized = l.files[i - 1].sized = false;  // they disagree about the size: then it doesn't count
    for (const Entry& e : l.files)
        if (e.sized) l.sizes.push_back(e.size);
        else l.allSized = false;
    l.files.erase(std::unique(l.files.begin(), l.files.end(), [](const Entry& a, const Entry& b) { return a.sha == b.sha; }), l.files.end());
    std::sort(l.sizes.begin(), l.sizes.end());
    *out = std::move(l);
    return true;
}

namespace {
constexpr unsigned kSettleMs = 300;      // after the last change to a file, before it's looked at
constexpr unsigned kBusyMs = 1000;       // a file somebody still writes to: looked at again
constexpr unsigned kBusyLongMs = 30000;  // ... and after this it's read anyway
constexpr unsigned kStuckMs = 60000;     // one that couldn't be moved: tried again
constexpr size_t kWalkMax = 200000;      // names looked at in one check
constexpr int kDepthMax = 48;

// =======================================================================================================================
//  what the threads share
// =======================================================================================================================
struct NewList {
    std::string text, sig, etag;
    List list;
};
struct Command {
    enum What : uint8_t { PutBackIt, Confirm } what;
    std::vector<std::string> ids;
};
std::mutex g_mx;  // everything from here to g_asked
std::deque<Command> g_commands;
std::shared_ptr<NewList> g_arrived;
std::shared_ptr<const Status> g_status = std::make_shared<Status>();
std::shared_ptr<const List> g_list;  // the list in use
std::string g_etag;                  // its ETag
std::deque<Event> g_events;
Asked g_asked = Asked::Never;
std::string g_askSaid;               // why the last one failed: logged when it changes

std::atomic<bool> g_quit{false};     // finish the check, then end
std::atomic<bool> g_abort{false};    // end now

void say(std::string line) {
    std::lock_guard<std::mutex> lk(g_mx);
    Event e;
    e.text = std::move(line);
    g_events.push_back(std::move(e));
}
void tell(Event e) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_events.push_back(std::move(e));
}
uint64_t ticks() {
#ifdef _WIN32
    return GetTickCount64();
#else
    return uint64_t(util::now() * 1000.0);
#endif
}

// =======================================================================================================================
//  names
// =======================================================================================================================
std::wstring lowered(std::wstring s) {
#ifdef _WIN32
    if (!s.empty()) CharLowerBuffW(s.data(), DWORD(s.size()));
#else
    for (wchar_t& c : s) c = wchar_t(towlower(c));
#endif
    return s;
}
std::wstring nameOf(const std::wstring& p) { return p.substr(p.find_last_of(L'\\') + 1); }

// The files that are looked at: .asi, .dll and .exe, and what one of them is when it's set aside (Bad.asi.off, Bad.dll.kwold).
// Windows also gives ViceHook a file such as Bad.asix or "Bad.a si" for "*.asi", by its short name.
bool candidate(const std::wstring& rel) {
    std::wstring n = lowered(nameOf(rel));
    n.erase(std::remove(n.begin(), n.end(), L' '), n.end());
    for (size_t dot = n.find(L'.'); dot != std::wstring::npos; dot = n.find(L'.', dot + 1)) {
        const std::wstring e = n.substr(dot + 1, 3);
        if (e == L"asi" || e == L"dll" || e == L"exe") return true;
    }
    return false;
}
const wchar_t kQuarantine[] = L"Kerosene\\quarantine";
// A path from a record (a file anyone can edit), as one below the mods folder: no way out of it, no stream, no device.
bool safeRel(const std::wstring& rel) {
    if (rel.empty() || rel.size() > 4000 || rel.front() == L'\\' || rel.back() == L'\\') return false;
    for (wchar_t c : rel)
        if (c < 32 || wcschr(L"/:*?\"<>|", c)) return false;
    for (size_t at = 0; at <= rel.size();) {
        const size_t end = std::min(rel.find(L'\\', at), rel.size());
        const std::wstring part = rel.substr(at, end - at);
        if (part.find_first_not_of(L". ") == std::wstring::npos) return false;  // "", "..". Every path is used as it is (\\\\?\\)
        at = end + 1;
    }
    return true;
}
bool isExe(const std::wstring& rel) {
    const std::wstring l = lowered(nameOf(rel));
    return l.find(L".exe") != std::wstring::npos;
}
void pause(unsigned ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    (void)ms;
#endif
}
std::string hexOf(const Sha& s) { return wcrypto::hex(s.data(), 32); }
std::string now() {
    const time_t t = time(nullptr);
    struct tm l{};
#ifdef _WIN32
    if (localtime_s(&l, &t)) return "";  // a clock past the year 3000: strftime would end the game
#else
    if (!localtime_r(&t, &l)) return "";
#endif
    char b[32];
    return strftime(b, sizeof b, "%Y-%m-%d %H:%M", &l) ? b : "";
}

// =======================================================================================================================
//  the disk
// =======================================================================================================================
enum class Disk : uint8_t { Ok, Gone, Busy, Denied, Changed, Outside, Stopped, Exists, Failed };

struct Stamp {  // what tells that a file is still the one it was
    uint64_t size = 0, written = 0, changed = 0, id = 0;
    bool operator==(const Stamp& o) const { return size == o.size && written == o.written && changed == o.changed && id == o.id; }
};

#ifdef _WIN32
struct Handle {
    HANDLE h = INVALID_HANDLE_VALUE;
    Handle() = default;
    explicit Handle(HANDLE x) : h(x) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { close(); }
    void close() {
        if (ok()) CloseHandle(h);
        h = INVALID_HANDLE_VALUE;
    }
    bool ok() const { return h != INVALID_HANDLE_VALUE && h != nullptr; }
};
Disk fromError(DWORD e) {
    switch (e) {
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: case ERROR_INVALID_NAME: case ERROR_BAD_NETPATH: case ERROR_DELETE_PENDING: return Disk::Gone;
    case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: case ERROR_USER_MAPPED_FILE: return Disk::Busy;
    case ERROR_ALREADY_EXISTS: case ERROR_FILE_EXISTS: return Disk::Exists;
    case ERROR_ACCESS_DENIED: case ERROR_WRITE_PROTECT: case ERROR_PRIVILEGE_NOT_HELD: return Disk::Denied;
    default: return Disk::Failed;
    }
}
std::wstring longPath(const std::wstring& p) {
    if (p.compare(0, 4, L"\\\\?\\") == 0) return p;
    if (p.compare(0, 2, L"\\\\") == 0) return L"\\\\?\\UNC\\" + p.substr(2);
    return L"\\\\?\\" + p;
}
std::wstring finalPath(HANDLE h, DWORD how = VOLUME_NAME_DOS) {
    std::wstring b(1024, L'\0');
    DWORD n = GetFinalPathNameByHandleW(h, b.data(), DWORD(b.size()), FILE_NAME_NORMALIZED | how);
    if (n >= b.size()) {
        b.resize(size_t(n) + 1);
        n = GetFinalPathNameByHandleW(h, b.data(), DWORD(b.size()), FILE_NAME_NORMALIZED | how);
    }
    b.resize(n < b.size() ? n : 0);
    // A drive Windows has no name of its own for (some RAM disks and virtual drives): by its device.
    if (b.empty() && how == VOLUME_NAME_DOS) {
        b = finalPath(h, VOLUME_NAME_NT);
        if (!b.empty()) b = L"\\\\?\\GLOBALROOT" + b;
    }
    return b;
}
std::wstring g_root;    // the mods folder as it really is, without a backslash at its end
std::wstring g_rootNt;  // ... by its device

std::wstring abs(const std::wstring& rel) { return rel.empty() ? g_root : g_root + L"\\" + rel; }
bool below(const std::wstring& path, const std::wstring& dir) {
    return !dir.empty() && path.size() > dir.size() + 1 && path[dir.size()] == L'\\' && CompareStringOrdinal(path.c_str(), int(dir.size()), dir.c_str(), int(dir.size()), TRUE) == CSTR_EQUAL;
}
// A link or a junction: something that stands for another place. (A file of OneDrive's or a compressed one isn't.)
bool isLink(HANDLE h) {
    FILE_ATTRIBUTE_TAG_INFO t{};
    if (!GetFileInformationByHandleEx(h, FileAttributeTagInfo, &t, sizeof t)) {
        const DWORD e = GetLastError();
        BY_HANDLE_FILE_INFORMATION i;
        // exFAT and FAT have no links, and don't know the question
        return (e != ERROR_INVALID_PARAMETER && e != ERROR_INVALID_FUNCTION && e != ERROR_NOT_SUPPORTED) || !GetFileInformationByHandle(h, &i) || (i.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
    }
    return ((t.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(t.ReparseTag));
}
bool stampOf(HANDLE h, Stamp* s, DWORD* attributes) {
    BY_HANDLE_FILE_INFORMATION i;
    FILE_BASIC_INFO b;
    if (!GetFileInformationByHandle(h, &i) || !GetFileInformationByHandleEx(h, FileBasicInfo, &b, sizeof b)) return false;
    s->size = uint64_t(i.nFileSizeHigh) << 32 | i.nFileSizeLow;
    s->id = uint64_t(i.nFileIndexHigh) << 32 | i.nFileIndexLow;
    s->written = uint64_t(b.LastWriteTime.QuadPart);
    s->changed = uint64_t(b.ChangeTime.QuadPart);
    *attributes = i.dwFileAttributes;
    return true;
}
Disk hashHandle(HANDLE h, Sha* out) {
    std::vector<uint8_t> buf(256u << 10);
    wcrypto::Sha256 sha;
    LARGE_INTEGER zero{};
    if (!SetFilePointerEx(h, zero, nullptr, FILE_BEGIN)) return fromError(GetLastError());
    for (;;) {
        if (g_abort.load()) return Disk::Stopped;
        DWORD got = 0;
        if (!ReadFile(h, buf.data(), DWORD(buf.size()), &got, nullptr)) return fromError(GetLastError());
        if (!got) break;
        sha.update(buf.data(), got);
    }
    sha.final(out->data());
    return Disk::Ok;
}
bool openRoot(const std::wstring& mods) {
    g_root.clear();
    std::wstring m = mods;
    while (!m.empty() && m.back() == L'\\') m.pop_back();
    if (m.size() < 3) return false;  // never a whole drive
    const Handle h(CreateFileW(longPath(m).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
    if (!h.ok()) return false;
    g_root = finalPath(h.h);
    g_rootNt = finalPath(h.h, VOLUME_NAME_NT);
    while (!g_root.empty() && g_root.back() == L'\\') g_root.pop_back();
    return g_root.size() > 7;
}
bool remoteRoot() { return g_root.compare(0, 8, L"\\\\?\\UNC\\") == 0 || GetDriveTypeW((g_root.substr(0, 6) + L"\\").c_str()) == DRIVE_REMOTE; }

enum class Node : uint8_t { None, File, Dir, Link };
Node nodeAt(const std::wstring& rel) {
    const Handle h(CreateFileW(abs(rel).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                               FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    FILE_BASIC_INFO b;
    if (!h.ok() || !GetFileInformationByHandleEx(h.h, FileBasicInfo, &b, sizeof b)) return Node::None;
    if (isLink(h.h)) return Node::Link;
    return b.FileAttributes & FILE_ATTRIBUTE_DIRECTORY ? Node::Dir : Node::File;
}
bool surelyGone(const std::wstring& rel) {  // not only unreadable, and the mods folder itself is there
    if (GetFileAttributesW(abs(rel).c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    const DWORD e = GetLastError();
    return (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) && GetFileAttributesW(g_root.c_str()) != INVALID_FILE_ATTRIBUTES;
}
std::wstring shortName(const std::wstring& rel) {
    wchar_t b[2048];
    const DWORD n = GetShortPathNameW(abs(rel).c_str(), b, 2048);
    return n && n < 2048 ? nameOf(std::wstring(b, n)) : L"";
}
// Every candidate in `from` (a folder; "" the mods folder) and below. False: not everything (folders in folders in folders...).
template <class Fn> bool walk(const std::wstring& from, Fn each) {
    struct Dir { std::wstring rel; int depth; };
    std::vector<Dir> todo{{from, 0}};
    size_t seen = 0;
    bool whole = true;
    while (!todo.empty()) {
        const Dir d = std::move(todo.back());
        todo.pop_back();
        WIN32_FIND_DATAW fd;
        const HANDLE f = FindFirstFileExW((abs(d.rel) + L"\\*").c_str(), FindExInfoStandard, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (f == INVALID_HANDLE_VALUE) continue;
        do {
            if (g_abort.load() || ++seen > kWalkMax) {
                FindClose(f);
                return false;
            }
            const std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(fd.dwReserved0)) continue;
            const std::wstring rel = d.rel.empty() ? n : d.rel + L"\\" + n;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (d.depth < kDepthMax) todo.push_back({rel, d.depth + 1});
                else whole = false;
            } else if (candidate(rel) || candidate(fd.cAlternateFileName)) {
                each(rel);
            }
        } while (FindNextFileW(f, &fd));
        FindClose(f);
    }
    return whole;
}
// What a file is, if the list could have it. *sha is only set when it was read: *read.
// anyway: somebody has had it open for writing for long: read it all the same.
Disk look(const std::wstring& rel, const List& list, const Stamp* known, bool anyway, bool quietly, Stamp* stamp, Sha* sha, bool* read) {
    *read = false;
    const std::wstring path = abs(rel);
    const DWORD share = FILE_SHARE_READ | FILE_SHARE_DELETE, flags = FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_BACKUP_SEMANTICS;
    Handle h(CreateFileW(path.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, flags, nullptr));
    DWORD error = h.ok() ? 0 : GetLastError();
    if (error == ERROR_SHARING_VIOLATION && anyway) {
        h.h = CreateFileW(path.c_str(), GENERIC_READ, share | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, flags, nullptr);
        error = h.ok() ? 0 : GetLastError();
    }
    if (error) return fromError(error);
    DWORD attributes = 0;
    if (!stampOf(h.h, stamp, &attributes)) return Disk::Failed;
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) || isLink(h.h)) return Disk::Gone;
    if (attributes & (FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_RECALL_ON_OPEN)) return Disk::Gone;  // only in the cloud: reading it would fetch it
    if (!list.sizeFits(stamp->size) || (known && *known == *stamp && (quietly || stamp->changed))) return Disk::Ok;  // (exFAT: no time of change, so its stamp isn't enough when Windows said that it changed)
    if (!below(finalPath(h.h), g_root)) return Disk::Outside;
    if (!anyway) {  // nobody writes to it: let others at it again while it's read
        h.close();
        h.h = CreateFileW(path.c_str(), GENERIC_READ, share | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, flags, nullptr);
        if (!h.ok()) return fromError(GetLastError());
        if (!stampOf(h.h, stamp, &attributes)) return Disk::Failed;
    }
    if (quietly) {  // a check of everything gives way to what the game reads
        FILE_IO_PRIORITY_HINT_INFO low{IoPriorityHintLow};
        SetFileInformationByHandle(h.h, FileIoPriorityHintInfo, &low, sizeof low);
    }
    if (const Disk d = hashHandle(h.h, sha); d != Disk::Ok) return d;
    Stamp after;
    if (!stampOf(h.h, &after, &attributes) || !(after == *stamp)) return Disk::Busy;  // it changed while it was read
    *read = true;
    return Disk::Ok;
}
// A folder of Kerosene's own in the mods folder, made if it isn't there. Not through a link.
bool ownFolder(const std::wstring& rel) {
    for (size_t at = 0; at != std::wstring::npos;) {
        at = rel.find(L'\\', at + 1);
        const std::wstring part = rel.substr(0, at);
        if (!CreateDirectoryW(abs(part).c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
        if (nodeAt(part) != Node::Dir) return false;
        // Wine doesn't call a symbolic link one: where it leads tells.
        const Handle h(CreateFileW(abs(part).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
        if (!h.ok() || !below(finalPath(h.h), g_root)) return false;
    }
    return true;
}
// Moves the file `from` to `to` (both from the mods folder) if it is still the one with this hash. By one handle that nobody
// can write to or rename through meanwhile. Never over a file that is there.
Disk moveExact(const std::wstring& from, const std::wstring& to, const Sha& sha) {
    Handle h(CreateFileW(abs(from).c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!h.ok()) return fromError(GetLastError());
    if (isLink(h.h) || !below(finalPath(h.h), g_root)) return Disk::Outside;
    Sha is;
    if (const Disk d = hashHandle(h.h, &is); d != Disk::Ok) return d;
    if (is != sha) return Disk::Changed;
    const std::wstring target = abs(to);
    std::vector<uint8_t> b(sizeof(FILE_RENAME_INFO) + target.size() * sizeof(wchar_t));
    FILE_RENAME_INFO* r = reinterpret_cast<FILE_RENAME_INFO*>(b.data());
    r->ReplaceIfExists = FALSE;
    r->RootDirectory = nullptr;
    r->FileNameLength = DWORD(target.size() * sizeof(wchar_t));
    memcpy(r->FileName, target.c_str(), (target.size() + 1) * sizeof(wchar_t));
    if (SetFileInformationByHandle(h.h, FileRenameInfo, r, DWORD(b.size()))) return Disk::Ok;
    const DWORD e = GetLastError();
    if (e != ERROR_INVALID_FUNCTION && e != ERROR_NOT_SUPPORTED && e != ERROR_CALL_NOT_IMPLEMENTED && e != ERROR_INVALID_PARAMETER && e != ERROR_INVALID_LEVEL)
        return e == ERROR_ACCESS_DENIED && GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES ? Disk::Exists : fromError(e);
    // An old Wine can't rename by a handle: by name then, and looked at again where it landed.
    h.close();
    if (!MoveFileExW(abs(from).c_str(), target.c_str(), 0)) return fromError(GetLastError());
    Handle moved(CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (moved.ok() && hashHandle(moved.h, &is) == Disk::Ok && is == sha) return Disk::Ok;
    moved.close();
    MoveFileExW(target.c_str(), abs(from).c_str(), 0);
    return Disk::Changed;
}
bool readAll(const std::wstring& rel, std::string* out, uint64_t max) {
    const Handle h(CreateFileW(abs(rel).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    LARGE_INTEGER size;
    if (!h.ok() || !GetFileSizeEx(h.h, &size) || uint64_t(size.QuadPart) > max) return false;
    out->resize(size_t(size.QuadPart));
    DWORD got = 0;
    return ReadFile(h.h, out->data(), DWORD(out->size()), &got, nullptr) && got == out->size();
}
// Whole or not at all.
bool writeAll(const std::wstring& rel, const std::string& text) {
    const std::wstring path = abs(rel), part = path + L".part";
    {
        const Handle h(CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        DWORD put = 0;
        if (!h.ok() || !WriteFile(h.h, text.data(), DWORD(text.size()), &put, nullptr) || put != text.size() || !FlushFileBuffers(h.h)) {
            DeleteFileW(part.c_str());
            return false;
        }
    }
    if (MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(part.c_str());
    return false;
}
void removeOwn(const std::wstring& rel) { DeleteFileW(abs(rel).c_str()); }
std::vector<std::wstring> recordNames() {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW fd;
    const HANDLE f = FindFirstFileW(abs(std::wstring(kQuarantine) + L"\\*.json").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE) return out;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && out.size() < 2000) out.push_back(fd.cFileName);
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    return out;
}

// ---- what runs in this game ------------------------------------------------------------------------------------------
// ViceHook loads each plugin from a copy in %TEMP%\ViceHook\<process>-<n>\. Windows knows the file behind a module; its path
// as GetModuleFileName has it is the mods folder's, which ViceHook answers for its copies.
struct Module { uint64_t base; std::wstring file; };  // file: by its device
std::wstring fileBehind(const void* at) {
    std::wstring b(2048, L'\0');
    const DWORD n = K32GetMappedFileNameW(GetCurrentProcess(), const_cast<void*>(at), b.data(), DWORD(b.size()));
    b.resize(n < b.size() ? n : 0);
    return b;
}
std::wstring moduleName(const void* at) {
    HMODULE m = nullptr;
    wchar_t b[2048];
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(at), &m)) return {};
    return nameOf(std::wstring(b, GetModuleFileNameW(m, b, 2048)));
}
std::vector<Module> modules(bool* whole) {
    std::vector<Module> out;
    *whole = false;
    HANDLE s = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 5 && s == INVALID_HANDLE_VALUE; ++i) s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (s == INVALID_HANDLE_VALUE) return out;
    MODULEENTRY32W me;
    me.dwSize = sizeof me;
    for (BOOL ok = Module32FirstW(s, &me); ok; ok = Module32NextW(s, &me)) {
        std::wstring f = fileBehind(me.modBaseAddr);
        if (!f.empty()) out.push_back({uint64_t(reinterpret_cast<uintptr_t>(me.modBaseAddr)), std::move(f)});
    }
    *whole = !out.empty();
    CloseHandle(s);
    return out;
}
// The file by that name. Wine doesn't open a device's path: there by the drive that stands for the device.
HANDLE openBehind(const std::wstring& device) {
    auto open = [](const std::wstring& p) {
        return CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    };
    HANDLE h = open(L"\\\\?\\GLOBALROOT" + device);
    for (wchar_t d = L'A'; h == INVALID_HANDLE_VALUE && d <= L'Z'; ++d) {
        const wchar_t drive[3] = {d, L':', 0};
        wchar_t to[512];
        if (QueryDosDeviceW(drive, to, 512) && below(device, to)) h = open(longPath(drive + device.substr(wcslen(to))));
    }
    if (h == INVALID_HANDLE_VALUE && device.compare(0, 4, L"\\??\\") == 0) h = open(L"\\\\?\\" + device.substr(4));
    return h;
}
Disk hashBehind(const std::wstring& device, const List* onlyFitting, Sha* sha) {
    const Handle h(openBehind(device));
    LARGE_INTEGER size;
    if (!h.ok() || !GetFileSizeEx(h.h, &size)) return Disk::Failed;
    if (onlyFitting && !onlyFitting->sizeFits(uint64_t(size.QuadPart))) return Disk::Changed;
    return hashHandle(h.h, sha);
}
bool fromPlugins(const std::wstring& device) { return below(device, g_rootNt) || lowered(device).find(L"\\vicehook\\") != std::wstring::npos; }
// ViceHook's own loader: loaded from beside the game's program, which is where it has to be to start at all, with the name of
// its log in it. Anything loaded from the mods folder is never taken for it, whatever it has in it.
bool loaderAt(const std::wstring& device) {
    const std::wstring exe = fileBehind(GetModuleHandleW(nullptr));
    const size_t cut = exe.find_last_of(L'\\');
    if (cut == std::wstring::npos || lowered(device.substr(0, device.find_last_of(L'\\'))) != lowered(exe.substr(0, cut)) || lowered(device) == lowered(exe)) return false;
    const Handle h(openBehind(device));
    LARGE_INTEGER size;
    if (!h.ok() || !GetFileSizeEx(h.h, &size) || size.QuadPart > (1 << 20)) return false;
    std::string b(size_t(size.QuadPart), '\0');
    DWORD got = 0;
    static const wchar_t kLog[] = L"\\ViceHookLoader.log";
    return ReadFile(h.h, b.data(), DWORD(b.size()), &got, nullptr) && b.find(std::string(reinterpret_cast<const char*>(kLog), sizeof kLog - sizeof(wchar_t))) != std::string::npos;
}
#else
// ---- the simulator: one thread, a folder ------------------------------------------------------------------------------
namespace fs = std::filesystem;
std::wstring g_root;
fs::path abs(const std::wstring& rel) { return fs::path(simPath((g_root + rel).c_str())); }
bool openRoot(const std::wstring& mods) { g_root = mods; return !mods.empty(); }
bool remoteRoot() { return false; }
enum class Node : uint8_t { None, File, Dir, Link };
template <class Fn> bool walk(const std::wstring& from, Fn each) {
    std::error_code ec;
    std::vector<std::wstring> dirs{from};
    while (!dirs.empty()) {
        const std::wstring d = dirs.back();
        dirs.pop_back();
        for (fs::directory_iterator i(abs(d), ec), end; !ec && i != end; i.increment(ec)) {
            const std::string n = i->path().filename().string();
            const std::wstring rel = (d.empty() ? L"" : d + L"\\") + std::wstring(n.begin(), n.end());
            if (i->is_symlink(ec)) continue;
            if (i->is_directory(ec)) dirs.push_back(rel);
            else if (candidate(rel)) each(rel);
        }
    }
    return true;
}
Disk hashAt(const std::wstring& rel, Sha* sha) { return wcrypto::sha256File(g_root + rel, sha->data(), nullptr) ? Disk::Ok : Disk::Gone; }
Disk look(const std::wstring& rel, const List& list, const Stamp* known, bool, bool, Stamp* stamp, Sha* sha, bool* read) {
    *read = false;
    std::error_code ec;
    stamp->size = fs::file_size(abs(rel), ec);
    if (ec) return Disk::Gone;
    stamp->written = uint64_t(fs::last_write_time(abs(rel), ec).time_since_epoch().count());
    if (!list.sizeFits(stamp->size) || (known && *known == *stamp)) return Disk::Ok;
    *read = true;
    return hashAt(rel, sha);
}
bool ownFolder(const std::wstring& rel) { std::error_code ec; fs::create_directories(abs(rel), ec); return fs::is_directory(abs(rel), ec); }
Disk moveExact(const std::wstring& from, const std::wstring& to, const Sha& sha) {
    Sha is;
    std::error_code ec;
    if (const Disk d = hashAt(from, &is); d != Disk::Ok) return d;
    if (is != sha) return Disk::Changed;
    if (fs::exists(abs(to), ec)) return Disk::Exists;
    fs::rename(abs(from), abs(to), ec);
    return ec ? Disk::Denied : Disk::Ok;
}
bool readAll(const std::wstring& rel, std::string* out, uint64_t max) {
    FILE* f = fopen(abs(rel).c_str(), "rb");
    if (!f) return false;
    out->clear();
    char b[4096];
    for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0 && out->size() <= max;) out->append(b, n);
    fclose(f);
    return out->size() <= max;
}
bool writeAll(const std::wstring& rel, const std::string& text) {
    FILE* f = fopen(abs(rel).c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && ok;
}
void removeOwn(const std::wstring& rel) { std::error_code ec; fs::remove(abs(rel), ec); }
Node nodeAt(const std::wstring& rel) { std::error_code ec; return fs::is_directory(abs(rel), ec) ? Node::Dir : fs::exists(abs(rel), ec) ? Node::File : Node::None; }
bool surelyGone(const std::wstring& rel) { return nodeAt(rel) == Node::None; }
std::vector<std::wstring> recordNames() {
    std::vector<std::wstring> out;
    std::error_code ec;
    for (fs::directory_iterator i(abs(kQuarantine), ec), end; !ec && i != end; i.increment(ec))
        if (i->path().extension() == ".json") { const std::string n = i->path().filename().string(); out.emplace_back(n.begin(), n.end()); }
    return out;
}
struct Module { uint64_t base; std::wstring file; };
std::vector<Module> modules(bool* whole) { *whole = true; return {}; }
std::wstring shortName(const std::wstring&) { return {}; }
Disk hashBehind(const std::wstring&, const List*, Sha*) { return Disk::Failed; }
std::wstring fileBehind(const void*) { return {}; }
std::wstring moduleName(const void*) { return L"Kerosene.asi"; }
bool fromPlugins(const std::wstring&) { return false; }
bool loaderAt(const std::wstring&) { return false; }
#endif

// =======================================================================================================================
//  the worker
// =======================================================================================================================
// Only its own thread touches these. They stay for the next worker (the switch off and on again, a check every 30 s).
struct Pending { uint64_t due = 0, since = 0; bool stuck = false; };
struct Known { Stamp stamp; Sha sha{}; };
struct Worker {
    Options o;
    unsigned checks = 0;
    bool rooted = false, loaded = false, watching = false, walked = false, full = false;
    uint64_t seenSeq = 0;
    std::string seenSha;
    std::shared_ptr<const List> list;
    std::map<std::wstring, Known> known;       // what files that were read are, by name (lower case)
    std::map<std::wstring, Pending> pending;   // to be looked at, by name as Windows has it
    std::set<std::wstring> atStart;            // the candidates that were there before the watch could tell
    std::set<std::wstring> names;              // the candidates of the last walk (a check every 30 s: what's new)
    std::vector<Found> found;
    std::map<uint64_t, std::pair<std::wstring, Sha>> ran;  // modules whose file was read: base -> file, hash
    std::map<std::wstring, Sha> coreSha;       // what the modules that are never moved are (a loaded file doesn't change)
    bool savedRead = false, saidRoot = false, saidDeep = false;
    bool sure = true;                          // the last look at the modules saw every one of them
    unsigned listNo = 0;                       // goes up with every list taken into use
    std::string listSha;                       // the list in use
    std::map<std::wstring, unsigned> landed;   // files seen landing (lower case): with which list in use
    std::set<uint64_t> stopped;                // modules the menu was told to stop
    std::set<Sha> ranEver;                     // bad files seen loaded in this game
    std::set<Sha> spared;                      // on the list, and never moved: said once
    std::set<std::string> untold;              // found in this game and not in a record that could be written
};
Worker W;

std::wstring inQ(const std::string& id, const wchar_t* ext) { return std::wstring(kQuarantine) + L"\\" + util::toWide(id) + ext; }
const wchar_t kAside[] = L".quarantined";  // nothing loads or starts a file of this name

void publish() {
    auto s = std::make_shared<Status>();
    s->loaded = W.loaded;
    s->checks = W.checks;
    if (W.list) s->sequence = W.list->sequence, s->entries = W.list->files.size();
    if (W.seenSeq) {
        char b[32];
        snprintf(b, sizeof b, "%llu ", static_cast<unsigned long long>(W.seenSeq));
        s->seen = b + W.seenSha;
    }
    for (Found& f : W.found) {
        Sha sha{};
        wcrypto::unhex(f.sha, sha.data(), 32);
        // Only a list newer than the one that had it can take it off again.
        f.canPutBack = f.state == State::Moved && f.inQuarantine && W.o.on && W.list && W.list->sequence > f.sequence && !W.list->find(sha);
    }
    s->found = W.found;
    for (Found& f : s->found) {
        // A record is a file anyone can put there. What a file is, and why, is only ever said by the signed list.
        Sha sha{};
        wcrypto::unhex(f.sha, sha.data(), 32);
        const Entry* e = W.list ? W.list->find(sha) : nullptr;
        if (e) f.kind = e->kind, f.name = e->name, f.reason = e->reason;
        else if (!f.now) f.kind = Kind::Blocked, f.name.clear(), f.reason.clear(), f.listed = false;
    }
    std::lock_guard<std::mutex> lk(g_mx);
    g_status = std::move(s);
    g_list = W.o.on ? W.list : nullptr;
}

// ---- the records -----------------------------------------------------------------------------------------------------
bool writeRecord(const Found& f) {
    json::Value v = json::Value::object();
    v.set("kerosene_quarantine", json::Value::number(1));
    v.set("file", json::Value::string(f.file));
    v.set("sha256", json::Value::string(f.sha));
    v.set("size", json::Value::number(double(f.size)));
    v.set("kind", json::Value::string(f.kind == Kind::Malware ? "malware" : "blocked"));
    v.set("name", json::Value::string(f.name));
    v.set("reason", json::Value::string(f.reason));
    v.set("when", json::Value::string(f.when));
    v.set("state", json::Value::string(f.state == State::Moved ? "moved" : f.state == State::Stuck ? "not moved" : "ran"));
    v.set("ran", json::Value::string(f.ran == Ran::Yes ? "yes" : f.ran == Ran::No ? "no" : "unknown"));
    if (f.why != Why::None) v.set("why", json::Value::string(f.why == Why::InUse ? "in use" : f.why == Why::NoRights ? "no rights" : "no quarantine"));
    v.set("list", json::Value::number(double(f.sequence)));
    v.set("confirmed", json::Value::boolean(f.told));
    return ownFolder(kQuarantine) && writeAll(inQ(f.id, L".json"), json::write(v));
}
bool validId(const std::string& id) {
    return !id.empty() && id.size() < 80 && id.find_first_not_of("0123456789abcdef-") == std::string::npos;
}
void readRecords() {
    W.found.clear();
    if (nodeAt(kQuarantine) != Node::Dir) return;
    for (const std::wstring& n : recordNames()) {
        Found f;
        f.id = util::toUtf8(n.substr(0, n.size() - 5));
        std::string text, err;
        json::Value v;
        if (!validId(f.id) || !readAll(inQ(f.id, L".json"), &text, 64u << 10) || !json::parse(text, &v, &err) || v.n("kerosene_quarantine") != 1) continue;
        Sha sha;
        f.file = v.s("file");
        f.sha = v.s("sha256");
        if (!wcrypto::unhex(f.sha, sha.data(), 32) || !safeRel(util::toWide(f.file))) continue;
        f.size = uint64_t(std::clamp(v.n("size"), 0.0, 9e15));
        f.sequence = uint64_t(std::clamp(v.n("list"), 0.0, 9e15));
        f.kind = v.s("kind") == "malware" ? Kind::Malware : Kind::Blocked;
        f.name = showable(v.s("name"), 64);
        f.reason = showable(v.s("reason"), 200);
        f.when = showable(v.s("when"), 20);
        f.inQuarantine = nodeAt(inQ(f.id, kAside)) == Node::File;
        const std::string state = v.s("state"), ran = v.s("ran"), why = v.s("why");
        f.state = f.inQuarantine || state == "moved" ? State::Moved : state == "ran" ? State::RanOnly : State::Stuck;
        f.ran = ran == "yes" ? Ran::Yes : ran == "no" ? Ran::No : Ran::Unknown;
        if (f.state == State::Stuck) f.why = why == "in use" ? Why::InUse : why == "no quarantine" ? Why::NoQuarantine : Why::NoRights;
        f.told = v.flag("confirmed");
        W.found.push_back(std::move(f));
    }
    std::sort(W.found.begin(), W.found.end(), [](const Found& a, const Found& b) { return a.when != b.when ? a.when > b.when : a.id < b.id; });
}
std::string newId(const Sha& sha, const std::wstring& rel) {
    uint32_t h = 2166136261u;
    for (wchar_t c : lowered(rel)) h = (h ^ uint32_t(c)) * 16777619u;
    char b[16];
    snprintf(b, sizeof b, "-%08x", h);
    const std::string base = hexOf(sha).substr(0, 16) + b;
    for (int n = 1;; ++n) {
        const std::string id = n == 1 ? base : base + "-" + std::to_string(n);
        bool used = nodeAt(inQ(id, L".json")) != Node::None || nodeAt(inQ(id, kAside)) != Node::None;
        for (const Found& f : W.found) used = used || f.id == id;
        if (!used) return id;
    }
}

// ---- the saved list --------------------------------------------------------------------------------------------------
// One file, so that it's never half of one list and half of another: the signature, the ETag, then the list as it came.
const wchar_t kListDir[] = L"Kerosene\\blocklist";
const wchar_t kListFile[] = L"Kerosene\\blocklist\\blocklist.signed";

std::string shaText(const std::string& text) {
    uint8_t h[32];
    wcrypto::sha256(text.data(), text.size(), h);
    return wcrypto::hex(h, 32);
}
void readSaved() {
    std::string all;
    if (!readAll(kListFile, &all, kListMax + 1024)) {
        if (nodeAt(kListFile) != Node::None) say("blocklist: the saved list can't be read; kerosene.gg is asked for it again");
        return;
    }
    const size_t a = all.find('\n'), b = a == std::string::npos ? a : all.find('\n', a + 1);
    std::string err = "it isn't whole";
    List l;
    if (b != std::string::npos) {
        const std::string sig = all.substr(0, a), etag = all.substr(a + 1, b - a - 1), text = all.substr(b + 1);
        if (!workshop::signedBy(text, sig)) err = "its signature doesn't check out";
        else if (parse(text, &l, &err)) {
            if (l.sequence < W.seenSeq) err = "it's older than one already seen";
            else if (l.sequence == W.seenSeq && !W.seenSha.empty() && W.seenSha != shaText(text)) err = "it isn't the one seen with this number";
            else {
                W.seenSeq = l.sequence;
                W.seenSha = W.listSha = shaText(text);
                ++W.listNo;
                W.list = std::make_shared<List>(std::move(l));
                std::lock_guard<std::mutex> lk(g_mx);
                g_etag = etag;
                return;
            }
        }
    }
    say("blocklist: the saved list isn't used: " + err + ". kerosene.gg is asked for it again");
}
void takeArrived() {
    std::shared_ptr<NewList> n;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        n.swap(g_arrived);
    }
    if (!n || !W.o.on) return;
    const std::string sha = shaText(n->text);
    const uint64_t seq = n->list.sequence;
    // The one in use counts too: it isn't in seenSeq while it couldn't be saved.
    const uint64_t newest = std::max(W.seenSeq, W.list ? W.list->sequence : 0);
    if (seq < newest || (seq == W.seenSeq && !W.seenSha.empty() && sha != W.seenSha) || (W.list && seq == W.list->sequence && sha != W.listSha)) {
        say(seq < newest ? "blocklist: the server's list is older than one already seen: refused" : "blocklist: another list with the number of one already seen: refused");
        return;
    }
    const bool same = W.list && W.list->sequence == seq;
    W.list = std::make_shared<List>(std::move(n->list));
    W.listSha = sha;
    if (!same) ++W.listNo;
    const bool saved = ownFolder(kListDir) && writeAll(kListFile, n->sig + "\n" + n->etag + "\n" + n->text);
    if (saved) {  // only then is it the newest one seen: the last one saved has to stay good for a start without internet
        W.seenSeq = seq;
        W.seenSha = sha;
    }
    {
        std::lock_guard<std::mutex> lk(g_mx);
        g_etag = saved ? n->etag : "";
    }
    if (same) return;
    say("blocklist: list " + std::to_string(seq) + " with " + std::to_string(W.list->files.size()) + " file(s)" + (saved ? "" : "; it couldn't be saved, so the next start asks for it again"));
    W.known.clear();  // files that weren't read for their size may have to be now
    W.full = true;
}

// ---- what runs -------------------------------------------------------------------------------------------------------
// The modules with this hash, and every bad one among those loaded. Each file behind a module is read once.
struct Loaded { uint64_t base; std::wstring file; Sha sha; };
std::vector<uint64_t> modulesOf(const Sha* sha, std::vector<Loaded>* bad = nullptr) {
    std::vector<uint64_t> out;
    std::set<uint64_t> there;
    W.sure = true;
    for (const Module& m : modules(&W.sure)) {
        there.insert(m.base);
        auto it = W.ran.find(m.base);
        if (it == W.ran.end() || it->second.first != m.file) {
            Sha is;
            if (!W.list || (!W.list->allSized && !fromPlugins(m.file))) continue;
            if (const Disk d = hashBehind(m.file, W.list.get(), &is); d != Disk::Ok) {  // Changed: not a size of the list's
                if (d != Disk::Changed && fromPlugins(m.file)) W.sure = false;
                continue;
            }
            it = W.ran.insert_or_assign(m.base, std::make_pair(m.file, is)).first;
        }
        if (sha && it->second.second == *sha) out.push_back(m.base);
        if (bad && W.list->find(it->second.second)) bad->push_back({m.base, m.file, it->second.second});
    }
    for (auto it = W.ran.begin(); it != W.ran.end();) it = there.count(it->first) ? std::next(it) : W.ran.erase(it);
    for (auto it = W.stopped.begin(); it != W.stopped.end();) it = there.count(*it) || !W.sure ? std::next(it) : W.stopped.erase(it);
    return out;
}
// Kerosene, ViceHook or its loader, by what is loaded. Null: none of them. name: the file's.
const char* neverMoved(const Sha& sha, const std::wstring& name) {
    for (const void* at : W.o.core) {
        Sha is;
        const std::wstring file = fileBehind(at);
        const auto had = W.coreSha.find(file);
        if (had != W.coreSha.end()) is = had->second;
        if (had != W.coreSha.end() || (!file.empty() && hashBehind(file, nullptr, &is) == Disk::Ok)) {
            W.coreSha[file] = is;
            if (is == sha) return "Kerosene or ViceHook itself";
            continue;
        }
        // What is loaded can't be read, so nobody can tell whether this is it: then its name has to do. Better one bad file
        // that stays (it's in the log) than no Kerosene.
        const std::wstring own = moduleName(at);
        if (own.empty() || lowered(own) == lowered(name)) return "perhaps Kerosene or ViceHook itself (what is loaded can't be read)";
    }
    for (uint64_t base : modulesOf(&sha))
        if (const auto it = W.ran.find(base); it != W.ran.end() && loaderAt(it->second.first)) return "ViceHook's loader";
    return nullptr;
}

Found* foundAs(const std::string& sha, const std::wstring& rel, bool open) {
    const std::wstring l = lowered(rel);
    for (Found& f : W.found)
        if (f.sha == sha && lowered(util::toWide(f.file)) == l && (!open || f.state != State::Moved)) return &f;
    return nullptr;
}
void save(Found& f) {
    if (writeRecord(f)) W.untold.erase(f.id);
    else W.untold.insert(f.id);
}
void running(std::vector<uint64_t> mods, const std::string& file) {
    mods.erase(std::remove_if(mods.begin(), mods.end(), [](uint64_t m) { return !W.stopped.insert(m).second; }), mods.end());
    if (mods.empty()) return;
    Event e;
    e.what = Event::Running;
    e.modules = mods;
    e.text = file;
    tell(std::move(e));
}

// One at a time: for a moment two copies of Kerosene can be at work on one folder (a reload, a second copy in the game).
struct Turn {
#ifdef _WIN32
    HANDLE m = CreateMutexW(nullptr, FALSE, L"Local\\Kerosene.blocklist");
    bool mine = false;
    Turn() {
        for (int i = 0; m && !mine && i < 100 && !g_abort.load(); ++i) {
            const DWORD r = WaitForSingleObject(m, 50);
            mine = r == WAIT_OBJECT_0 || r == WAIT_ABANDONED;
        }
    }
    ~Turn() {
        if (mine) ReleaseMutex(m);
        if (m) CloseHandle(m);
    }
    bool ok() const { return mine || !m; }
#else
    bool ok() const { return true; }
#endif
};
bool over() { return g_abort.load() || instance::otherCopyOwns(); }

// A file of the list, found at rel.
void act(const std::wstring& rel, const Sha& sha, uint64_t size, bool landed) {
    const Entry* e = W.list->find(sha);
    const std::string file = util::toUtf8(rel), hex = hexOf(sha);
    if (W.spared.count(sha)) return;
    const Turn turn;
    if (!turn.ok()) return void(W.pending[rel].due = ticks() + kBusyMs);
    if (surelyGone(rel)) return running(modulesOf(&sha), file);  // the other one moved it meanwhile
    if (const char* what = neverMoved(sha, nameOf(rel))) {
        W.spared.insert(sha);
        say("blocklist: " + showable(file, 200) + " is on the list of bad files, but it is " + what + " as this game runs it: NOT moved. If you didn't get Kerosene and "
            "ViceHook from kerosene.gg, install both again from there (SHA-256 " + hex + ")");
        return;
    }
    const std::vector<uint64_t> mods = modulesOf(&sha);
    if (!mods.empty()) W.ranEver.insert(sha);
    // "Not run" is only said of a file that was seen landing and isn't loaded. Whoever put it there can have started an .exe.
    const Ran ran = W.ranEver.count(sha) ? Ran::Yes : landed && W.sure && W.watching && !W.o.poll && !isExe(rel) ? Ran::No : Ran::Unknown;
    Found* was = foundAs(hex, rel, true);
    Found f;
    if (was) f = *was;
    const bool fresh = !was || was->state != State::Stuck;
    f.file = file;
    f.sha = hex;
    f.size = size;
    f.name = e->name;
    f.reason = e->reason;
    f.kind = e->kind;
    f.sequence = W.list->sequence;
    f.now = true;
    if (!was || f.ran != Ran::Yes) f.ran = ran;  // what ran once has run
    f.when = now();
    const bool folder = ownFolder(kQuarantine);
    if (f.id.empty()) f.id = newId(sha, rel);
    // The record first: whatever happens in between, a file in the quarantine always has one.
    f.state = State::Stuck;
    f.why = Why::None;
    const bool recorded = folder && ((!fresh && !W.untold.count(f.id)) || writeRecord(f));
    Disk d = recorded ? moveExact(rel, inQ(f.id, kAside), sha) : Disk::Failed;
    for (int i = 0; i < 8 && d == Disk::Busy && !g_abort.load(); ++i) {  // a virus scanner has a new file open for a moment
        pause(250);
        d = moveExact(rel, inQ(f.id, kAside), sha);
    }
    if (d == Disk::Gone || d == Disk::Changed || d == Disk::Outside || d == Disk::Stopped) {  // not the file it was: look again
        if (!was && recorded && nodeAt(inQ(f.id, kAside)) == Node::None) removeOwn(inQ(f.id, L".json"));
        if (d == Disk::Changed) W.pending[rel].due = ticks() + kSettleMs;
        if (d == Disk::Gone && !mods.empty()) running(mods, file);
        return;
    }
    if (d == Disk::Ok) {
        f.state = State::Moved;
        f.inQuarantine = true;
    } else {
        f.why = !recorded ? Why::NoQuarantine : d == Disk::Busy ? Why::InUse : Why::NoRights;
        Pending& p = W.pending[rel];
        p.due = ticks() + kStuckMs;
        p.stuck = true;
    }
    if (was && !fresh && f.state == State::Stuck && was->why == f.why && was->ran == f.ran) return;  // as before: said already
    if (fresh || f.state == State::Moved) f.told = false;
    say("blocklist: " + showable(file, 200) + " is a known bad file (" + (f.kind == Kind::Malware ? "malware" : "blocked") + ", SHA-256 " + hex + "): " +
        (d == Disk::Ok ? "moved to Kerosene\\quarantine\\" + f.id + ".quarantined" : std::string("it can't be moved (") +
         (f.why == Why::NoQuarantine ? "Kerosene\\quarantine can't be written to)" : f.why == Why::InUse ? "another program has it open)" : "Windows doesn't allow it)")) +
        (f.ran == Ran::Yes ? ". It already ran in this game" : f.ran == Ran::No ? ". It wasn't loaded" : ". Whether it ran before isn't known"));
    if (was) *was = f;
    else W.found.insert(W.found.begin(), f);
    save(was ? *was : W.found.front());
    publish();
    running(mods, file);
    if (d == Disk::Ok) {
        Event w;
        w.what = Event::WorkshopFile;
        w.text = file;
        w.gone = true;
        tell(std::move(w));
    }
    if (fresh || d == Disk::Ok) {
        Event n;
        n.what = Event::NewFind;
        n.text = f.id;
        tell(std::move(n));
    }
}

// Files that couldn't be moved: the player was told to delete them. What is gone, or another file now (at other), is said to be.
void settle(const std::wstring* other = nullptr) {
    bool any = false;
    for (size_t i = 0; i < W.found.size();) {
        Found& f = W.found[i];
        const std::wstring rel = util::toWide(f.file);
        Sha sha;
        if (f.state != State::Stuck || !safeRel(rel) || !wcrypto::unhex(f.sha, sha.data(), 32)) {
            ++i;
            continue;
        }
        if (W.list && !W.list->find(sha)) {  // taken off the list, and never moved: nothing is left to say
            removeOwn(inQ(f.id, L".json"));
            W.found.erase(W.found.begin() + long(i));
            any = true;
            continue;
        }
        ++i;
        if (!(other && lowered(*other) == lowered(rel)) && !surelyGone(rel)) continue;
        say("blocklist: " + showable(f.file, 200) + " isn't in the mods folder any more");
        f.state = State::RanOnly;
        f.why = Why::None;
        if (f.ran == Ran::No) f.told = true;
        save(f);
        any = true;
    }
    if (any) publish();
}

// Looks at one file. quietly: as part of a check of everything.
void check(const std::wstring& rel, bool quietly) {
    const auto at = W.pending.find(rel);
    const Pending was = at == W.pending.end() ? Pending{} : at->second;
    if (at != W.pending.end()) W.pending.erase(at);
    if (!W.list || W.list->files.empty()) return;
    const std::wstring key = lowered(rel);
    const auto k = W.known.find(key);
    Stamp s;
    Sha sha;
    bool read = false;
    const uint64_t t = ticks();
    const Disk d = look(rel, *W.list, k == W.known.end() || was.stuck ? nullptr : &k->second.stamp, was.since && t - was.since > kBusyLongMs, quietly, &s, &sha, &read);
    if (d == Disk::Busy || d == Disk::Denied) {
        Pending& p = W.pending[rel];
        p.since = was.since ? was.since : t;
        p.due = t + (t - p.since > 2 * kBusyLongMs ? kStuckMs : kBusyMs);
        p.stuck = was.stuck;
        return;
    }
    if (d == Disk::Failed) {  // it couldn't be read: later again
        Pending& p = W.pending[rel];
        p.since = was.since ? was.since : t;
        p.due = t + kStuckMs;
        p.stuck = was.stuck;
        return;
    }
    if (d != Disk::Ok) return;
    if (read) {
        W.known[key] = {s, sha};
    } else if (k != W.known.end() && k->second.stamp == s) {
        sha = k->second.sha;
    } else {  // no file of the list has its size
        W.known.erase(key);
        return settle(&rel);
    }
    if (!W.list->find(sha)) return settle(&rel);
    W.known.erase(key);
    const auto l = W.landed.find(key);  // seen landing, when this list was already in use: then it can't have run unnoticed
    act(rel, sha, s.size, l != W.landed.end() && l->second == W.listNo && !W.atStart.count(key));
}
// Everything once: at the start, with a new list, and when Windows lost count of the changes.
void checkAll() {
    std::vector<std::wstring> files;
    const bool whole = walk(L"", [&](const std::wstring& rel) { files.push_back(rel); });
    if (g_abort.load()) return;
    if (!whole && !W.saidDeep) say("blocklist: the mods folder has too many files, or folders more than " + std::to_string(kDepthMax) + " deep: not everything was looked at");
    W.saidDeep = W.saidDeep || !whole;
    if (!W.walked) {
        W.walked = true;
        for (const std::wstring& f : files) W.atStart.insert(lowered(f));
    }
    W.names.clear();
    for (const std::wstring& f : files) W.names.insert(lowered(f));
    W.full = false;
    settle();
    if (!W.list || W.list->files.empty()) return;
    // What is loaded first: then a file found below is known to have run.
    std::vector<Loaded> bad;  // as of now: one may be unloaded while the files are looked at
    modulesOf(nullptr, &bad);
    for (const Loaded& b : bad) W.ranEver.insert(b.sha);
    for (const std::wstring& f : files) {
        if (over()) return void(W.full = true);
        check(f, true);
    }
    // One that ran and isn't there any more (it was deleted, or changed into another file): said too.
    for (const Loaded& b : bad) {
        const Sha& sha = b.sha;
        const std::string hex = hexOf(sha);
        const bool outside = !fromPlugins(b.file);
        const Entry* e = W.list->find(sha);
        if (!e || W.spared.count(sha) || neverMoved(sha, nameOf(b.file))) continue;
        bool known = false;
        for (const Found& f : W.found) known = known || (f.now && f.sha == hex && (f.ran == Ran::Yes || f.state == State::Stuck));
        if (known) {
            running({b.base}, util::toUtf8(nameOf(b.file)));
            continue;
        }
        Found f;
        f.file = util::toUtf8(nameOf(b.file));
        f.now = true;
        for (const auto& p : W.pending)  // there, and nobody can read it: locked. It's tried again until it can be
            if (!outside && lowered(nameOf(p.first)) == lowered(nameOf(b.file))) f.file = util::toUtf8(p.first), f.state = State::Stuck, f.why = Why::InUse;
        f.sha = hex;
        f.size = e->size;
        f.name = e->name;
        f.reason = e->reason;
        f.kind = e->kind;
        f.sequence = W.list->sequence;
        if (f.why == Why::None) f.state = State::RanOnly;
        f.ran = Ran::Yes;
        f.when = now();
        // One that runs at every start has one record, not one for each.
        for (size_t i = 0; i < W.found.size(); ++i)
            if (!W.found[i].now && W.found[i].sha == hex && W.found[i].file == f.file && W.found[i].state != State::Moved) {
                f.id = W.found[i].id;
                f.told = W.found[i].told;
                W.found.erase(W.found.begin() + long(i));
                break;
            }
        if (f.id.empty()) f.id = newId(sha, nameOf(b.file));
        say("blocklist: " + showable(f.file, 200) + " runs in this game and is a known bad file (SHA-256 " + hex + "), but " +
            (f.state == State::Stuck ? "another program has it locked: it's tried again" : outside ? "it isn't in the mods folder: Kerosene doesn't touch it there" : "it isn't in the mods folder any more"));
        W.found.insert(W.found.begin(), f);
        save(W.found.front());
        publish();
        running(modulesOf(&sha), f.file);
        Event n;
        n.what = Event::NewFind;
        n.text = f.id;
        tell(std::move(n));
    }
}
// A check every 30 s, where Windows can't be relied on to say what changed: only names and sizes, and what's new is read.
void checkChanges() {
    std::set<std::wstring> names;
    std::vector<std::wstring> files;
    walk(L"", [&](const std::wstring& rel) { files.push_back(rel), names.insert(lowered(rel)); });
    if (g_abort.load()) return;
    W.names.swap(names);
    settle();
    for (const std::wstring& f : files) {
        if (over()) return;
        if (!W.pending.count(f)) check(f, true);  // known files are told by their stamp, without reading them
    }
}
void changed(const std::wstring& rel, bool gone, bool maybeFolder) {
    if (gone) {
        W.pending.erase(rel);
        W.known.erase(lowered(rel));
        W.landed.erase(lowered(rel));
        return settle();
    }
    auto wait = [](const std::wstring& r) {
        Pending& p = W.pending[r];
        p.due = ticks() + kSettleMs;  // since stays: a file written to for very long is read all the same
        p.stuck = false;
        if (W.list) W.landed[lowered(r)] = W.listNo;
    };
    // Its short name says more only when the long one has letters that Windows writes as others there.
    const bool plain = std::all_of(rel.begin(), rel.end(), [](wchar_t c) { return c < 128; });
    if (candidate(rel) || (!plain && candidate(shortName(rel)))) wait(rel);
    // A whole folder that's moved in is one message, for the folder.
    if (maybeFolder && nodeAt(rel) == Node::Dir) walk(rel, wait);
}
void checkDue(bool all) {
    std::vector<std::wstring> due;
    const uint64_t t = ticks();
    for (const auto& p : W.pending)
        if (all || p.second.due <= t) due.push_back(p.first);
    for (const std::wstring& r : due) {
        if (over()) return;
        check(r, false);
    }
}

// ---- what the player asked for ----------------------------------------------------------------------------------------
void putBackNow(const std::string& id) {
    Event e;
    e.what = Event::PutBackDone;
    e.result = PutBack::Failed;
    publish();  // canPutBack as of now
    for (size_t i = 0; i < W.found.size(); ++i) {
        Found& f = W.found[i];
        if (f.id != id) continue;
        e.text = f.file;
        const std::wstring rel = util::toWide(f.file);
        Sha sha;
        if (!f.canPutBack || !safeRel(rel) || !wcrypto::unhex(f.sha, sha.data(), 32)) break;
        const size_t cut = rel.find_last_of(L'\\');
        if (cut != std::wstring::npos && !ownFolder(rel.substr(0, cut))) break;
        const Disk d = moveExact(inQ(id, kAside), rel, sha);
        e.result = d == Disk::Ok ? PutBack::Done : d == Disk::Exists ? PutBack::Exists : PutBack::Failed;
        say("blocklist: " + showable(f.file, 200) + (d == Disk::Ok ? " was put back" : d == Disk::Exists ? " wasn't put back: there is a file of that name" : " couldn't be put back"));
        if (d != Disk::Ok) break;
        removeOwn(inQ(id, L".json"));
        Event w;
        w.what = Event::WorkshopFile;
        w.text = f.file;
        tell(std::move(w));
        W.found.erase(W.found.begin() + long(i));
        publish();
        break;
    }
    tell(std::move(e));
}
void commands() {
    for (;;) {
        Command c;
        {
            std::lock_guard<std::mutex> lk(g_mx);
            if (g_commands.empty()) return;
            c = std::move(g_commands.front());
            g_commands.pop_front();
        }
        if (c.what == Command::PutBackIt) {
            for (const std::string& id : c.ids) putBackNow(id);
            continue;
        }
        for (Found& f : W.found)
            if (std::find(c.ids.begin(), c.ids.end(), f.id) != c.ids.end()) {
                f.told = true;
                save(f);
            }
        publish();
    }
}
void begin(const Options& o) {
    const bool on = o.on, first = !W.loaded;
    if (first) {
        // settings.ini: a number that can't be one would refuse every list for good. The website numbers its lists by their time.
        const size_t sp = std::min(o.seen.find(' '), o.seen.size());
        const std::string no = o.seen.substr(0, sp);
        const time_t t = time(nullptr);
        if (!no.empty() && no.size() < 16 && no.find_first_not_of("0123456789") == std::string::npos && (t <= 0 || strtoull(no.c_str(), nullptr, 10) < uint64_t(t) + 7 * 86400)) {
            W.seenSeq = strtoull(no.c_str(), nullptr, 10);
            W.seenSha = util::trim(o.seen.substr(sp));
        }
    }
    W.o = o;
    if (!W.rooted) W.rooted = openRoot(o.mods);
    if (!W.rooted) return;
    if (first) readRecords();
    if (on && !W.list && !W.savedRead) {  // once: without a ViceHook that says when it unloads, a worker begins every 30 s
        W.savedRead = true;
        readSaved();
        W.full = true;
    }
    if (!on) W.list = nullptr, W.savedRead = false, W.known.clear();
    W.loaded = true;
    publish();
}

#ifdef _WIN32
// =======================================================================================================================
//  the folder watch, and the threads
// =======================================================================================================================
struct Watch {
    Handle dir, event;
    OVERLAPPED io{};
    std::vector<DWORD> buf = std::vector<DWORD>(16384);  // 64 KB: the most a network folder gives at once
    bool armed = false;
    bool arm() {
        io = OVERLAPPED{};
        io.hEvent = event.h;
        return armed = ReadDirectoryChangesW(dir.h, buf.data(), DWORD(buf.size() * sizeof(DWORD)), TRUE,
                                             FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_CREATION,
                                             nullptr, &io, nullptr) != FALSE;
    }
    bool open() {
        close();
        dir.h = CreateFileW(g_root.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
        event.h = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (dir.ok() && event.ok() && arm()) return true;
        close();
        return false;
    }
    void close() {
        if (armed) {  // Windows writes into buf until this is through
            DWORD n;
            CancelIoEx(dir.h, &io);
            GetOverlappedResult(dir.h, &io, &n, TRUE);
            armed = false;
        }
        dir.close();
        event.close();
    }
    // What changed. False: it doesn't work any more.
    bool read() {
        DWORD n = 0;
        if (!GetOverlappedResult(dir.h, &io, &n, FALSE)) {
            const DWORD e = GetLastError();
            if (e == ERROR_IO_INCOMPLETE) return true;
            armed = false;
            if (e != ERROR_NOTIFY_ENUM_DIR) return false;
            n = 0;
        }
        armed = false;
        ResetEvent(event.h);
        std::vector<DWORD> got(buf.begin(), buf.begin() + (n + 3) / 4);
        if (!arm()) return false;
        if (!n) W.full = true;  // more than the buffer holds: look at everything
        for (size_t at = 0; n;) {
            const auto* i = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(reinterpret_cast<const uint8_t*>(got.data()) + at);
            const std::wstring rel(i->FileName, i->FileNameLength / sizeof(wchar_t));
            changed(rel, i->Action == FILE_ACTION_REMOVED || i->Action == FILE_ACTION_RENAMED_OLD_NAME, i->Action == FILE_ACTION_ADDED || i->Action == FILE_ACTION_RENAMED_NEW_NAME);
            if (!i->NextEntryOffset) break;
            at += i->NextEntryOffset;
        }
        return true;
    }
    ~Watch() { close(); }
};

HANDLE g_wake = nullptr;           // for the worker. Made once, closed with Kerosene's own process
std::atomic<bool> g_up{false};     // the worker runs
HANDLE g_thread = nullptr;         // UI fiber only

void work(const Options& o) {
    begin(o);
    if (!W.rooted) {  // what was asked can't be done: nobody waits for it, and the next try is in 30 s
        {
            std::lock_guard<std::mutex> lk(g_mx);
            g_arrived = nullptr;
            g_commands.clear();
        }
        if (!W.saidRoot) say("blocklist: the mods folder can't be opened: nothing is checked");
        W.saidRoot = true;
        return;
    }
    Watch watch;
    bool poll = o.poll || remoteRoot();
    W.o.poll = poll;
    W.watching = o.on && o.stay && watch.open();  // before the first check, so nothing falls in between
    if (o.on && o.stay && !W.watching) {
        poll = true;
        say("blocklist: Windows can't watch the mods folder (error " + std::to_string(GetLastError()) + "): it's looked through every 30 seconds");
    }
    if (o.on && o.stay) W.full = true;  // whatever happened while nobody watched
    if (o.on && !o.stay && !W.full) checkChanges();
    uint64_t nextPoll = ticks() + kPollMs;
    for (;;) {
        takeArrived();
        commands();
        if (o.on && W.full) {
            checkAll();
            if (!W.full) ++W.checks;
            publish();
        }
        checkDue(g_quit.load());  // on the way out: also what only just landed, or the reload would load it
        if (g_quit.load() || g_abort.load() || instance::otherCopyOwns()) break;
        if (!o.on || !o.stay) {
            std::lock_guard<std::mutex> lk(g_mx);
            if (g_commands.empty() && !g_arrived) break;
            continue;
        }
        uint64_t t = ticks();
        if (poll && t >= nextPoll) {
            checkChanges();
            t = ticks();
            nextPoll = t + kPollMs;
        }
        uint64_t until = t + 2000;  // another copy of Kerosene may have taken over
        if (poll) until = std::min(until, nextPoll);
        for (const auto& p : W.pending) until = std::min(until, p.second.due);
        const HANDLE on[2] = {g_wake, watch.event.h};
        const DWORD r = WaitForMultipleObjects(W.watching ? 2 : 1, on, FALSE, DWORD(until > t ? until - t : 1));
        if (W.watching && WaitForSingleObject(watch.event.h, 0) == WAIT_OBJECT_0 && !watch.read()) {
            say("blocklist: Windows stopped watching the mods folder: it's looked through every 30 seconds");
            watch.close();
            W.watching = false;
            poll = true;
            W.full = true;
        }
        if (r == WAIT_FAILED) Sleep(200);
    }
    W.watching = false;
}
template <class Fn> void guarded(Fn fn) {
    try {
        fn();
    } catch (...) {  // no memory left: this check is lost, the game isn't
    }
}
DWORD WINAPI workerMain(void* self) {
    guarded([] {
        Options o;
        {
            std::lock_guard<std::mutex> lk(g_mx);
            o = W.o;
        }
        work(o);
    });
    g_up = false;
    FreeLibraryAndExitThread(static_cast<HMODULE>(self), 0);
}
#endif

// ---- asking kerosene.gg ------------------------------------------------------------------------------------------------
net::Stop g_askStop;
std::atomic<bool> g_askShort{false}, g_askEnded{false};  // ended: by Kerosene, which isn't worth a line
#ifdef _WIN32
HANDLE g_askThread = nullptr;  // UI fiber only
#endif
void fetchNow() {
    std::string etag, why;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        etag = g_list ? g_etag : "";  // no list, or one that isn't good: the whole of it
    }
    const uint64_t t0 = ticks();
    auto left = [&] { return std::max(1000, int(kFetchMs) - int(ticks() - t0)); };
    net::Request r;
    r.host = L"kerosene.gg";
    r.path = L"/workshop/v1/blocklist.json";
    r.etag = etag;
    r.maxBytes = kListMax;
    r.accept = "application/json";
    r.purpose = "block list";
    r.readTimeoutMs = g_askShort ? 1500 : 10000;
    r.totalMs = left();
    r.stop = &g_askStop;
    r.plain = true;
    net::Answer a, s;
    auto n = std::make_shared<NewList>();
    bool got = false;
    if (!net::fetch(r, &a)) why = a.error;
    else if (a.status == 304 || a.status == 404) {}  // nothing new; there's no list yet
    else if (a.status != 200) why = "the server answered " + std::to_string(a.status);
    else {
        net::Request q = r;
        q.path += L".sig";
        q.etag.clear();
        q.maxBytes = 1024;
        q.totalMs = left();
        std::string err;
        if (!net::fetch(q, &s)) why = s.error;
        else if (s.status != 200) why = "its signature: the server answered " + std::to_string(s.status);
        else if (!workshop::signedBy(a.body, s.body)) why = "what came isn't signed by kerosene.gg";
        else if (!parse(a.body, &n->list, &err)) why = "the list was refused: " + err;
        else {
            got = true;
            n->text = std::move(a.body);
            n->sig = util::trim(s.body);
            for (char c : a.etag)
                if (c > 32 && c < 127 && n->etag.size() < 200) n->etag += c;
        }
    }
    std::lock_guard<std::mutex> lk(g_mx);
    if (got) g_arrived = n;
    g_asked = why.empty() ? Asked::Answered : Asked::Failed;
    if (g_askEnded.load()) return;
    if (why != g_askSaid && !why.empty()) {
        Event e;
        e.text = "blocklist: no list from kerosene.gg this time (" + why + "); the saved one stays in use";
        g_events.push_back(std::move(e));
    }
    g_askSaid = why;
}
#ifdef _WIN32
DWORD WINAPI askMain(void* self) {
    guarded([] { fetchNow(); });
    {
        std::lock_guard<std::mutex> lk(g_mx);
        if (g_asked == Asked::Now) g_asked = Asked::Failed;
    }
    if (g_wake) SetEvent(g_wake);
    FreeLibraryAndExitThread(static_cast<HMODULE>(self), 0);
}
// A thread with its own reference to this module, which it gives back when it ends.
HANDLE threadOf(LPTHREAD_START_ROUTINE main) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(main), &self)) return nullptr;
    const HANDLE t = CreateThread(nullptr, 256 * 1024, main, self, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (t) SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
    else FreeLibrary(self);
    return t;
}
void drop(HANDLE* t) {
    if (*t) CloseHandle(*t);
    *t = nullptr;
}
#endif
}  // namespace

// =======================================================================================================================
//  for the menu
// =======================================================================================================================
#ifdef _WIN32
bool running() { return g_up.load(); }
bool start(const Options& o) {
    if (g_up.load()) return false;
    if (!g_wake) g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_wake) return false;
    drop(&g_thread);
    g_quit = false;
    g_abort = false;
    {
        std::lock_guard<std::mutex> lk(g_mx);  // no worker: W is ours
        W.o = o;
    }
    g_up = true;
    g_thread = threadOf(&workerMain);
    if (!g_thread) g_up = false;
    return g_thread != nullptr;
}
void release() {  // no thread of ours is left
    drop(&g_thread);
    drop(&g_askThread);
    drop(&g_wake);
}
void stop(bool wait, unsigned ms) {
    if (!g_wake) return;  // never started
    g_quit = true;
    g_askEnded = true;
    g_askStop.now();
    SetEvent(g_wake);
    if (!wait) {
        // Nobody waits for it: a check of hundreds of MB needn't be finished either.
        g_abort = true;
        return;
    }
    const ULONGLONG end = GetTickCount64() + ms;
    auto left = [&] { const ULONGLONG t = GetTickCount64(); return DWORD(t < end ? end - t : 0); };
    if (g_thread && WaitForSingleObject(g_thread, left() > 200 ? left() - 200 : 0) != WAIT_OBJECT_0) {
        g_abort = true;
        WaitForSingleObject(g_thread, left());
    }
    // One that isn't through yet has its own reference to this module: it ends by itself, and the module with it.
    const bool gone = (!g_thread || WaitForSingleObject(g_thread, 0) == WAIT_OBJECT_0) & (!g_askThread || WaitForSingleObject(g_askThread, left()) == WAIT_OBJECT_0);
    if (gone) release();
}
bool ask(bool wine) {
    if (g_askThread) {  // the last one may still be on its way out
        if (WaitForSingleObject(g_askThread, 0) != WAIT_OBJECT_0) return false;
        drop(&g_askThread);
    }
    g_askShort = wine;
    g_askEnded = false;
    {
        std::lock_guard<std::mutex> lk(g_askStop.m);
        g_askStop.stopped = false;
    }
    {
        std::lock_guard<std::mutex> lk(g_mx);
        g_asked = Asked::Now;
    }
    if ((g_askThread = threadOf(&askMain)) != nullptr) return true;
    std::lock_guard<std::mutex> lk(g_mx);
    g_asked = Asked::Failed;
    return false;
}
#else
bool g_simUp = false;
void release() {}
bool running() { return g_simUp; }
bool start(const Options& o) { g_quit = g_abort = false; begin(o); return g_simUp = true; }
void stop(bool, unsigned) { g_simUp = false; W.pending.clear(); }
bool ask(bool) { fetchNow(); return true; }
void simStep() {
    if (!g_simUp) return;
    static uint64_t next = 0;
    takeArrived();
    commands();
    if (!W.o.on) return void(g_simUp = false);
    W.watching = true;  // stands in for Windows: each round looks for changes
    if (W.full) checkAll(), publish();
    else if (ticks() >= next || ticks() + 2000 < next) { next = ticks() + 1000; checkChanges(); }
    checkDue(false);
}
#endif
Asked asked() {
    std::lock_guard<std::mutex> lk(g_mx);
    return g_asked;
}
void post(Command c) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_commands.push_back(std::move(c));
}
void putBack(const std::string& id) {
    post({Command::PutBackIt, {id}});
#ifdef _WIN32
    if (g_wake) SetEvent(g_wake);
#endif
}
void confirm(const std::vector<std::string>& ids) {
    post({Command::Confirm, ids});
#ifdef _WIN32
    if (g_wake) SetEvent(g_wake);
#endif
}
std::shared_ptr<const Status> status() {
    std::lock_guard<std::mutex> lk(g_mx);
    return g_status;
}
bool take(Event* e) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (g_events.empty()) return false;
    *e = std::move(g_events.front());
    g_events.pop_front();
    return true;
}
bool blocked(const std::string& shaHex, std::string* reason) {
    Sha sha;
    std::shared_ptr<const List> l;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        l = g_list;
    }
    const Entry* e = l && wcrypto::unhex(util::lower(shaHex), sha.data(), 32) ? l->find(sha) : nullptr;
    if (e && reason) *reason = e->reason;
    return e != nullptr;
}
bool waiting() {  // commands or a list that a worker has to take (menu: a check every 30 s has none of its own)
    std::lock_guard<std::mutex> lk(g_mx);
    return !g_commands.empty() || g_arrived != nullptr;
}
}  // namespace blocklist
