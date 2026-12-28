#include "Phone.h"

#include <algorithm>
#include <chrono>
#include <deque>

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

constexpr size_t kMostGuests = 24;              // connections at a time
constexpr size_t kMostWaiting = 64;             // presses X-Plane has not taken yet
constexpr size_t kFarBehind = 16 << 20;         // bytes a reader has not taken: it is gone
constexpr int kPort = 8790, kPorts = 10;
constexpr int kWrongCodes = 10;                 // a minute, from one address

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

constexpr const char *kText = "text/plain; charset=utf-8";

std::string reply(const char *status, const std::string &type, const std::string &body, bool goesOn = false) {
    std::string out = std::string("HTTP/1.1 ") + status + "\r\nContent-Type: " + type + "\r\n";
    if (!goesOn) out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    // No Access-Control-Allow-Origin: no other web page may read us or send the code.
    return out + "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
        "Cross-Origin-Resource-Policy: same-origin\r\nContent-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self'; font-src 'self'; "
        "connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n\r\n" + body;
}

struct Guest {
    Socket s = kNone;
    uint32_t from = 0;
    double since = 0, spoke = 0;
    std::string in, out;
    bool reads = false, last = false;           // follows the checklist; or goes when all is sent
    std::map<std::string, int> has;             // the turn of each kind it was sent
};

// Which of this PC's addresses the others see: the one it would send from. Nothing is sent.
std::string ownAddress() {
    std::string own = "127.0.0.1";
    const Socket s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == kNone) return own;
    sockaddr_in away{}, me{};
    away.sin_family = AF_INET;
    away.sin_port = htons(9);
    away.sin_addr.s_addr = htonl(0xC0000201);           // 192.0.2.1, which is nobody's
    socklen_t size = sizeof me;
    char text[INET_ADDRSTRLEN] = "";
    if (connect(s, reinterpret_cast<sockaddr *>(&away), sizeof away) == 0 &&
        getsockname(s, reinterpret_cast<sockaddr *>(&me), &size) == 0 && inet_ntop(AF_INET, &me.sin_addr, text, sizeof text)) own = text;
    shut(s);
    return own;
}

// The revision that was on show, or -1 when it does not say one that can be.
int revisionOf(const Asked &a) {
    const auto of = a.headers.find("x-checkdeck-revision");
    if (of == a.headers.end() || of->second.empty() || of->second.size() >= 10 || of->second.find_first_not_of("0123456789") != std::string::npos) return -1;
    return std::stoi(of->second);
}

} // namespace

// The server: all of it runs on the thread, but for open().
struct Phone::Work {
    Work(Board &b, std::string c, Page p) : board(b), code(std::move(c)), page(std::move(p)) {}
    Work(const Work &) = delete;
    Work &operator=(const Work &) = delete;
    ~Work() {
        for (auto &g : guests) shut(g.s);
        if (door != kNone) shut(door);
#ifdef _WIN32
        WSACleanup();
#endif
    }
    int open(bool network);             // the port, 0: none to be had
    void run(const std::atomic<bool> &leave);

  private:
    void serve(Guest &g, short events, double t);
    bool hear(Guest &g);                // false: gone
    bool say(Guest &g);
    void follow(Guest &g, double t);
    void letIn(double t);
    void answer(Guest &g, const Asked &a);
    bool mayCome(Guest &g, const Asked &a);         // it has the code; if not, it was told so
    void press(Guest &g, const Asked &a);

    Board &board;
    std::string code;
    Page page;
    Socket door = kNone;
    std::deque<Guest> guests;
    std::map<uint32_t, std::pair<int, double>> wrong;       // wrong codes from an address, and since when
};

