// Kerosene - the list of known bad files (src/blocklist.cpp), on real folders, real threads and a broken server.
//
//   tests\blocklist\run-tests.cmd       builds this and runs every group, several at a time (about a minute)
//   blocklist_test.exe <group>          one group: list, net:<case>, files, watch, swap, poll, reload, measure
//
// The product's own sources are compiled in below. What the test needs to be different is put in front of them here, so the
// product has no switch for it: the connection goes to a server in this process, and the signing key is made here. Every "bad"
// file is a short harmless text that this test writes. Everything happens in %TEMP%\kerosene-blocklist-test.
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>

namespace {
int g_port = 0;
bool g_tls = false;
const wchar_t* g_name = L"127.0.0.1";
HINTERNET testConnect(HINTERNET s, LPCWSTR, INTERNET_PORT, DWORD) { return WinHttpConnect(s, g_name, INTERNET_PORT(g_port), 0); }
}  // namespace
#undef WINHTTP_FLAG_SECURE
#define WINHTTP_FLAG_SECURE (g_tls ? 0x00800000 : 0)
#define WinHttpConnect testConnect
#include "../../src/net.cpp"
#undef WinHttpConnect
#include "../../src/json.cpp"
#include "../../src/wcrypto.cpp"
#include <tlhelp32.h>
bool g_noWatch = false;  // as on a network drive that can't tell of changes
static BOOL testWatch(HANDLE h, LPVOID b, DWORD n, BOOL t, DWORD f, LPDWORD g, LPOVERLAPPED o, LPOVERLAPPED_COMPLETION_ROUTINE c) {
    return g_noWatch ? (SetLastError(ERROR_INVALID_FUNCTION), FALSE) : ReadDirectoryChangesW(h, b, n, t, f, g, o, c);
}
bool g_exfat = false, g_noName = false;  // a drive with exFAT; one that Windows has no name of its own for (some RAM disks)
static BOOL testInfo(HANDLE h, FILE_INFO_BY_HANDLE_CLASS c, LPVOID b, DWORD n) {
    return g_exfat && c == FileAttributeTagInfo ? (SetLastError(ERROR_INVALID_PARAMETER), FALSE) : GetFileInformationByHandleEx(h, c, b, n);
}
static DWORD testFinal(HANDLE h, LPWSTR b, DWORD n, DWORD f) {
    return g_noName && !(f & VOLUME_NAME_NT) ? (SetLastError(ERROR_PATH_NOT_FOUND), 0) : GetFinalPathNameByHandleW(h, b, n, f);
}
HMODULE g_leaves = nullptr;  // a plugin that unloads itself after the first look at what is loaded
int g_looks = 0;
static HANDLE testSnapshot(DWORD f, DWORD p) {
    if (g_leaves && ++g_looks == 2) FreeLibrary(g_leaves), g_leaves = nullptr;
    return CreateToolhelp32Snapshot(f, p);
}
#define ReadDirectoryChangesW testWatch
#define GetFileInformationByHandleEx testInfo
#define GetFinalPathNameByHandleW testFinal
#define CreateToolhelp32Snapshot testSnapshot
#include "../../src/blocklist.cpp"
#undef ReadDirectoryChangesW
#undef GetFileInformationByHandleEx
#undef GetFinalPathNameByHandleW
#undef CreateToolhelp32Snapshot

#include <cstdarg>
#include <thread>

// Linux: tests/blocklist/run-wine.sh runs the same program under Wine.
const bool g_wine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;

// ---- what the sources ask of the rest of Kerosene ------------------------------------------------------------------------
namespace util {
std::string fmt(const char* f, ...) {
    char b[2048];
    va_list ap;
    va_start(ap, f);
    vsnprintf(b, sizeof b, f, ap);
    va_end(ap);
    return b;
}
void log(const char*, ...) {}
std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::string toUtf8(const std::wstring& w) {
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
    return s;
}
std::wstring toWide(const std::string& s) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
    return w;
}
double now() { return double(GetTickCount64()) / 1000.0; }
}  // namespace util
namespace instance { std::atomic<bool> g_taken{false}; bool otherCopyOwns() { return g_taken; } }

// ---- a key of its own ----------------------------------------------------------------------------------------------------
namespace wcrypto {
std::string testSign(const std::string& msg, const char* seed, uint8_t pub[32]) {  // Ed25519, from the parts the check uses
    u8 d[64], r[64], h[64], sig[64];
    crypto_hash(d, reinterpret_cast<const u8*>(seed), u64(strlen(seed)));
    d[0] &= 248, d[31] &= 127, d[31] |= 64;
    gf p[4];
    scalarbase(p, d);
    pack(pub, p);
    std::vector<u8> m(d + 32, d + 64);
    m.insert(m.end(), msg.begin(), msg.end());
    crypto_hash(r, m.data(), m.size());
    reduce(r);
    scalarbase(p, r);
    pack(sig, p);
    m.assign(sig, sig + 32);
    m.insert(m.end(), pub, pub + 32);
    m.insert(m.end(), msg.begin(), msg.end());
    crypto_hash(h, m.data(), m.size());
    reduce(h);
    i64 x[64] = {};
    for (int i = 0; i < 32; ++i) x[i] = i64(u64(r[i]));
    for (int i = 0; i < 32; ++i) for (int j = 0; j < 32; ++j) x[i + j] += i64(h[i]) * i64(u64(d[j]));
    modL(sig + 32, x);
    return hex(sig, 64);
}
}  // namespace wcrypto
namespace {
const char kKey[] = "a key that only this test has", kOther[] = "somebody else's key";
std::string sign(const std::string& s, const char* key = kKey) { uint8_t pub[32]; return wcrypto::testSign(s, key, pub); }
}  // namespace
namespace workshop {
bool signedBy(const std::string& bytes, const std::string& sigHex) {
    uint8_t pub[32], sig[64];
    wcrypto::testSign("", kKey, pub);
    return wcrypto::unhex(util::trim(sigHex), sig, 64) && wcrypto::ed25519Verify(sig, reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), pub);
}
}  // namespace workshop

using namespace blocklist;

#ifdef BLOCKLIST_PLUGIN
// ==========================================================================================================================
//  the same code as a plugin: loaded and unloaded by the reload group
// ==========================================================================================================================
extern "C" __declspec(dllexport) void plugStart(const wchar_t* mods, int port) {
    g_port = port;
    Options o;
    o.mods = mods;
    o.stay = true;
    o.core = {reinterpret_cast<const void*>(&plugStart)};
    start(o);
    ask(g_wine);
}
extern "C" __declspec(dllexport) void plugStartQuiet(const wchar_t* mods, int) {  // without the request
    Options o;
    o.mods = mods;
    o.stay = true;
    start(o);
}
extern "C" __declspec(dllexport) void plugStop() { stop(true); }
extern "C" __declspec(dllexport) int plugFound() { return int(status()->found.size()); }
BOOL WINAPI DllMain(HINSTANCE, DWORD why, LPVOID reserved) {
    if (why == DLL_PROCESS_DETACH && !reserved) release();
    return TRUE;
}
#else
// ==========================================================================================================================
//  the test
// ==========================================================================================================================
namespace {
int g_ok = 0, g_bad = 0;
#define CHECK(x, ...) check2(bool(x), util::fmt(__VA_ARGS__))
void check2(bool ok, const std::string& what) {
    (ok ? g_ok : g_bad)++;
    if (!ok) printf("  FAILED: %s\n", what.c_str());
}
std::wstring g_dir, g_mods;  // the group's folder, and the mods folder in it; both end in a backslash
std::wstring lp(const std::wstring& p) { return longPath(p); }
void mk(const std::wstring& dir) {
    for (size_t at = 7; (at = dir.find(L'\\', at + 1)) != std::wstring::npos;) CreateDirectoryW(lp(dir.substr(0, at)).c_str(), nullptr);
}
bool put(const std::wstring& path, const std::string& text) {
    mk(path);
    Handle h(CreateFileW(lp(path).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr));
    DWORD n;
    return h.ok() && WriteFile(h.h, text.data(), DWORD(text.size()), &n, nullptr) && n == text.size();
}
std::string get(const std::wstring& path) {
    Handle h(CreateFileW(lp(path).c_str(), GENERIC_READ, 7, nullptr, OPEN_EXISTING, 0, nullptr));
    if (!h.ok()) return "(none)";
    LARGE_INTEGER z{};
    GetFileSizeEx(h.h, &z);
    std::string s(size_t(z.QuadPart), 0);
    DWORD n;
    ReadFile(h.h, s.data(), DWORD(s.size()), &n, nullptr);
    return s;
}
bool there(const std::wstring& path) { return GetFileAttributesW(lp(path).c_str()) != INVALID_FILE_ATTRIBUTES; }
int sh(const std::wstring& c) {  // mklink, icacls, rd: in the test's own folder only
    STARTUPINFOW si{sizeof si};
    si.dwFlags = STARTF_USESTDHANDLES;
    PROCESS_INFORMATION pi;
    std::wstring l = L"cmd.exe /d /c \"" + c + L"\"";
    if (!CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return -1;
    WaitForSingleObject(pi.hProcess, 60000);
    DWORD rc = 1;
    GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hProcess), CloseHandle(pi.hThread);
    return int(rc);
}
bool link(const std::wstring& at, const std::wstring& to) {
    if (!g_wine) return sh(L"mklink /J \"" + at + L"\" \"" + to + L"\"") == 0;
    // Linux: a symbolic link, made by Linux itself
    auto unixPath = reinterpret_cast<char*(CDECL*)(LPCWSTR)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "wine_get_unix_file_name")));
    if (!unixPath) return false;
    std::string dir = unixPath(at.substr(0, at.find_last_of(L'\\')).c_str()), name = util::toUtf8(at.substr(at.find_last_of(L'\\') + 1));
    std::string c = "start /wait /unix /bin/ln -s \"" + std::string(unixPath(to.c_str())) + "\" \"" + dir + "/" + name + "\"";
    sh(util::toWide(c));
    for (int i = 0; i < 100 && !there(at); ++i) Sleep(20);
    return there(at);
}
std::string bad(const std::string& n) { return "MZ harmless test file, on the list: " + n; }
std::string good(const std::string& n) { return "MZ harmless test file, fine: " + n; }
struct In { std::string text; const char* kind = "malware"; bool size = true; };
std::string listOf(uint64_t seq, const std::vector<In>& in, const std::string& extra = "") {
    std::string s = util::fmt("{\"kerosene_blocklist\":1,\"sequence\":%llu,\"generated\":%llu%s,\"files\":[", seq, seq, extra.c_str());
    for (size_t i = 0; i < in.size(); ++i)
        s += util::fmt("%s{\"sha256\":\"%s\",%s\"kind\":\"%s\",\"name\":\"Example.asi\",\"reason\":\"a test\"}", i ? "," : "", shaText(in[i].text).c_str(),
                       in[i].size ? util::fmt("\"size\":%zu,", in[i].text.size()).c_str() : "", in[i].kind);
    return s + "]}";
}
void saveList(const std::string& list, const char* key = kKey) { put(g_mods + kListFile, sign(list, key) + "\n\"e\"\n" + list); }

