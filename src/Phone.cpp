#include "Phone.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <deque>
#include <random>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Socket = SOCKET;
constexpr Socket kNone = INVALID_SOCKET;
static int look(pollfd *f, size_t n, int ms) { return WSAPoll(f, ULONG(n), ms); }
static void shut(Socket s) { closesocket(s); }
static bool later() { return WSAGetLastError() == WSAEWOULDBLOCK; }
static bool dontWait(Socket s) { u_long on = 1; return ioctlsocket(s, FIONBIO, &on) == 0; }
constexpr int kSend = 0;
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
constexpr Socket kNone = -1;
static int look(pollfd *f, size_t n, int ms) { return poll(f, nfds_t(n), ms); }
static void shut(Socket s) { close(s); }
static bool later() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
static bool dontWait(Socket s) { return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0 && fcntl(s, F_SETFD, FD_CLOEXEC) == 0; }
#ifdef MSG_NOSIGNAL
constexpr int kSend = MSG_NOSIGNAL;
#else
constexpr int kSend = 0;                // macOS: SO_NOSIGPIPE, see greet()
#endif
#endif

namespace {

constexpr size_t kLongestAsked = 8192;          // a request, with the browser's own headers
constexpr size_t kLongestBody = 64;
constexpr size_t kMostGuests = 24;              // connections at a time
constexpr size_t kMostWaiting = 64;             // presses X-Plane has not taken yet
constexpr size_t kFarBehind = 16 << 20;         // bytes a reader has not taken: it is gone
constexpr int kPort = 8790, kPorts = 10;
constexpr int kWrongCodes = 10;                 // a minute, from one address

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

const char *const kNumbers[] = {"current", "look_at", "section", "choice", "toggle", "reset_section", "settings/self_tick", "settings/look_back_seconds", "settings/auto_next"};
const char *const kKeys[] = {"next", "next_and_look", "back", "look", "item/next", "item/previous", "item/look_back", "section/next", "section/previous", "section/reset", "checklist/reset", "checklist/change", "checklist/stay"};

std::string reply(const char *status, const std::string &type, const std::string &body, bool goesOn = false) {
    std::string out = std::string("HTTP/1.1 ") + status + "\r\nContent-Type: " + type + "\r\n";
    if (!goesOn) out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    // No Access-Control-Allow-Origin: no other web page may read us or send the code.
    return out + "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
        "Cross-Origin-Resource-Policy: same-origin\r\nContent-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self'; font-src 'self'; "
        "connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n\r\n" + body;
}

// The name in the address bar has to be a bare address: a web page elsewhere whose name is
// made to point here would come with its own.
bool ownHost(const Asked &a) {
    const auto h = a.headers.find("host");
    if (h == a.headers.end()) return false;
    const std::string name = h->second.substr(0, h->second.find(':'));
    if (name != "localhost" && (name.empty() || name.find_first_not_of("0123456789.") != std::string::npos)) return false;
    const auto o = a.headers.find("origin");
    return o == a.headers.end() || o->second == "http://" + h->second;
}

struct Guest {
    Socket s = kNone;
    uint32_t from = 0;
    double since = 0, spoke = 0;
    std::string in, out;
    bool reads = false, last = false;           // follows the checklist; or goes when all is sent
    std::map<std::string, int> has;             // the turn of each kind it was sent
};

} // namespace

