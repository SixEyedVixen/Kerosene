// Kerosene - one HTTPS GET (0.13.5): the update check (updates.cpp) and the Workshop share it.
//
// Windows' own WinHTTP, nothing bundled: HTTPS only (port 443, TLS by Windows), the system's proxy settings, redirects
// never followed, a User-Agent that names Kerosene, its version and what the request is for. Every step has a timeout,
// the answer is cut off at a size the caller sets, and a cancel flag is checked between reads. A body can stream straight
// into a file (a download) and is hashed with SHA-256 on the way, so the caller can check it without reading it again.
// Blocking: background threads only, never the game's. Nothing here starts a process or loads anything.
//
// The simulator has no network: KEROSENE_SIM_NET_ROOT is a folder standing in for the web (<root>/<host>/<path>), with an
// ETag of the file's SHA-256 (If-None-Match answers 304), and KEROSENE_SIM_NET_OFFLINE=1 makes every request fail.
#include "workshop.h"
#include "version.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

#if defined(_WIN32) && defined(_MSC_VER)
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#endif

namespace net {
std::wstring userAgent(const char* purpose) {
    return util::toWide(util::fmt("Kerosene/%s (%s; https://kerosene.gg)", KEROSENE_VERSION_STRING, purpose ? purpose : "kerosene"));
}

namespace {
// Where a download goes until it's whole: the body is written to <saveTo>.part, then renamed (a cut-off download never
// sits under the real name).
struct Sink {
    FILE* f = nullptr;
    std::wstring part;
    bool open(const std::wstring& to) {
        part = to + L".part";
        f = _wfopen(part.c_str(), L"wb");
        return f != nullptr;
    }
    bool write(const void* p, size_t n) { return fwrite(p, 1, n, f) == n; }
    bool finish(const std::wstring& to) {
        const bool ok = fflush(f) == 0;
        fclose(f);
        f = nullptr;
        if (!ok) {
            DeleteFileW(part.c_str());
            return false;
        }
        DeleteFileW(to.c_str());
        return MoveFileW(part.c_str(), to.c_str()) != 0;
    }
    void drop() {
        if (f) fclose(f);
        f = nullptr;
        if (!part.empty()) DeleteFileW(part.c_str());
    }
};
}  // namespace

void Stop::now() {
    std::lock_guard<std::mutex> lk(m);
    stopped = true;
#if defined(_WIN32) && defined(_MSC_VER)
    // A call waiting on it comes back with an error. Not WinHTTP's asynchronous way: that calls back into this module, maybe
    // while it unloads. Only while a call waits: a handle closed between two calls may be somebody else's request by the next.
    if (request && busy) {
        WinHttpCloseHandle(static_cast<HINTERNET>(request));
        request = nullptr;
    }
#endif
}

#if defined(_WIN32) && defined(_MSC_VER)
namespace {
void CALLBACK tooLong(PTP_CALLBACK_INSTANCE, void* stop, PTP_TIMER) { static_cast<Stop*>(stop)->now(); }
// The request's whole time (Request::totalMs). Each WinHTTP timeout is for one step, so a server that sends a byte now and
// then would never run into one.
struct Limit {
    PTP_TIMER timer = nullptr;
    Limit(Stop* s, int ms) {
        if (!s || ms <= 0 || !(timer = CreateThreadpoolTimer(&tooLong, s, nullptr))) return;
        ULARGE_INTEGER due;
        due.QuadPart = ULONGLONG(-(LONGLONG(ms) * 10000));
        FILETIME t{due.LowPart, due.HighPart};
        SetThreadpoolTimer(timer, &t, 0, 0);
    }
    ~Limit() {
        if (!timer) return;
        SetThreadpoolTimer(timer, nullptr, 0, 0);
        WaitForThreadpoolTimerCallbacks(timer, TRUE);
        CloseThreadpoolTimer(timer);
    }
};
}  // namespace

bool fetch(const Request& r, Answer* a) {
    *a = Answer{};
    Stop own;
    Stop* const stop = r.stop ? r.stop : r.totalMs > 0 ? &own : nullptr;
    const Limit limit(stop, r.totalMs);
    const std::wstring agent = userAgent(r.purpose);
    HINTERNET s = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);  // before Windows 8.1
    if (!s) {
        a->error = util::fmt("WinHTTP couldn't start (error %lu)", GetLastError());
        return false;
    }
    const int read = r.readTimeoutMs > 0 ? r.readTimeoutMs : 15000, step = stop ? std::min(4000, read) : 4000;
    WinHttpSetTimeouts(s, step, step, step, read);
    bool ok = false;
    // Around each call that waits. False: stopped already.
    auto enter = [stop] {
        if (!stop) return true;
        std::lock_guard<std::mutex> lk(stop->m);
        return stop->busy = !stop->stopped;
    };
    auto leave = [stop](BOOL done) {
        if (!stop) return done != FALSE;
        const DWORD error = GetLastError();
        {
            std::lock_guard<std::mutex> lk(stop->m);
            stop->busy = false;
        }
        SetLastError(error);
        return done != FALSE;
    };
    Sink sink;
    wcrypto::Sha256 sha;
    HINTERNET c = WinHttpConnect(s, r.host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET q = c ? WinHttpOpenRequest(c, L"GET", r.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (!q) a->error = util::fmt("couldn't open the request (error %lu)", GetLastError());
    if (q && stop) {
        std::lock_guard<std::mutex> lk(stop->m);
        if (stop->stopped) {
            WinHttpCloseHandle(q);
            q = nullptr;
            a->error = "stopped";
        } else {
            stop->request = q;
        }
    }
    if (q) {
        DWORD noRedirect = WINHTTP_DISABLE_REDIRECTS | (r.plain ? WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION : 0);
        WinHttpSetOption(q, WINHTTP_OPTION_DISABLE_FEATURE, &noRedirect, sizeof noRedirect);
        if (stop) {  // the first answer has a limit of its own, a minute and a half if nobody sets it
            DWORD first = DWORD(read);
            WinHttpSetOption(q, WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT, &first, sizeof first);
        }
        std::wstring headers = L"Accept: " + util::toWide(r.accept ? r.accept : "*/*") + L"\r\n";
        if (!r.etag.empty()) headers += L"If-None-Match: " + util::toWide(r.etag) + L"\r\n";
        if (!enter() || !leave(WinHttpSendRequest(q, headers.c_str(), DWORD(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) || !enter() || !leave(WinHttpReceiveResponse(q, nullptr))) {
            a->error = util::fmt("no answer (error %lu)", GetLastError());
        } else {
            DWORD code = 0, size = sizeof code;
            WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
            a->status = int(code);
            wchar_t text[512] = {};
            DWORD textSize = sizeof text;
            if (WinHttpQueryHeaders(q, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, text, &textSize, WINHTTP_NO_HEADER_INDEX))
                a->location = util::toUtf8(text);
            textSize = sizeof text;
            text[0] = 0;
            if (WinHttpQueryHeaders(q, WINHTTP_QUERY_ETAG, WINHTTP_HEADER_NAME_BY_INDEX, text, &textSize, WINHTTP_NO_HEADER_INDEX))
                a->etag = util::toUtf8(text);
            DWORD length = 0;
            size = sizeof length;
            const bool hasLength = WinHttpQueryHeaders(q, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                                       &length, &size, WINHTTP_NO_HEADER_INDEX) != FALSE;
            const bool body = a->status == 200;  // only a 200's body is wanted (a 304 has none; errors aren't kept)
            if (body && hasLength && uint64_t(length) > r.maxBytes) {
                a->error = util::fmt("the answer is %lu bytes, more than the %llu allowed", length, (unsigned long long)r.maxBytes);
            } else if (body && !r.saveTo.empty() && !sink.open(r.saveTo)) {
                a->error = "couldn't write the download (the disk, or its folder)";
            } else {
                ok = true;
                // On the heap, never the stack: the update check's thread has a small one (0.13.5's first build overflowed it).
                std::vector<char> chunk(65536);
                char* buf = chunk.data();
                while (body) {
                    if (r.cancel && r.cancel->load()) {
                        a->error = "cancelled";
                        ok = false;
                        break;
                    }
                    DWORD got = 0, most = DWORD(chunk.size());
                    if (stop) {  // only what is there: under Wine closing the handle doesn't end a read that waits for more
                        if (!enter()) break;
                        if (!leave(WinHttpQueryDataAvailable(q, &most))) {
                            a->error = util::fmt("the answer was cut off (error %lu)", GetLastError());
                            ok = false;
                            break;
                        }
                        if (!most) break;
                        most = std::min(most, DWORD(chunk.size()));
                    }
                    if (!enter()) break;
                    if (!leave(WinHttpReadData(q, buf, most, &got))) {
                        a->error = util::fmt("the answer was cut off (error %lu)", GetLastError());
                        ok = false;
                        break;
                    }
                    if (!got) break;
                    a->bytes += got;
                    if (a->bytes > r.maxBytes) {
                        a->error = util::fmt("the answer is longer than the %llu bytes allowed", (unsigned long long)r.maxBytes);
                        ok = false;
                        break;
                    }
                    sha.update(buf, got);
                    if (sink.f) {
                        if (!sink.write(buf, got)) {
                            a->error = "couldn't write the download (is the disk full?)";
                            ok = false;
                            break;
                        }
                    } else {
                        a->body.append(buf, got);
                    }
                    if (r.progress) r.progress->store(a->bytes);
                }
                if (ok && hasLength && body && a->bytes != length) {
                    a->error = "the answer was shorter than it said";
                    ok = false;
                }
            }
        }
    }
    if (q && stop) {
        std::lock_guard<std::mutex> lk(stop->m);
        if (!stop->request) q = nullptr;  // closed by Stop::now
        if (stop->stopped) {              // what came may be cut off anywhere
            ok = false;
            a->error = "stopped, or it took too long";
        }
        stop->request = nullptr;
    }
    if (q) WinHttpCloseHandle(q);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    sha.final(a->sha256);
    if (sink.f) {
        if (ok) {
            if (!sink.finish(r.saveTo)) {
                a->error = "couldn't finish writing the download";
                ok = false;
            }
        } else {
            sink.drop();
        }
    }
    return ok;
}
#else
// The simulator's web: files under KEROSENE_SIM_NET_ROOT.
bool fetch(const Request& r, Answer* a) {
    *a = Answer{};
    const char* root = getenv("KEROSENE_SIM_NET_ROOT");
    if (getenv("KEROSENE_SIM_NET_OFFLINE") || !root || !*root) {
        a->error = "offline (simulator)";
        return false;
    }
    const std::string path = std::string(root) + "/" + util::toUtf8(r.host) + util::toUtf8(r.path);
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        a->status = 404;
        return true;
    }
    std::string data;
    std::vector<char> buf(65536);
    for (size_t got; (got = fread(buf.data(), 1, buf.size(), f)) > 0;) data.append(buf.data(), got);
    fclose(f);
    uint8_t h[32];
    wcrypto::sha256(data.data(), data.size(), h);
    const std::string etag = "\"" + wcrypto::hex(h, 8) + "\"";
    if (!r.etag.empty() && r.etag == etag) {
        a->status = 304;
        a->etag = etag;
        return true;
    }
    a->status = 200;
    a->etag = etag;
    if (data.size() > r.maxBytes) {
        a->error = util::fmt("the answer is longer than the %llu bytes allowed", (unsigned long long)r.maxBytes);
        return false;
    }
    if (r.cancel && r.cancel->load()) {
        a->error = "cancelled";
        return false;
    }
    a->bytes = data.size();
    memcpy(a->sha256, h, sizeof h);
    if (r.progress) r.progress->store(a->bytes);
    if (r.saveTo.empty()) {
        a->body = std::move(data);
        return true;
    }
    Sink sink;
    if (!sink.open(r.saveTo) || !sink.write(data.data(), data.size()) || !sink.finish(r.saveTo)) {
        sink.drop();
        a->error = "couldn't write the download";
        return false;
    }
    return true;
}
#endif
}  // namespace net