std::vector<Event> g_seenEvents;
std::string g_logged;
double g_worst = 0;  // the longest any call from the "game's" thread took, in ms
double ms() { LARGE_INTEGER c, f; QueryPerformanceCounter(&c), QueryPerformanceFrequency(&f); return double(c.QuadPart) * 1000.0 / double(f.QuadPart); }
void frame() {  // what the menu does every frame
    const double t = ms();
    Event e;
    while (take(&e)) {
        if (e.what == Event::Log) g_logged += e.text + "\n";
        g_seenEvents.push_back(std::move(e));
    }
    (void)status();
    (void)asked();
    (void)running();
    g_worst = std::max(g_worst, ms() - t);
}
template <class F> bool until(F f, int limit = 12000) {
    for (const ULONGLONG end = GetTickCount64() + limit; GetTickCount64() < end; Sleep(5)) {
        frame();
        if (f()) return true;
    }
    return false;
}
Options opts() {
    Options o;
    o.mods = g_mods;
    o.stay = true;
    o.core = {reinterpret_cast<const void*>(&frame)};
    return o;
}
void fresh(const wchar_t* name) {  // a new, empty mods folder, and a worker that knows nothing (as a new start of the game)
    stop(true, 5000);
    release();
    W = Worker{};
    {
        std::lock_guard<std::mutex> lk(g_mx);
        g_status = std::make_shared<Status>();
        g_list = nullptr, g_arrived = nullptr, g_etag.clear(), g_commands.clear(), g_events.clear(), g_asked = Asked::Never, g_askSaid.clear();
    }
    g_seenEvents.clear();
    g_logged.clear();
    g_root.clear();
    if (name) {
        g_mods = g_dir + name + L"\\mods\\";
        mk(g_mods);
    }
}
bool idle() { const auto s = status(); return s->loaded && s->checks > 0; }
std::vector<Found> found() { return status()->found; }
const Found* of(const std::vector<Found>& v, const char* file) { for (const Found& f : v) if (f.file == file) return &f; return nullptr; }
bool moved(const char* file) { const auto v = found(); const Found* f = of(v, file); return f && f->state == State::Moved; }
std::string inQuarantine(const char* file) { const auto v = found(); const Found* f = of(v, file); return f ? get(g_mods + inQ(f->id, kAside)) : "(not found)"; }

// ---- a server ---------------------------------------------------------------------------------------------------------------
struct Server {
    enum Mode { Normal, Silent, Trickle, Login, Status, Cut, Huge } mode = Normal;
    int code = 200;
    std::string list, sig, etag = "\"v1\"";
    std::atomic<int> asked{0}, sent304{0}, ends{0};  // ends: every silent connection is let go
    std::string lastRequest;
    SOCKET s = INVALID_SOCKET;
    int port = 0;
    std::atomic<bool> off{false};
    void start() {
        WSADATA w;
        WSAStartup(MAKEWORD(2, 2), &w);
        s = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a);
        listen(s, 50);
        int n = sizeof a;
        getsockname(s, reinterpret_cast<sockaddr*>(&a), &n);
        g_port = port = ntohs(a.sin_port);
        std::thread([this] {
            for (;;) {
                const SOCKET c = accept(s, nullptr, nullptr);
                if (c == INVALID_SOCKET) return;
                std::thread([this, c] { serve(c); closesocket(c); }).detach();
            }
        }).detach();
    }
    void serve(SOCKET c) {
        std::string q;
        char b[2048];
        while (q.find("\r\n\r\n") == std::string::npos) {
            const int n = recv(c, b, sizeof b, 0);
            if (n <= 0) return;
            q.append(b, size_t(n));
            if (mode == Silent && q.size()) break;
        }
        ++asked;
        lastRequest = q;
        if (mode == Silent) {
            const int e = ends;
            for (int i = 0; i < 6000 && e == ends; ++i) Sleep(10);
            return;
        }
        const bool isSig = q.find("blocklist.json.sig ") != std::string::npos;
        std::string body = isSig ? sig : list, head = "HTTP/1.1 200 OK\r\nETag: " + etag + "\r\nSet-Cookie: a=b\r\n";
        if (mode == Login) body = "<html><body>Welcome to the hotel. Room number?</body></html>";
        if (mode == Status) head = util::fmt("HTTP/1.1 %d No\r\n", code), body = "no";
        if (mode == Huge) body = std::string(3u << 20, ' ');
        if (mode == Normal && !isSig && q.find("If-None-Match: " + etag) != std::string::npos) { head = "HTTP/1.1 304 Not Modified\r\n", body = ""; ++sent304; }
        size_t length = body.size();
        if (mode == Cut) body.resize(body.size() / 2);
        head += mode == Huge ? "Connection: close\r\n\r\n" : util::fmt("Content-Length: %zu\r\nConnection: close\r\n\r\n", length);
        send(c, head.data(), int(head.size()), 0);
        for (size_t at = 0; at < body.size();) {
            const int n = mode == Trickle ? 1 : int(std::min<size_t>(body.size() - at, 65536));
            if (send(c, body.data() + at, n, 0) <= 0) return;
            at += size_t(n);
            if (mode == Trickle) Sleep(1000);
        }
        shutdown(c, SD_SEND);
        while (recv(c, b, sizeof b, 0) > 0) {}
    }
    void give(const std::string& l, const char* key = kKey) { list = l, sig = sign(l, key) + "\n"; etag = "\"" + shaText(l).substr(0, 8) + "\""; }
};
Server* g_server = new Server;
bool askAndWait(int limit = 30000) { ask(g_wine); return until([] { return asked() != Asked::Now; }, limit); }