Reading readAsked(const std::string &in, Asked &out, size_t &used) {
    const auto end = in.find("\r\n\r\n");
    if (end == std::string::npos) return in.size() > kLongestAsked ? Reading::Bad : Reading::More;
    if (end > kLongestAsked) return Reading::Bad;
    out = Asked();
    const auto first = in.find("\r\n");
    const std::string line = in.substr(0, first);
    const auto a = line.find(' '), b = line.rfind(' ');
    if (a == std::string::npos || b <= a || line.compare(b, std::string::npos, " HTTP/1.1") != 0) return Reading::Bad;
    out.method = line.substr(0, a);
    out.path = line.substr(a + 1, b - a - 1);
    for (size_t at = first + 2; at < end + 2;) {
        const auto stop = in.find("\r\n", at);
        const std::string h = in.substr(at, stop - at);
        const auto colon = h.find(':');
        if (colon == std::string::npos || colon == 0) return Reading::Bad;
        std::string name = h.substr(0, colon);
        for (auto &c : name) c = char(std::tolower((unsigned char)c));
        const auto from = h.find_first_not_of(" \t", colon + 1), to = h.find_last_not_of(" \t");
        // Twice the same one: who is right?
        if (!out.headers.emplace(name, from == std::string::npos ? "" : h.substr(from, to - from + 1)).second) return Reading::Bad;
        at = stop + 2;
    }
    size_t length = 0;
    if (out.headers.count("transfer-encoding")) return Reading::Bad;
    const auto l = out.headers.find("content-length");
    if (l != out.headers.end()) {
        if (l->second.empty() || l->second.size() > 3 || l->second.find_first_not_of("0123456789") != std::string::npos) return Reading::Bad;
        length = size_t(std::stoi(l->second));
        if (length > kLongestBody) return Reading::Bad;
    }
    if (in.size() < end + 4 + length) return Reading::More;
    out.body = in.substr(end + 4, length);
    used = end + 4 + length;
    return Reading::Done;
}

bool readPressed(const std::string &body, Pressed &out) {
    const auto space = body.find(' ');
    out = Pressed();
    out.name = body.substr(0, space);
    if (space == std::string::npos) return std::find(std::begin(kKeys), std::end(kKeys), out.name) != std::end(kKeys);
    const std::string v = body.substr(space + 1);
    const size_t sign = !v.empty() && v[0] == '-';
    if (v.size() <= sign || v.size() > 7 || v.find_first_not_of("0123456789", sign) != std::string::npos) return false;
    out.value = std::stoi(v);
    out.number = true;
    return std::find(std::begin(kNumbers), std::end(kNumbers), out.name) != std::end(kNumbers);
}

bool isHome(uint32_t a) {
    const uint32_t b = a >> 16;
    return a >> 24 == 127 || a >> 24 == 10 || b == 0xC0A8 || b == 0xA9FE || (b >= 0xAC10 && b <= 0xAC1F);
}

std::string newCode() {
    static const char letters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";       // 32: 40 bits in eight of them
    static_assert(sizeof letters == 33, "one letter for each of 32 numbers");
    std::random_device chance;
    std::string code;
    for (int i = 0; i < 8; ++i) code += std::string(i == 4 ? "-" : "") + letters[chance() & 31];
    return code;
}

bool sameCode(const std::string &given, const std::string &code) {
    std::string g, c;
    for (unsigned char x : given) if (std::isalnum(x)) g += char(std::toupper(x));
    for (unsigned char x : code) if (std::isalnum(x)) c += char(x);
    if (c.empty() || g.size() != c.size()) return false;
    int other = 0;                              // as long for a nearly right one as for a wrong one
    for (size_t i = 0; i < c.size(); ++i) other |= g[i] ^ c[i];
    return other == 0;
}

struct Phone::Work {
    Socket door = kNone;
    bool network = false;
    std::string code;
    Page page;
    std::deque<Guest> guests;
    std::map<uint32_t, std::pair<int, double>> wrong;       // wrong codes from an address, and since when
    ~Work() {
        for (auto &g : guests) shut(g.s);
        if (door != kNone) shut(door);
#ifdef _WIN32
        WSACleanup();
#endif
    }
};

Phone::Phone() = default;
Phone::~Phone() { stop(); }