int Phone::Work::open(bool network) {
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(network ? INADDR_ANY : INADDR_LOOPBACK);
    for (int port = kPort; port < kPort + kPorts; ++port) {
        door = socket(AF_INET, SOCK_STREAM, 0);
        if (door == kNone) return 0;
        int on = 1;
#ifdef _WIN32
        setsockopt(door, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char *>(&on), sizeof on);     // nobody else beside us
        SetHandleInformation(reinterpret_cast<HANDLE>(door), HANDLE_FLAG_INHERIT, 0);
#else
        setsockopt(door, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#endif
        at.sin_port = htons(uint16_t(port));
        if (bind(door, reinterpret_cast<sockaddr *>(&at), sizeof at) == 0 && listen(door, 8) == 0 && dontWait(door)) return port;
        shut(door);
        door = kNone;
    }
    return 0;
}

bool Phone::Work::mayCome(Guest &g, const Asked &a) {
    const double t = now();
    for (auto it = wrong.begin(); it != wrong.end();) it = t - it->second.second > 60 ? wrong.erase(it) : std::next(it);
    const auto missed = wrong.find(g.from);
    if ((missed != wrong.end() && missed->second.first >= kWrongCodes) || wrong.size() > 200) {
        g.out += reply("429 Too Many Requests", kText, "Too many wrong codes. Wait a minute.");
        return false;
    }
    const auto given = a.headers.find("x-checkdeck-code");
    if (given != a.headers.end() && sameCode(given->second, code)) return true;
    if (given != a.headers.end() && !given->second.empty()) {
        auto &m = wrong[g.from];
        if (!m.first++) m.second = t;
    }
    g.out += reply("401 Unauthorized", kText, "The code is needed.");
    return false;
}

void Phone::Work::press(Guest &g, const Asked &a) {
    Pressed p;
    const bool known = readPressed(a.body, p);
    p.of = revisionOf(a);
    if (!known || p.of < 0) { g.out += reply("400 Bad Request", kText, "CheckDeck does not take that from here."); return; }
    {
        const std::lock_guard<std::mutex> lock(board.both);
        if (board.heard.size() < kMostWaiting) board.heard.push_back(p);
    }
    g.out += reply("200 OK", kText, "");
}

void Phone::Work::answer(Guest &g, const Asked &a) {
    g.last = true;
    if (!ownHost(a)) { g.out += reply("403 Forbidden", kText, "Open this page with the address CheckDeck shows."); return; }
    const auto file = page.find(a.path);
    if (a.method == "GET" && file != page.end()) { g.out += reply("200 OK", file->second.type, file->second.text); return; }
    const bool live = a.method == "GET" && a.path == "/live", pressed = a.method == "POST" && a.path == "/do";
    if (!live && !pressed) { g.out += reply("404 Not Found", kText, "Nothing here."); return; }
    if (!mayCome(g, a)) return;
    if (pressed) { press(g, a); return; }
    g.out += reply("200 OK", "application/x-ndjson", "", true);
    g.reads = true;
    g.last = false;
}

bool Phone::Work::hear(Guest &g) {
    char some[4096];
    const auto n = recv(g.s, some, sizeof some, 0);
    if (n == 0 || (n < 0 && !later())) return false;
    if (n < 0 || g.reads || g.last) return true;        // whoever follows has nothing more to say
    g.in.append(some, size_t(n));
    Asked a;
    size_t used = 0;
    const Reading r = readAsked(g.in, a, used);
    if (r == Reading::Done) answer(g, a);
    else if (r == Reading::Bad) { g.out += reply("400 Bad Request", kText, "What was that?"); g.last = true; }
    return true;
}

// What the checklist says now, if it is not what it was told last, and now and then a sign that we are still here.
void Phone::Work::follow(Guest &g, double t) {
    {
        const std::lock_guard<std::mutex> lock(board.both);
        for (const auto &k : board.told) {
            const int turn = board.turn[k.first];
            if (g.has[k.first] == turn) continue;
            g.has[k.first] = turn;
            g.out += "{\"" + k.first + "\":" + k.second + "}\n";
            g.spoke = t;
        }
    }
    if (t - g.spoke > 5) { g.out += "\n"; g.spoke = t; }
}

bool Phone::Work::say(Guest &g) {
    if (g.out.empty()) return true;
    const auto n = send(g.s, g.out.data(), int(std::min<size_t>(g.out.size(), 1 << 16)), kSend);
    if (n > 0) g.out.erase(0, size_t(n));
    return n >= 0 || later();
}

void Phone::Work::serve(Guest &g, short events, double t) {
    bool there = !(events & (POLLERR | POLLNVAL));
    if (there && events & (POLLIN | POLLHUP)) there = hear(g);
    if (there && g.reads) follow(g, t);
    there = there && say(g);
    const bool slow = !g.reads && t - g.since > 15;
    if (there && !slow && g.out.size() <= kFarBehind && !(g.last && g.out.empty())) return;
    shut(g.s);
    g.s = kNone;
}

void Phone::Work::letIn(double t) {
    sockaddr_in from{};
    socklen_t size = sizeof from;
    Guest g;
    g.s = accept(door, reinterpret_cast<sockaddr *>(&from), &size);
    if (g.s == kNone) return;
    g.from = ntohl(from.sin_addr.s_addr);
    g.since = g.spoke = t;
#ifdef SO_NOSIGPIPE
    int on = 1;
    setsockopt(g.s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
    if (!isHome(g.from) || guests.size() >= kMostGuests || !dontWait(g.s)) shut(g.s);
    else guests.push_back(std::move(g));
}

void Phone::Work::run(const std::atomic<bool> &leave) {
    while (!leave) {
        std::vector<pollfd> f(1);
        f[0].fd = door;
        f[0].events = POLLIN;
        for (const auto &g : guests) { pollfd p{}; p.fd = g.s; p.events = short(POLLIN | (g.out.empty() ? 0 : POLLOUT)); f.push_back(p); }
        if (look(f.data(), f.size(), 50) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const double t = now();
        for (size_t i = 0; i < guests.size(); ++i) serve(guests[i], f[i + 1].revents, t);
        guests.erase(std::remove_if(guests.begin(), guests.end(), [](const Guest &g) { return g.s == kNone; }), guests.end());
        if (f[0].revents & POLLIN) letIn(t);
    }
}

Phone::Phone() = default;
Phone::~Phone() { stop(); }

bool Phone::start(bool network, const std::string &code, Page page) {
    stop();
#ifdef _WIN32
    WSADATA d;
    if (WSAStartup(MAKEWORD(2, 2), &d) != 0) return false;
#endif
    auto w = std::make_unique<Work>(board, code, std::move(page));
    const int port = w->open(network);
    if (!port) return false;
    where = (network ? ownAddress() : "127.0.0.1") + ":" + std::to_string(port);
    leave = false;
    {
        const std::lock_guard<std::mutex> lock(board.both);
        board.heard.clear();
    }
    work = std::move(w);
    thread = std::thread([this] {
        try { work->run(leave); } catch (...) { leave = true; }       // out of memory: closed, X-Plane flies on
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
    const std::lock_guard<std::mutex> lock(board.both);
    std::string &had = board.told[kind];
    if (had == json) return;
    had = json;
    ++board.turn[kind];
}

std::vector<Pressed> Phone::pressed() {
    const std::lock_guard<std::mutex> lock(board.both);
    std::vector<Pressed> out;
    out.swap(board.heard);
    return out;
}