// ==========================================================================================================================
void groupList() {
    auto refused = [](const std::string& s, const char* what) { List l; std::string e; CHECK(!parse(s, &l, &e) && !e.empty(), "refused: %s", what); };
    List l;
    std::string e;
    CHECK(parse(listOf(5, {{bad("a")}, {bad("b"), "blocked"}, {bad("c"), "adware"}}), &l, &e), "a good list: %s", e.c_str());
    CHECK(l.files.size() == 2 && l.sequence == 5 && l.allSized, "another kind is skipped");
    CHECK(parse(listOf(5, {{bad("a")}, {bad("b"), "blocked", false}}), &l, &e) && !l.allSized && l.sizeFits(1), "one without a size: every file is read");
    CHECK(parse(listOf(5, {{bad("a"), "blocked"}, {bad("a")}}), &l, &e) && l.files.size() == 1 && l.files[0].kind == Kind::Malware, "the same file twice: malware counts");
    refused("", "nothing");
    refused("{}", "no marker");
    refused("[1]", "no object");
    refused("{\"kerosene_workshop\":1,\"sequence\":5,\"items\":[],\"files\":[]}", "the Workshop's catalog");
    refused(listOf(5, {}, ",\"kerosene_workshop\":1"), "both markers");
    refused(listOf(5, {}, ",\"sequence\":9"), "two sequences");
    refused(listOf(0, {}), "no sequence");
    refused("{\"kerosene_blocklist\":1,\"sequence\":5.5,\"files\":[]}", "half a sequence");
    refused("{\"kerosene_blocklist\":1,\"sequence\":5,\"files\":[{\"kind\":\"malware\",\"sha256\":\"12\"}]}", "a short hash");
    refused("{\"kerosene_blocklist\":1,\"sequence\":5,\"files\":[{\"kind\":\"malware\",\"sha256\":\"" + std::string(64, 'a') + "\",\"size\":-1}]}", "a size below nothing");
    refused("{\"kerosene_blocklist\":2,\"sequence\":5,\"files\":[]}", "a later format");
    refused(listOf(5, {{bad("a")}}).substr(0, 90), "cut off");
    std::vector<In> many(kEntriesMax + 1, In{"x"});
    for (size_t i = 0; i < many.size(); ++i) many[i].text = std::to_string(i);
    refused(listOf(5, many), "too many entries or bytes");
    refused("{\"kerosene_blocklist\":1,\"sequence\":5,\"files\":[" + [] { std::string s; for (size_t i = 0; i <= kEntriesMax; ++i) s += i ? ",{}" : "{}"; return s; }() + "]}", "10,001 entries");
    CHECK(showable("a~r~b<i>\n\x01" "c", 50) == "arbic", "no codes in a text: %s", showable("a~r~b<i>\n\x01" "c", 50).c_str());
    CHECK(showable("x\xE2\x80\xAE" "fdp.asi", 50) == "xfdp.asi", "nothing that turns the text round");
    CHECK(showable("\xff\xc0\xaf" "ok\xe2\x82", 50) == "ok", "no broken UTF-8");
    CHECK(showable(std::string(500, 'x'), 64).size() == 64, "not too long");
    for (const wchar_t* p : {L"..\\x.asi", L"a\\..\\..\\x", L"C:\\x", L"\\x", L"a\\\\b", L". \\b", L"a\\. .\\b", L"a\\...", L"a:b", L"a/b", L""})
        CHECK(!safeRel(p), "not a path to put back to: %ls", p);
    CHECK(safeRel(L"sub folder\\B\u00e4d.asi") && safeRel(L"Dot.asi.") && safeRel(L"a. \\b") && safeRel(L"Kerosene\\quarantine\\x.dll"), "a path to put back to");
    for (const wchar_t* p : {L"a.asi", L"A.ASI", L"a.asix", L"a.asi.off", L"s\\a.dll", L"a.exe", L"a.a si", L"a.b.as i"}) CHECK(candidate(p), "looked at: %ls", p);
    for (const wchar_t* p : {L"a.ini", L"asi", L"a.as", L"x.asi\\a.txt"}) CHECK(!candidate(p), "not looked at: %ls", p);

    // The saved list: its signature each time, and never an older one.
    const std::string l5 = listOf(5, {{bad("a")}}), l6 = listOf(6, {{bad("a")}}), l5b = listOf(5, {{bad("b")}});
    auto starts = [&](const wchar_t* n, const std::string& seen, const std::string& file, uint64_t want) {
        fresh(n);
        if (!file.empty()) put(g_mods + kListFile, file);
        put(g_mods + L"Bad.asi", bad("a"));
        Options o = opts();
        o.seen = seen;
        start(o);
        CHECK(until([] { return status()->loaded; }), "%ls: it gets through", n);
        CHECK(status()->sequence == want, "%ls: list %llu in use, not %llu", n, (unsigned long long)status()->sequence, (unsigned long long)want);
        CHECK(there(g_mods + L"Bad.asi") == (want == 0) || until([] { return moved("Bad.asi"); }), "%ls: the file is moved only with a good list", n);
    };
    const std::string whole = sign(l5) + "\n\"e\"\n" + l5;
    starts(L"good", "", whole, 5);
    starts(L"missing", "", "", 0);
    starts(L"empty", "", " ", 0);
    starts(L"cut", "", whole.substr(0, whole.size() - 20), 0);
    std::string one = whole;
    one[whole.size() - 5] ^= 1;
    starts(L"one-byte", "", one, 0);
    starts(L"other-key", "", sign(l5, kOther) + "\n\"e\"\n" + l5, 0);
    starts(L"no-sig", "", "\n\"e\"\n" + l5, 0);
    starts(L"older", "6 " + shaText(l6), whole, 0);
    starts(L"same-seen", "5 " + shaText(l5), whole, 5);
    starts(L"same-number", "5 " + shaText(l5b), whole, 0);
    starts(L"catalog", "", [] { const std::string c = "{\"kerosene_workshop\":1,\"sequence\":9,\"items\":[]}"; return sign(c) + "\n\"e\"\n" + c; }(), 0);
    starts(L"garbage", "", std::string(900000, '\x07'), 0);
}

// A list that comes from the server, and everything that can go wrong on the way. One case per process.
void groupNet(const std::string& c) {
    fresh(L"m");
    const std::string l5 = listOf(5, {{bad("saved")}}), l6 = listOf(6, {{bad("saved")}, {bad("new")}});
    const bool first = c == "first-start";
    if (!first) saveList(l5);
    put(g_mods + L"Saved.asi", bad("saved"));
    put(g_mods + L"New.asi", bad("new"));
    put(g_mods + L"Fine.asi", good("x"));
    g_server->start();
    g_server->give(l6);
    uint64_t want = 5;
    Asked wantAsked = Asked::Failed;
    double most = 6000;
    if (c == "good") want = 6, wantAsked = Asked::Answered;
    else if (c == "silent") g_server->mode = Server::Silent, most = g_wine ? 4000 : 12500;
    else if (c == "trickle") g_server->mode = Server::Trickle, most = 23000;
    else if (c == "login") g_server->mode = Server::Login;
    else if (c == "404") g_server->mode = Server::Status, g_server->code = 404, wantAsked = Asked::Answered;
    else if (c == "500" || c == "503" || c == "302") g_server->mode = Server::Status, g_server->code = atoi(c.c_str());
    else if (c == "cut") g_server->mode = Server::Cut;
    else if (c == "huge") g_server->mode = Server::Huge;
    else if (c == "refused" || first) { closesocket(g_server->s); most = 14000; if (first) want = 0; }
    else if (c == "no-name") g_name = L"kerosene-test.invalid", most = 14000;
    else if (c == "tls-garbage") g_tls = true, most = g_wine ? 22500 : 14000;  // Wine's TLS has no time limit of its own
    else if (c == "certificate") {
        g_tls = true;
        wchar_t p[16] = L"";
        GetEnvironmentVariableW(L"BLOCKLIST_TLS_PORT", p, 16);
        g_port = _wtoi(p);
        g_name = L"localhost";
        if (!g_port) return void(printf("  skipped: no TLS server (run-tests.cmd starts one when there is Python and OpenSSL)\n"));
    }
    else if (c == "wrong-key") g_server->give(l6, kOther);
    else if (c == "one-byte") g_server->list[40] ^= 1;
    else if (c == "no-signature") g_server->sig.clear();
    else if (c == "replay") g_server->give(listOf(4, {}));
    else if (c == "same-number") g_server->give(listOf(5, {}));
    else if (c == "catalog") g_server->give("{\"kerosene_workshop\":1,\"sequence\":9,\"items\":[]}");
    if (c == "replay" || c == "same-number") wantAsked = Asked::Answered;
    const double t0 = ms();
    start(opts());
    const double t1 = ms();
    if (!first) CHECK(until([] { return moved("Saved.asi"); }, 3000), "the saved list protects, before any answer");
    const double t2 = ms();
    CHECK(askAndWait(), "it comes to an end");
    const double took = ms() - t2;
    CHECK(asked() == wantAsked, "the answer counts as %s", wantAsked == Asked::Failed ? "none" : "one");
    CHECK(took < most, "it took %.0f ms", took);
    until([&] { return status()->sequence == want && (want != 6 || moved("New.asi")); }, 2000);
    CHECK(status()->sequence == want, "list %llu in use", (unsigned long long)status()->sequence);
    CHECK(there(g_mods + L"New.asi") == (want != 6), "only an accepted list moves a file");
    CHECK(get(g_mods + L"Fine.asi") == good("x"), "a fine file stays");
    CHECK(t1 - t0 < 20 && g_worst < 5, "no wait for the game: start %.2f ms, a frame's calls %.2f ms at most", t1 - t0, g_worst);
    if (c == "good") {
        const std::string q = util::lower(g_server->lastRequest);
        CHECK(q.find("cookie") == std::string::npos && q.find("authorization") == std::string::npos && q.find("?") == std::string::npos, "nothing about the player is sent: %s", q.c_str());
        CHECK(askAndWait() && asked() == Asked::Answered && g_server->sent304 == 1, "asked again with the ETag: nothing new");
        CHECK(get(g_mods + kListFile).find(l6) != std::string::npos, "the new list is saved");
        // The connection drops and comes back in the middle of the game.
        g_server->mode = Server::Silent;
        ask(g_wine);
        Sleep(300);
        const double s = ms();
        stop(true);
        CHECK(ms() - s < (g_wine ? 2100 : 1500), "a reload doesn't wait for a server that never answers (%.0f ms)", ms() - s);
        g_server->mode = Server::Normal;
        g_server->give(listOf(7, {}));
        fresh(nullptr);
        start(opts());
        CHECK(askAndWait() && until([] { return status()->sequence == 7; }), "after it came back: the newer list");
    }
    if (c == "404") CHECK(g_logged.find("no list") == std::string::npos, "404 is silent");
    if (wantAsked == Asked::Failed) {
        const size_t n = g_logged.size();
        if (took < 8000) CHECK(askAndWait() && g_logged.size() == n, "the same failure is logged once");
    }
}