bool Phone::start(bool network, const std::string &code, Page page) {
    stop();
#ifdef _WIN32
    WSADATA d;
    if (WSAStartup(MAKEWORD(2, 2), &d) != 0) return false;
#endif
    auto w = std::make_unique<Work>();
    w->network = network;
    w->code = code;
    w->page = std::move(page);
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(network ? INADDR_ANY : INADDR_LOOPBACK);
    int port = 0;
    for (int p = kPort; p < kPort + kPorts && !port; ++p) {
        w->door = socket(AF_INET, SOCK_STREAM, 0);
        if (w->door == kNone) return false;
        int on = 1;
#ifdef _WIN32
        setsockopt(w->door, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char *>(&on), sizeof on);     // nobody else beside us
        SetHandleInformation(reinterpret_cast<HANDLE>(w->door), HANDLE_FLAG_INHERIT, 0);
#else
        setsockopt(w->door, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#endif
        at.sin_port = htons(uint16_t(p));
        if (bind(w->door, reinterpret_cast<sockaddr *>(&at), sizeof at) == 0 && listen(w->door, 8) == 0 && dontWait(w->door)) port = p;
        else { shut(w->door); w->door = kNone; }
    }
    if (!port) return false;
    // Which of this PC's addresses the others see: the one it would send from. Nothing is sent.
    std::string own = "127.0.0.1";
    if (network) {
        const Socket s = socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in away{}, me{};
        away.sin_family = AF_INET;
        away.sin_port = htons(9);
        away.sin_addr.s_addr = htonl(0xC0000201);       // 192.0.2.1, which is nobody's
        socklen_t size = sizeof me;
        char text[INET_ADDRSTRLEN] = "";
        if (s != kNone && connect(s, reinterpret_cast<sockaddr *>(&away), sizeof away) == 0 &&
            getsockname(s, reinterpret_cast<sockaddr *>(&me), &size) == 0 && inet_ntop(AF_INET, &me.sin_addr, text, sizeof text)) own = text;
        if (s != kNone) shut(s);
    }
    where = own + ":" + std::to_string(port);
    leave = false;
    {
        const std::lock_guard<std::mutex> lock(both);
        heard.clear();
    }
    work = std::move(w);
    thread = std::thread([this] {
        try { run(*work); } catch (...) { leave = true; }       // out of memory: closed, X-Plane flies on
    });
    return true;
}

void Phone::stop() {
    leave = true;
    if (thread.joinable()) thread.join();
    work.reset();
    where.clear();
}

void Phone::tell(const std::string &kind, const std::string &json) {
    const std::lock_guard<std::mutex> lock(both);
    std::string &had = told[kind];
    if (had == json) return;
    had = json;
    ++turn[kind];
}

std::vector<Pressed> Phone::pressed() {
    const std::lock_guard<std::mutex> lock(both);
    std::vector<Pressed> out;
    out.swap(heard);
    return out;
}

// NOLINTNEXTLINE(readability-function-*): from before the limits
void Phone::run(Work &w) {
    const std::string text = "text/plain; charset=utf-8";

    // NOLINTNEXTLINE(readability-function-*): from before the limits
    auto answer = [&](Guest &g, const Asked &a) {
        const double t = now();
        g.last = true;
        if (!ownHost(a)) { g.out += reply("403 Forbidden", text, "Open this page with the address CheckDeck shows."); return; }
        const auto file = w.page.find(a.path);
        if (a.method == "GET" && file != w.page.end()) { g.out += reply("200 OK", file->second.type, file->second.text); return; }
        const bool live = a.method == "GET" && a.path == "/live", press = a.method == "POST" && a.path == "/do";
        if (!live && !press) { g.out += reply("404 Not Found", text, "Nothing here."); return; }
        for (auto it = w.wrong.begin(); it != w.wrong.end();) it = t - it->second.second > 60 ? w.wrong.erase(it) : std::next(it);
        const auto missed = w.wrong.find(g.from);
        if ((missed != w.wrong.end() && missed->second.first >= kWrongCodes) || w.wrong.size() > 200) { g.out += reply("429 Too Many Requests", text, "Too many wrong codes. Wait a minute."); return; }
        const auto code = a.headers.find("x-checkdeck-code");
        if (code == a.headers.end() || !sameCode(code->second, w.code)) {
            if (code != a.headers.end() && !code->second.empty()) { auto &m = w.wrong[g.from]; if (!m.first++) m.second = t; }
            g.out += reply("401 Unauthorized", text, "The code is needed.");
            return;
        }
        if (live) { g.out += reply("200 OK", "application/x-ndjson", "", true); g.reads = true; g.last = false; return; }
        Pressed p;
        const auto of = a.headers.find("x-checkdeck-revision");
        const bool good = readPressed(a.body, p) && of != a.headers.end() && !of->second.empty() && of->second.size() < 10 && of->second.find_first_not_of("0123456789") == std::string::npos;
        if (good) {
            p.of = std::stoi(of->second);
            const std::lock_guard<std::mutex> lock(both);
            if (heard.size() < kMostWaiting) heard.push_back(p);
        }
        g.out += good ? reply("200 OK", text, "") : reply("400 Bad Request", text, "CheckDeck does not take that from here.");
    };

    while (!leave) {
        std::vector<pollfd> f(1);
        f[0].fd = w.door;
        f[0].events = POLLIN;
        for (const auto &g : w.guests) { pollfd p{}; p.fd = g.s; p.events = short(POLLIN | (g.out.empty() ? 0 : POLLOUT)); f.push_back(p); }
        if (look(f.data(), f.size(), 50) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const double t = now();

        for (size_t i = 0; i < w.guests.size(); ++i) {
            Guest &g = w.guests[i];
            bool gone = f[i + 1].revents & (POLLERR | POLLNVAL);
            if (!gone && f[i + 1].revents & (POLLIN | POLLHUP)) {
                char some[4096];
                const auto n = recv(g.s, some, sizeof some, 0);
                if (n == 0 || (n < 0 && !later())) gone = true;
                else if (n > 0 && !g.reads && !g.last) {        // whoever follows has nothing more to say
                    g.in.append(some, size_t(n));
                    Asked a;
                    size_t used = 0;
                    const Reading r = readAsked(g.in, a, used);
                    if (r == Reading::Done) answer(g, a);
                    else if (r == Reading::Bad) { g.out += reply("400 Bad Request", text, "What was that?"); g.last = true; }
                }
            }
            if (g.reads) {
                const std::lock_guard<std::mutex> lock(both);
                for (const auto &k : told) if (g.has[k.first] != turn[k.first]) {
                    g.has[k.first] = turn[k.first];
                    g.out += "{\"" + k.first + "\":" + k.second + "}\n";
                    g.spoke = t;
                }
            }
            if (g.reads && t - g.spoke > 5) { g.out += "\n"; g.spoke = t; }       // still here
            if (!gone && !g.out.empty()) {
                const auto n = send(g.s, g.out.data(), int(std::min<size_t>(g.out.size(), 1 << 16)), kSend);
                if (n > 0) g.out.erase(0, size_t(n));
                else if (n < 0 && !later()) gone = true;
            }
            const bool slow = !g.reads && t - g.since > 15;
            if (gone || slow || g.out.size() > kFarBehind || (g.last && g.out.empty())) {
                shut(g.s);
                g.s = kNone;
            }
        }
        w.guests.erase(std::remove_if(w.guests.begin(), w.guests.end(), [](const Guest &g) { return g.s == kNone; }), w.guests.end());

        if (f[0].revents & POLLIN) {
            sockaddr_in from{};
            socklen_t size = sizeof from;
            Guest g;
            g.s = accept(w.door, reinterpret_cast<sockaddr *>(&from), &size);
            if (g.s == kNone) continue;
            g.from = ntohl(from.sin_addr.s_addr);
            g.since = g.spoke = t;
#ifdef SO_NOSIGPIPE
            int on = 1;
            setsockopt(g.s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
            if (!isHome(g.from) || w.guests.size() >= kMostGuests || !dontWait(g.s)) shut(g.s);
            else w.guests.push_back(std::move(g));
        }
    }
}