void groupFiles() {
    const std::vector<In> in{{bad("1")}, {bad("2"), "blocked"}, {bad("3")}};
    // ---- there when the game starts
    fresh(L"start");
    saveList(listOf(5, in));
    const std::wstring outside = g_dir + L"start\\outside\\";
    put(g_mods + L"Bad.asi", bad("1"));
    put(g_mods + L"Same.dll", bad("1"));
    put(g_mods + L"sub\\deep er\\Two.exe", bad("2"));
    put(g_mods + L"B\u00e4d \u5371\u967a.asi", bad("3"));
    put(g_mods + L"Off.asi.off", bad("1"));
    put(g_mods + L"Notes.txt", bad("1"));
    put(g_mods + L"Other\\Bad.asi", good("same name"));
    put(g_mods + L"ReadOnly.asi", bad("2"));
    SetFileAttributesW((g_mods + L"ReadOnly.asi").c_str(), FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN);
    std::wstring deep = L"long";
    for (int i = 0; i < (g_wine ? 1 : 8); ++i)  // Wine itself can't name a file by its handle past 260 characters: not covered there
        deep += L"\\" + std::wstring(60, wchar_t(L'a' + i));
    CHECK(put(g_mods + deep + L"\\Long.asi", bad("1")) && there(g_mods + deep + L"\\Long.asi"), "a file with a long path, for the test");
    put(outside + L"Bad.asi", bad("1"));
    CHECK(link(g_mods + L"junction", outside.substr(0, outside.size() - 1)), "a junction for the test");
    if (g_wine) CHECK(link(g_mods + L"Linked.asi", outside + L"Bad.asi"), "a link to a file");
    start(opts());
    CHECK(until([] { return found().size() >= 7; }), "what was there is found (%zu)", found().size());
    until([] { return false; }, 400);
    CHECK(found().size() == 7, "and nothing else (%zu)", found().size());
    for (const char* f : {"Bad.asi", "Same.dll", "sub\\deep er\\Two.exe", "B\xC3\xA4" "d \xE5\x8D\xB1\xE9\x99\xBA.asi", "Off.asi.off", "ReadOnly.asi"}) {
        CHECK(moved(f) && !there(g_mods + util::toWide(f)), "moved: %s", f);
        const auto v = found();
        if (const Found* x = of(v, f)) CHECK(x->ran == Ran::Unknown, "%s was there before: nobody says it didn't run", f);
    }
    CHECK(moved(util::toUtf8(deep + L"\\Long.asi").c_str()), "a path of %zu characters", g_mods.size() + deep.size() + 9);
    CHECK(inQuarantine("Bad.asi") == bad("1") && inQuarantine("Same.dll") == bad("1"), "both are in the quarantine, whole");
    CHECK(get(g_mods + L"Other\\Bad.asi") == good("same name"), "the same name with other content stays");
    CHECK(get(outside + L"Bad.asi") == bad("1"), "nothing outside the mods folder is touched");
    CHECK(there(g_mods + L"Notes.txt"), "a .txt isn't looked at");
    {
        const auto v = found();
        const Found* f = of(v, "Bad.asi");
        const std::string rec = f ? get(g_mods + inQ(f->id, L".json")) : "";
        for (const char* k : {"\"file\"", "\"sha256\"", "\"when\"", "\"kind\"", "\"reason\""}) CHECK(rec.find(k) != std::string::npos, "the record has %s", k);
        WIN32_FIND_DATAW fd;
        const HANDLE h = FindFirstFileW((g_mods + kQuarantine + L"\\*").c_str(), &fd);
        do {
            const std::wstring n = lowered(fd.cFileName);
            for (const wchar_t* e : {L".asi", L".dll", L".exe"}) CHECK(n.find(e) == std::wstring::npos, "nothing loads %ls", n.c_str());
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    // ---- the next start knows them; confirming is kept
    const auto before = found();
    confirm({of(before, "Bad.asi")->id});
    until([] { const auto v = found(); return of(v, "Bad.asi") && of(v, "Bad.asi")->told; });
    fresh(nullptr);
    start(opts());
    CHECK(until(idle) && found().size() == 7, "the next start has them too");
    { const auto v = found(); CHECK(of(v, "Bad.asi")->told && !of(v, "Same.dll")->told, "a confirmed warning stays confirmed"); }
    // ---- taken off the list again
    { const auto v = found(); CHECK(!of(v, "Bad.asi")->canPutBack, "no Put Back while it's on the list"); putBack(of(v, "Bad.asi")->id); }
    CHECK(until([] { return std::any_of(g_seenEvents.begin(), g_seenEvents.end(), [](const Event& e) { return e.what == Event::PutBackDone && e.result == PutBack::Failed; }); }) && moved("Bad.asi"), "... also when it's asked for");
    g_server->start();
    g_server->give(listOf(6, {{bad("2"), "blocked"}}));
    CHECK(askAndWait() && until([] { const auto v = found(); return of(v, "Bad.asi") && of(v, "Bad.asi")->canPutBack; }), "a newer list without it: Put Back");
    { const auto v = found(); CHECK(!of(v, "sub\\deep er\\Two.exe")->canPutBack, "one that's still on it: no"); }
    put(g_mods + L"Bad.asi", "mine now");
    { const auto v = found(); putBack(of(v, "Bad.asi")->id); }
    CHECK(until([] { return std::any_of(g_seenEvents.begin(), g_seenEvents.end(), [](const Event& e) { return e.what == Event::PutBackDone && e.result == PutBack::Exists; }); }) && get(g_mods + L"Bad.asi") == "mine now", "never over a file that's there");
    DeleteFileW((g_mods + L"Bad.asi").c_str());
    { const auto v = found(); putBack(of(v, "Bad.asi")->id); }
    CHECK(until([] { return !moved("Bad.asi"); }) && get(g_mods + L"Bad.asi") == bad("1"), "put back where it was");
    until([] { return false; }, 1200);
    CHECK(there(g_mods + L"Bad.asi"), "and it stays there");

    // ---- locked, and let go later
    fresh(L"locked");
    saveList(listOf(5, in));
    put(g_mods + L"Locked.asi", bad("1"));
    put(g_mods + L"InUse.asi", bad("3"));
    {
        Handle none(CreateFileW((g_mods + L"Locked.asi").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr));
        Handle read(CreateFileW((g_mods + L"InUse.asi").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr));
        start(opts());
        CHECK(until([] { const auto v = found(); return of(v, "InUse.asi") && of(v, "InUse.asi")->state == State::Stuck && of(v, "InUse.asi")->why == Why::InUse; }), "one that can't be moved is said");
        CHECK(there(g_mods + L"InUse.asi") && there(g_mods + L"Locked.asi"), "both are still there");
    }
    CHECK(until([] { return moved("Locked.asi"); }), "a locked file, once it's let go");
    fresh(nullptr);
    start(opts());
    CHECK(until([] { return moved("InUse.asi"); }) && found().size() == 2, "the next start moves the one that couldn't be");

    // ---- no place for the quarantine: a file, or a junction, of its name; and a folder nobody may write to
    fresh(L"noquarantine");
    saveList(listOf(5, in));
    put(g_mods + L"Bad.asi", bad("1"));
    put(g_mods + L"Kerosene\\quarantine", "in the way");
    start(opts());
    CHECK(until([] { const auto v = found(); return v.size() == 1 && v[0].state == State::Stuck && v[0].why == Why::NoQuarantine; }), "no quarantine: said");
    CHECK(there(g_mods + L"Bad.asi") && get(g_mods + L"Kerosene\\quarantine") == "in the way", "nothing lost");
    fresh(nullptr);
    DeleteFileW((g_mods + L"Kerosene\\quarantine").c_str());
    mk(g_dir + L"noquarantine\\else\\");
    link(g_mods + L"Kerosene\\quarantine", g_dir + L"noquarantine\\else");
    start(opts());
    CHECK(until([] { return found().size() == 1; }) && there(g_mods + L"Bad.asi"), "a quarantine that leads outside isn't used");
    if (!g_wine) {  // Wine's folders have Linux's rights: run-wine.sh looks at that
    fresh(L"readonly");
    saveList(listOf(5, in));
    put(g_mods + L"Bad.asi", bad("1"));
    const std::wstring ro = g_mods.substr(0, g_mods.size() - 1);
    CHECK(sh(L"icacls \"" + ro + L"\" /deny *S-1-1-0:(OI)(CI)(WD,AD,DE,DC,WA,WEA)") == 0, "a folder nobody may write to");
    start(opts());
    CHECK(until([] { const auto v = found(); return v.size() == 1 && v[0].state == State::Stuck; }) && there(g_mods + L"Bad.asi"), "a read-only mods folder: said, and nothing breaks");
    stop(true);
    CHECK(sh(L"icacls \"" + ro + L"\" /remove:d *S-1-1-0") == 0, "writable again");
    }

    // ---- what the game runs is never moved, whatever it's called; and a name protects nothing
    fresh(L"core");
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const std::string me = get(self);
    put(g_mods + L"Kerosene.asi", bad("1"));
    put(g_mods + L"Renamed.asi", me);
    const std::string dll = get(std::wstring(self).substr(0, std::wstring(self).find_last_of(L'\\') + 1) + L"dummy.dll"), dll2 = dll + "2", dll3 = dll + "3";
    put(g_mods + L"ViceHook.dll", dll);
    const HMODULE vh = LoadLibraryW((g_mods + L"ViceHook.dll").c_str());
    CHECK(vh != nullptr, "the stand-in for ViceHook loads");
    saveList(listOf(5, {{bad("1")}, {me}, {dll}}));
    Options o = opts();
    o.core.push_back(reinterpret_cast<const void*>(vh));
    start(o);
    CHECK(until([] { return moved("Kerosene.asi"); }), "a bad file that calls itself Kerosene.asi is moved");
    until([] { return idle() && g_logged.find("NOT moved") != std::string::npos; });
    until([] { return false; }, 300);
    CHECK(get(g_mods + L"ViceHook.dll") == dll && get(g_mods + L"Renamed.asi") == me, "Kerosene and ViceHook stay, though they're on the list");
    CHECK(found().size() == 1, "and aren't called malware (%zu)", found().size());
    CHECK(g_logged.find("Kerosene or ViceHook itself") != std::string::npos, "the log says so");

    // ---- one that runs already: from ViceHook's copy of it
    fresh(L"running");
    saveList(listOf(5, {{dll2}, {dll3}}));
    put(g_mods + L"Runs.asi", dll2);
    put(g_dir + L"running\\ViceHook\\1-1\\Runs.asi", dll2);
    put(g_dir + L"running\\ViceHook\\1-1\\Gone.asi", dll3);
    const HMODULE r = LoadLibraryW((g_dir + L"running\\ViceHook\\1-1\\Runs.asi").c_str());
    const HMODULE r3 = LoadLibraryW((g_dir + L"running\\ViceHook\\1-1\\Gone.asi").c_str());
    CHECK(r && r3, "the harmless plugins run");
    start(opts());
    CHECK(until([] { return found().size() == 2; }), "both are found (%zu)", found().size());
    { const auto v = found();
      CHECK(of(v, "Runs.asi") && of(v, "Runs.asi")->state == State::Moved && of(v, "Runs.asi")->ran == Ran::Yes, "moved, and it ran");
      CHECK(of(v, "Gone.asi") && of(v, "Gone.asi")->state == State::RanOnly && of(v, "Gone.asi")->ran == Ran::Yes, "one that deleted itself: said too"); }
    CHECK(std::any_of(g_seenEvents.begin(), g_seenEvents.end(), [&](const Event& e) { return e.what == Event::Running && e.modules == std::vector<uint64_t>{uint64_t(uintptr_t(r))}; }), "the menu gets its module, to stop its scripts");

    // ---- records somebody wrote
    fresh(L"records");
    const std::string h(64, 'a');
    put(g_mods + L"Kerosene\\quarantine\\aaaa.json", "{\"kerosene_quarantine\":1,\"file\":\"..\\\\..\\\\evil.asi\",\"sha256\":\"" + h + "\",\"list\":1}");
    put(g_mods + L"Kerosene\\quarantine\\bbbb.json", "{\"kerosene_quarantine\":1,\"file\":\"ok.asi\",\"sha256\":\"" + h + "\",\"list\":1,\"state\":\"moved\"}");
    put(g_mods + L"Kerosene\\quarantine\\bbbb.quarantined", "not what the record says");
    put(g_mods + L"Kerosene\\quarantine\\cccc.json", "{broken");
    saveList(listOf(5, in));
    start(opts());
    CHECK(until(idle) && found().size() == 1, "a record that leads outside, or is broken, isn't used");
    if (found().size() == 1) putBack(found()[0].id);
    until([] { return std::any_of(g_seenEvents.begin(), g_seenEvents.end(), [](const Event& e) { return e.what == Event::PutBackDone; }); });
    CHECK(!there(g_mods + L"ok.asi"), "a file that isn't the recorded one isn't put back");
    fresh(L"planted");  // a warning somebody made up
    put(g_mods + L"Kerosene\\quarantine\\aa.json", "{\"kerosene_quarantine\":1,\"file\":\"GoodMod.asi\",\"sha256\":\"" + h + "\",\"list\":1,\"kind\":\"malware\",\"ran\":\"yes\",\"state\":\"ran\",\"reason\":\"get the cleaner at evil.example\"}");
    saveList(listOf(5, in));
    start(opts());
    CHECK(until(idle) && found().size() == 1 && found()[0].kind == Kind::Blocked && found()[0].reason.empty() && !found()[0].listed, "a made-up record doesn't make a malware warning, and its text isn't shown");

    // ---- the switch
    fresh(L"off");
    saveList(listOf(5, in));
    put(g_mods + L"Bad.asi", bad("1"));
    o = opts();
    o.on = false;
    start(o);
    CHECK(until([] { return !running(); }) && there(g_mods + L"Bad.asi") && status()->sequence == 0 && !blocked(shaText(bad("1"))), "off: nothing is moved, and no thread stays");
    o.on = true;
    start(o);
    CHECK(until([] { return moved("Bad.asi"); }) && blocked(shaText(bad("1"))) && !blocked(shaText(good("1"))), "on again");
    // ---- another copy of Kerosene took over
    instance::g_taken = true;
    CHECK(until([] { return !running(); }, 4000), "the thread of a copy that isn't the owner ends");
    instance::g_taken = false;
    o.stay = false;  // a ViceHook that can't say when it unloads plugins
    put(g_mods + L"Later.asi", bad("3"));
    start(o);
    CHECK(until([] { return !running(); }) && moved("Later.asi"), "one check, and the thread is gone");
}

void groupWatch() {
    fresh(L"w");
    std::string big(6u << 20, 'x');
    big += bad("big");
    saveList(listOf(5, {{bad("1")}, {bad("2")}, {bad("3"), "blocked"}, {bad("4")}, {big}}));
    for (int i = 0; i < 100; ++i) put(g_mods + util::toWide(util::fmt("fine\\f%d.asi", i)), good(std::to_string(i)));
    start(opts());
    CHECK(until(idle) && W.watching, "Windows watches the folder");
    until([] { return false; }, 200);
    auto landed = [](const char* f, double t0, const char* what) {
        const bool ok = until([&] { return moved(f); });
        const auto v = found();
        const Found* x = of(v, f);
        CHECK(ok, "%s", what);
        CHECK(x && x->ran == (std::string(f).find(".exe") != std::string::npos ? Ran::Unknown : Ran::No), "%s: caught before it was loaded", what);
        printf("  %s: %.0f ms\n", what, ms() - t0);
    };
    double t = ms();
    put(g_mods + L"Lands.asi", bad("1"));
    landed("Lands.asi", t, "a file that lands");
    {
        Handle h(CreateFileW((g_mods + L"Slow.asi").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr));
        for (int i = 0; i < 12; ++i) {
            DWORD n;
            const size_t a = big.size() * i / 12, b = big.size() * (i + 1) / 12;
            WriteFile(h.h, big.data() + a, DWORD(b - a), &n, nullptr);
            until([] { return false; }, 150);
        }
        CHECK(!moved("Slow.asi"), "one that's still being copied is left alone");
        t = ms();
    }
    landed("Slow.asi", t, "slowly copied, after its last byte");
    put(g_mods + L"Download.tmp", bad("2"));
    until([] { return false; }, 600);
    t = ms();
    MoveFileW((g_mods + L"Download.tmp").c_str(), (g_mods + L"Renamed.dll").c_str());
    landed("Renamed.dll", t, "renamed into place");
    put(g_mods + L"Mod.asi", good("v1"));
    put(g_mods + L"new.part", bad("3"));
    until([] { return false; }, 600);
    t = ms();
    MoveFileExW((g_mods + L"new.part").c_str(), (g_mods + L"Mod.asi").c_str(), MOVEFILE_REPLACE_EXISTING);
    landed("Mod.asi", t, "a good file replaced");
    put(g_dir + L"w\\unpacked\\in\\side\\Deep.asi", bad("4"));
    put(g_dir + L"w\\unpacked\\in\\Fine.asi", good("z"));
    t = ms();
    MoveFileW((g_dir + L"w\\unpacked").c_str(), (g_mods + L"unpacked").c_str());
    landed("unpacked\\in\\side\\Deep.asi", t, "a whole folder moved in");
    t = ms();
    put(g_mods + L"sub\\Tool.exe", bad("1"));
    landed("sub\\Tool.exe", t, "a program");
    put(g_mods + L"Lands.asi", bad("1"));
    CHECK(until([] { int n = 0; for (const Found& f : found()) n += f.file == "Lands.asi" && f.state == State::Moved && f.inQuarantine; return n == 2; }), "the same one again: both are in the quarantine, neither overwritten");
    // More at once than Windows can tell of.
    t = ms();
    std::vector<std::thread> many;
    for (int k = 0; k < 4; ++k)
        many.emplace_back([k] { for (int i = 0; i < 1500; ++i) put(g_mods + util::toWide(util::fmt("flood\\a quite long name for a file number %d-%d.asi", k, i)), i == 700 ? bad("2") : good(std::to_string(i))); });
    for (auto& th : many) th.join();
    CHECK(until([] { int n = 0; for (const Found& f : found()) n += f.file.compare(0, 6, "flood\\") == 0; return n == 4; }, 40000), "4 among 6000 files at once");
    printf("  6000 files at once: %.0f ms\n", ms() - t);
    size_t fine = 0;
    for (int k = 0; k < 4; ++k) for (int i = 0; i < 1500; ++i) fine += there(g_mods + util::toWide(util::fmt("flood\\a quite long name for a file number %d-%d.asi", k, i)));
    CHECK(fine == 5996, "every other file is still there (%zu)", fine);
    // On the way out: what just landed is still looked at.
    fresh(L"w2");
    saveList(listOf(5, {{bad("4")}}));
    start(opts());
    until(idle);
    until([] { return false; }, 300);
    put(g_mods + L"Last.asi", bad("4"));
    Sleep(60);
    stop(true);
    CHECK(moved("Last.asi") && !running(), "one that landed right before a reload");
    CHECK(g_worst < 5, "a frame's calls took %.2f ms at most", g_worst);
}

// Somebody swaps the file all the time, also between the look and the move: only a bad one may ever be moved.
void groupSwap() {
    fresh(L"s");
    saveList(listOf(5, {{bad("1")}}));
    CHECK(openRoot(g_mods), "the folder");
    Sha sha;
    wcrypto::unhex(shaText(bad("1")), sha.data(), 32);
    ownFolder(kQuarantine);
    put(g_mods + L"Swap.asi", good("1"));  // it was the bad one when it was hashed
    CHECK(moveExact(L"Swap.asi", inQ("dead", kAside), sha) == Disk::Changed && get(g_mods + L"Swap.asi") == good("1"), "swapped between hashing and moving: stays");
    put(g_mods + L"Swap.asi", bad("1"));
    put(g_mods + inQ("dead", kAside), "older");
    CHECK(moveExact(L"Swap.asi", inQ("dead", kAside), sha) == Disk::Exists && get(g_mods + inQ("dead", kAside)) == "older", "never over something in the quarantine");
    DeleteFileW((g_mods + inQ("dead", kAside)).c_str());
    DeleteFileW((g_mods + L"Swap.asi").c_str());
    start(opts());
    until(idle);
    std::atomic<bool> end{false};
    std::atomic<int> goods{0}, lost{0};
    std::thread swapper([&] {
        for (int i = 0; !end; ++i) {
            put(g_mods + L"a.tmp", bad("1"));
            put(g_mods + L"b.tmp", good("1"));
            MoveFileExW((g_mods + L"a.tmp").c_str(), (g_mods + L"Swap.asi").c_str(), MOVEFILE_REPLACE_EXISTING);
            if (i % 7 == 0) Sleep(DWORD(290 + i % 40));
            if (!MoveFileExW((g_mods + L"b.tmp").c_str(), (g_mods + L"Swap.asi").c_str(), MOVEFILE_REPLACE_EXISTING)) continue;
            ++goods;
            Sleep(i % 5);
            if (!there(g_mods + L"Swap.asi")) ++lost;
        }
    });
    until([] { return false; }, 20000);
    end = true;
    swapper.join();
    until([] { return false; }, 1500);
    int n = 0, wrong = 0;
    for (const Found& f : found()) if (f.inQuarantine) ++n, wrong += get(g_mods + inQ(f.id, kAside)) != bad("1");
    CHECK(n > 3 && wrong == 0, "%d moved while it was swapped, %d of them good files", n, wrong);
    CHECK(goods > 100 && lost == 0, "%d times a good file, %d lost", goods.load(), lost.load());
    printf("  swapped %d times, %d moved, every one bad\n", goods.load(), n);
}

void groupPoll() {  // no notifications that can be relied on (Wine, a network drive): a look every 30 seconds
    fresh(L"p");
    saveList(listOf(5, {{bad("1")}}));
    for (int i = 0; i < 50; ++i) put(g_mods + util::toWide(util::fmt("f%d.asi", i)), good(std::to_string(i)));
    Options o = opts();
    g_noWatch = true;
    start(o);
    until(idle);
    until([] { return g_logged.find("can't watch") != std::string::npos; });
    CHECK(!W.watching && g_logged.find("can't watch") != std::string::npos, "Windows can't watch it: said in the log");
    put(g_mods + L"Lands.asi", bad("1"));
    const double t = ms();
    CHECK(until([] { return moved("Lands.asi"); }, 33000), "found by a look every 30 s at the latest");
    printf("  found after %.1f s\n", (ms() - t) / 1000);
    const auto v = found();
    CHECK(v.size() == 1 && v[0].ran == Ran::Unknown, "nobody says it was caught in time");
}

DWORD threads() {
    DWORD n = 0;
    const HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 t{sizeof t};
    for (BOOL ok = Thread32First(s, &t); ok; ok = Thread32Next(s, &t)) n += t.th32OwnerProcessID == GetCurrentProcessId();
    CloseHandle(s);
    return n;
}
// 50 plugin reloads while files change: 30 without a request (not one handle may stay), 20 with one, half of them broken off in
// the middle. WinHTTP keeps one event for each thread that used it, and Winsock for each of this test's server: a bare
// program without any of Kerosene's code shows the same (measured, Windows 11), so those are counted and allowed for.
void groupReload() {
    fresh(L"r");
    saveList(listOf(5, {{bad("1")}}));
    for (int i = 0; i < 100; ++i) put(g_mods + util::toWide(util::fmt("f%d.asi", i)), good(std::to_string(i)) + std::string(200000, 'x'));
    g_server->start();
    g_server->give(listOf(6, {{bad("1")}}));
    std::atomic<bool> end{false};
    std::thread churn([&] {
        for (int i = 0; !end; ++i) {
            put(g_mods + util::toWide(util::fmt("f%d.asi", i % 100)), good(std::to_string(i)));
            if (i % 60 == 0) put(g_mods + util::toWide(util::fmt("bad%d.asi", i)), bad("1"));
            Sleep(3);
        }
    });
    const std::wstring dll = g_dir + L"..\\blocklist_plugin.dll";
    DWORD h0 = 0, t0 = 0, h1 = 0, t1 = 0, h2 = 0, h3 = 0, t3 = 0;
    double worst = 0;
    int stayed = 0, found = 0;
    for (int i = 0; i < 50; ++i) {
        if (i == 30) Sleep(500), GetProcessHandleCount(GetCurrentProcess(), &h1), t1 = threads();
        if (i == 32) Sleep(500), GetProcessHandleCount(GetCurrentProcess(), &h3), t3 = threads();  // WinHTTP has started by now
        if (i == 40) g_server->mode = Server::Silent;
        const HMODULE m = LoadLibraryW(dll.c_str());
        if (!m) { CHECK(false, "the plugin loads (error %lu)", GetLastError()); break; }
        reinterpret_cast<void (*)(const wchar_t*, int)>(reinterpret_cast<void*>(GetProcAddress(m, i < 30 ? "plugStartQuiet" : "plugStart")))(g_mods.c_str(), g_port);
        Sleep(DWORD((i * 37) % 400));
        found += reinterpret_cast<int (*)()>(reinterpret_cast<void*>(GetProcAddress(m, "plugFound")))() > 0;
        const double t = ms();
        reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(m, "plugStop")))();
        worst = std::max(worst, ms() - t);
        FreeLibrary(m);
        for (int k = 0; k < 100 && GetModuleHandleW(L"blocklist_plugin.dll"); ++k) Sleep(1);
        if (GetModuleHandleW(L"blocklist_plugin.dll")) ++stayed;
        if (GetEnvironmentVariableW(L"BLOCKLIST_STEPS", nullptr, 0)) printf("  %d: %.0f ms, %.1f s\n", i, ms() - t, ms() / 1000), fflush(stdout);
        if (i == 4) Sleep(500), GetProcessHandleCount(GetCurrentProcess(), &h0), t0 = threads();
    }
    end = true;
    churn.join();
    ++g_server->ends;
    Sleep(500);
    GetProcessHandleCount(GetCurrentProcess(), &h2);
    printf("  50 reloads: %.0f ms at most each; 25 without a request: handles %lu -> %lu, threads %lu -> %lu; 18 with one: handles %lu -> %lu, threads %lu -> %lu; %d saw a bad file\n", worst, h0, h1, t0, t1, h3, h2, t3, threads(), found);
    CHECK(stayed == 0, "the module is gone after every reload (%d stayed)", stayed);
    CHECK(worst < 2300, "no reload waits longer than 2 s (%.0f ms)", worst);
    CHECK(int(h1) - int(h0) <= 3, "no handles left over");
    CHECK(int(h2) - int(h3) <= 18 + 2 * g_server->asked + 5, "no more than WinHTTP's and Winsock's own events");
    CHECK(int(t1) - int(t0) <= 2 && int(threads()) - int(t3) <= 3, "no threads left over");
    CHECK(found > 25, "it worked all the while");
}

void groupMeasure() {
    for (int big = 0; big < 2; ++big) {
        fresh(big ? L"big" : L"hundred");
        std::vector<In> in{{bad("1")}};
        if (big) in[0].size = false;  // without sizes everything has to be read
        saveList(listOf(5, in));
        for (int i = 0; i < 100; ++i) put(g_mods + util::toWide(util::fmt("f%d.asi", i)), good(std::to_string(i)) + std::string(big ? 6u << 20 : 20000, char('a' + i % 26)));
        auto frames = [&](bool on, double* mean, double* p99) {  // a "game": 4 ms of work a frame, 400 frames
            std::vector<double> v;
            volatile double x = 1;
            for (int i = 0; i < 400; ++i) {
                const double t = ms();
                if (on) frame();
                for (int k = 0; k < 400000; ++k) x = x * 1.0000001 + 0.5;
                v.push_back(ms() - t);
            }
            std::sort(v.begin(), v.end());
            *mean = 0;
            for (double d : v) *mean += d / double(v.size());
            *p99 = v[v.size() * 99 / 100];
        };
        double a, b, c, d;
        frames(false, &a, &b);
        g_worst = 0;
        const double t = ms();
        start(opts());
        const double call = ms() - t;
        double done = 0;
        std::thread w([&] { while (!idle()) Sleep(1); done = ms() - t; });
        frames(true, &c, &d);
        const bool whole = !idle();  // it was still at it at the last frame
        w.join();
        if (big) CHECK(whole || done > 400, "600 MB were read (%.0f ms)", done);
        CHECK(until(idle, 60000), "it gets through");
        printf("  %s: start() %.3f ms on the game's thread; the check took %.0f ms on its own; frame without %.2f ms (99%%: %.2f), with %.2f ms (99%%: %.2f); its calls in a frame %.3f ms at most\n",
               big ? "100 files, 600 MB, a list without sizes" : "100 files, 2 MB", call, done, a, b, c, d, g_worst);
        CHECK(call < 20 && g_worst < 5, "nothing waits");
    }
}

// What the reviews found (0.15.7): each of these was missed, wrong, or a crash.
void groupHoles() {
    const std::vector<In> in{{bad("1")}, {bad("2")}, {bad("3")}};
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const std::string dll = get(std::wstring(self).substr(0, std::wstring(self).find_last_of(L'\\') + 1) + L"dummy.dll"), dllA = dll + "a", dllB = dll + "b";

    fresh(L"exfat");
    g_exfat = true;
    saveList(listOf(5, in));
    put(g_mods + L"Bad.asi", bad("1"));
    start(opts());
    CHECK(until([] { return moved("Bad.asi"); }), "a drive with exFAT: moved");
    fresh(nullptr);
    g_exfat = false;

    if (!g_wine) {  // Wine opens nothing by its device: not covered there
    fresh(L"noname");
    g_noName = true;
    saveList(listOf(5, in));
    put(g_mods + L"Bad.asi", bad("1"));
    start(opts());
    CHECK(until([] { return moved("Bad.asi"); }), "a drive Windows has no name of its own for: moved");
    put(g_mods + L"Later.asi", bad("2"));
    CHECK(until([] { return moved("Later.asi"); }), "... and watched");
    fresh(nullptr);
    g_noName = false;
    }

    fresh(L"noroot");
    Options o = opts();
    o.mods = g_dir + L"not there\\mods\\";
    int starts = 0;
    for (int i = 0; i < 100; ++i) {
        { std::lock_guard<std::mutex> lk(g_mx); if (!i) { auto n = std::make_shared<NewList>(); n->text = listOf(6, in); std::string e; parse(n->text, &n->list, &e); g_arrived = n; } }
        if (!running() && (!i || waiting())) ++starts, start(o);
        frame();
        Sleep(5);
    }
    until([] { return !running(); });
    CHECK(starts == 1 && !waiting() && !status()->loaded, "no mods folder: one try, not one in every frame (%d)", starts);

    fresh(L"names");
    saveList(listOf(5, in));
    put(g_mods + L"Offline.asi", bad("1"));
    SetFileAttributesW((g_mods + L"Offline.asi").c_str(), FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_HIDDEN);
    put(g_mods + L"Bad.a si", bad("2"));
    put(g_mods + L"Kerosene\\quarantine\\Dropped.dll", bad("3"));
    put(g_mods + L"Dot.asi.", bad("1"));
    start(opts());
    CHECK(until([] { return moved("Offline.asi"); }), "a file marked as offline is looked at");
    CHECK(until([] { return moved("Bad.a si"); }), "one that is *.asi by its short name");
    CHECK(until([] { return moved("Kerosene\\quarantine\\Dropped.dll"); }), "one put in the quarantine's folder");
    CHECK(until([] { return moved("Dot.asi."); }), "a name with a dot at its end");
    put(g_mods + L"Later.as i", bad("2"));
    CHECK(until([] { return moved("Later.as i"); }), "the short name, landing later");
    { const size_t n = found().size();
      fresh(nullptr);
      start(opts());
      CHECK(until(idle) && found().size() == n, "the next start lists them all (%zu of %zu)", found().size(), n); }

    // ---- lists
    for (const char* seen : {"-1", "18446744073709551615 ab", "8000000000000000", "x"}) {
        fresh(L"seen");
        saveList(listOf(5, in));
        o = opts();
        o.seen = seen;
        start(o);
        CHECK(until(idle) && status()->sequence == 5, "blocklist_seen=%s refuses nothing", seen);
    }
    fresh(L"unsaved");
    put(g_mods + L"Kerosene\\blocklist", "a file where the folder should be");
    start(opts());
    until(idle);
    auto arrive = [&](unsigned long long seq, const std::vector<In>& files) {
        auto n = std::make_shared<NewList>();
        n->text = listOf(seq, files);
        std::string e;
        parse(n->text, &n->list, &e);
        { std::lock_guard<std::mutex> lk(g_mx); g_arrived = n; }
        SetEvent(g_wake);
        until([] { return !waiting(); });
        until([] { return false; }, 200);
    };
    arrive(10, in);
    CHECK(status()->sequence == 10, "a list that can't be saved is used");
    arrive(9, {{bad("1")}});
    CHECK(status()->sequence == 10 && status()->entries == 3, "... and an older one is refused all the same");
    arrive(10, {{bad("1")}});
    CHECK(status()->entries == 3, "... and another one with its number");

    // ---- what is said
    fresh(L"said");
    saveList(listOf(5, {{bad("2")}}));
    start(opts());
    until(idle);
    put(g_mods + L"Was.asi", bad("1"));
    until([] { return false; }, 1500);
    arrive(6, in);
    CHECK(until([] { return moved("Was.asi"); }) && found()[0].ran == Ran::Unknown, "it landed before it was on the list: whether it ran isn't known");
    put(g_mods + L"New.asi", bad("2"));
    CHECK(until([] { return moved("New.asi"); }) && of(found(), "New.asi")->ran == Ran::No, "it landed with the list in use: not run");

    fresh(L"deleted");  // a file that couldn't be moved, and the player deleted it as told to
    saveList(listOf(5, in));
    put(g_mods + L"Stuck.asi", bad("1"));
    {
        const Handle hold(CreateFileW((g_mods + L"Stuck.asi").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
        start(opts());
        CHECK(until([] { const auto v = found(); return v.size() == 1 && v[0].state == State::Stuck && v[0].why == Why::InUse; }), "it can't be moved");
        fresh(nullptr);
    }
    { std::lock_guard<std::mutex> lk(g_mx); }
    DeleteFileW((g_mods + L"Stuck.asi").c_str());
    start(opts());
    CHECK(until(idle) && found().size() == 1 && found()[0].state == State::RanOnly, "deleted by the player: not said to be there any more");

    // ---- a bad plugin that unloads itself in the middle of a check
    fresh(L"leaves");
    saveList(listOf(5, {{dllA}, {bad("1")}}));
    put(g_mods + L"Bad.asi", bad("1"));
    put(g_dir + L"leaves\\ViceHook\\1-1\\Leaves.asi", dllA);
    g_looks = 0;
    g_leaves = LoadLibraryW((g_dir + L"leaves\\ViceHook\\1-1\\Leaves.asi").c_str());
    CHECK(g_leaves != nullptr, "the harmless plugin runs");
    start(opts());
    CHECK(until([] { return moved("Bad.asi") && of(found(), "Leaves.asi"); }), "a module that goes away during the check: no crash, and it's said");
    g_leaves = nullptr;

    // ---- two copies of Kerosene at work on one folder: every file in the quarantine keeps its record
    for (int round = 1; round <= 3; ++round) {
        fresh(L"two");
        sh(L"rd /s /q \"" + g_dir + L"two\"");
        mk(g_mods);
        saveList(listOf(5, in));
        for (int i = 0; i < 100; ++i) put(g_mods + util::toWide(util::fmt("b%d.asi", i)), bad(std::to_string(1 + i % 3)));
        HMODULE copy[2];
        for (int i = 0; i < 2; ++i) {
            const std::wstring to = g_dir + util::toWide(util::fmt("copy%d.dll", i));
            CopyFileW((g_dir + L"..\\blocklist_plugin.dll").c_str(), to.c_str(), FALSE);
            copy[i] = LoadLibraryW(to.c_str());
        }
        CHECK(copy[0] && copy[1], "two copies load");
        if (!copy[0] || !copy[1]) break;
        for (HMODULE m : copy) reinterpret_cast<void (*)(const wchar_t*, int)>(reinterpret_cast<void*>(GetProcAddress(m, "plugStartQuiet")))(g_mods.c_str(), 0);
        auto count = [&](const wchar_t* ext) {
            WIN32_FIND_DATAW d;
            int n = 0;
            const HANDLE f = FindFirstFileW((g_mods + L"Kerosene\\quarantine\\*" + ext).c_str(), &d);
            if (f == INVALID_HANDLE_VALUE) return 0;
            do ++n; while (FindNextFileW(f, &d));
            FindClose(f);
            return n;
        };
        until([&] { return count(L".quarantined") == 100; }, g_wine ? 40000 : 20000);
        for (HMODULE m : copy) reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(m, "plugStop")))();
        for (HMODULE m : copy) FreeLibrary(m);
        CHECK(count(L".quarantined") == 100 && count(L".json") == 100, "two copies, round %d: 100 files moved (%d), 100 records (%d)", round, count(L".quarantined"), count(L".json"));
    }

    // ---- one that runs at every start, from outside the mods folder
    for (int i = 1; i <= 2; ++i) {
        fresh(L"again");
        saveList(listOf(5, {{dllB}}));
        put(g_dir + L"again\\ViceHook\\1-1\\Again.asi", dllB);
        const HMODULE m = LoadLibraryW((g_dir + L"again\\ViceHook\\1-1\\Again.asi").c_str());
        start(opts());
        until(idle);
        until([] { return false; }, 200);
        CHECK(found().size() == 1 && found()[0].now && std::any_of(g_seenEvents.begin(), g_seenEvents.end(), [&](const Event& e) { return e.what == Event::Running && e.modules == std::vector<uint64_t>{uint64_t(uintptr_t(m))}; }),
              "start %d: its scripts are stopped, and there is one record (%zu)", i, found().size());
    }
}

int runOne(const std::string& g) {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    std::wstring n = util::toWide(g);
    std::replace(n.begin(), n.end(), L':', L'-');
    g_dir = std::wstring(tmp) + L"kerosene-blocklist-test\\" + n + L"\\";
    mk(g_dir);
    const double t = ms();
    if (g == "list") groupList();
    else if (g.compare(0, 4, "net:") == 0) groupNet(g.substr(4));
    else if (g == "files") groupFiles();
    else if (g == "watch") groupWatch();
    else if (g == "swap") groupSwap();
    else if (g == "poll") groupPoll();
    else if (g == "reload") groupReload();
    else if (g == "measure") groupMeasure();
    else if (g == "holes") groupHoles();
    else return printf("no such group: %s\n", g.c_str()), 2;
    stop(true, 5000);
    printf("%-18s %3d ok, %d failed, %.1f s\n", g.c_str(), g_ok, g_bad, (ms() - t) / 1000);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), UINT(g_bad ? 1 : 0));  // the silent server's threads
    return 0;
}
int runAll(const wchar_t* self) {
    std::vector<std::string> todo{"poll", "holes", "files", "watch", "swap", "reload", "list"};
    for (const char* c : {"good", "first-start", "silent", "trickle", "login", "404", "500", "503", "302", "cut", "huge", "refused", "no-name", "tls-garbage", "certificate", "wrong-key", "one-byte", "no-signature",
                          "replay", "same-number", "catalog"})
        todo.push_back(std::string("net:") + c);
    std::atomic<size_t> next{0};
    std::atomic<int> failed{0};
    std::mutex out;
    auto one = [&](const std::string& g) {
        SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
        HANDLE r, w;
        {
            static std::mutex mk1;  // one at a time, so no child gets another's pipe
            std::lock_guard<std::mutex> lk(mk1);
            CreatePipe(&r, &w, &sa, 1 << 16);
            SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
            STARTUPINFOW si{sizeof si};
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdOutput = si.hStdError = w;
            PROCESS_INFORMATION pi;
            std::wstring c = L"\"" + std::wstring(self) + L"\" " + util::toWide(g);
            const BOOL ok = CreateProcessW(nullptr, c.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi);
            CloseHandle(w);
            if (!ok) return void(++failed);
            CloseHandle(pi.hThread);
            w = pi.hProcess;
        }
        std::string s;
        char b[4096];
        DWORD n;
        while (ReadFile(r, b, sizeof b, &n, nullptr) && n) s.append(b, n);
        WaitForSingleObject(w, INFINITE);
        DWORD rc = 1;
        GetExitCodeProcess(w, &rc);
        CloseHandle(w), CloseHandle(r);
        std::lock_guard<std::mutex> lk(out);
        printf("%s%s", s.c_str(), rc ? util::fmt("  ^ %s: exit code %lX\n", g.c_str(), rc).c_str() : "");
        fflush(stdout);
        if (rc) ++failed;
    };
    std::vector<std::thread> t;
    for (int i = 0; i < 6; ++i) t.emplace_back([&] { for (size_t k; (k = next++) < todo.size();) one(todo[k]); });
    for (auto& x : t) x.join();
    one("measure");  // alone: nothing else runs
    printf(failed ? "%d group(s) FAILED\n" : "Every group passed.\n", failed.load());
    return failed ? 1 : 0;
}
}  // namespace
int wmain(int n, wchar_t** a) {
    setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    return n > 1 ? runOne(util::toUtf8(a[1])) : runAll(self);
}
#endif
