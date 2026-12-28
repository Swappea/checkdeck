// The checklist on a phone: the server, asked over a real connection, and what the plugin does
// with it.
#include "MadeUpDesk.h"
#include "Phone.h"
#include "Remote.h"
#include "check.h"

#include <algorithm>
#include <chrono>
#include <functional>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

#ifdef _WIN32
using Wire = SOCKET;
void hangUp(Wire s) { closesocket(s); }
void waitAtMost(Wire s, int seconds) { const DWORD ms = DWORD(seconds) * 1000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&ms), sizeof ms); }
#else
using Wire = int;
void hangUp(Wire s) { close(s); }
void waitAtMost(Wire s, int seconds) { timeval t{}; t.tv_sec = seconds; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); }
#endif
// Says it to a running server and gives what comes back: all of it, or until "enough" is in it.
// "heard" sees what there is so far, each time more has come. Not for ever: some twenty seconds.
std::string talk(const std::string &address, const std::string &words, const std::string &enough = "", const std::function<void(const std::string &)> &heard = {}) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_port = htons(uint16_t(std::stoi(address.substr(address.find(':') + 1))));
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const Wire s = socket(AF_INET, SOCK_STREAM, 0);
    waitAtMost(s, 10);
    std::string back;
    if (connect(s, reinterpret_cast<sockaddr *>(&at), sizeof at) == 0) {
        send(s, words.data(), int(words.size()), 0);
        char some[2048];
        while ((enough.empty() || back.find(enough) == std::string::npos) && std::chrono::steady_clock::now() < until) {
            const auto n = recv(s, some, sizeof some, 0);
            if (n <= 0) break;
            back.append(some, size_t(n));
            if (heard) heard(back);
        }
    }
    hangUp(s);
    return back;
}

void phoning() {
    Asked a;
    size_t used = 0;
    CHECK(readAsked("POST /do HTTP/1.1\r\nHost: 1.2.3.4\r\nX-A:  b c \r\nContent-Length: 4\r\n\r\nnextGET", a, used) == Reading::Done);
    CHECK(a.method == "POST" && a.path == "/do" && a.headers["x-a"] == "b c" && a.body == "next" && used == 71);
    CHECK(readAsked("GET / HTTP/1.1\r\nHost: x\r\n", a, used) == Reading::More && readAsked("POST / HTTP/1.1\r\nContent-Length: 4\r\n\r\nne", a, used) == Reading::More);
    for (const char *bad : {"GET / HTTP/1.0\r\n\r\n", "GET\r\n\r\n", "\r\n\r\n", "GET / HTTP/1.1\r\nno colon\r\n\r\n", "GET / HTTP/1.1\r\n: x\r\n\r\n",
        "GET / HTTP/1.1\r\nHost: a\r\nhost: b\r\n\r\n", "POST / HTTP/1.1\r\nContent-Length: 65\r\n\r\n", "POST / HTTP/1.1\r\nContent-Length: -1\r\n\r\n",
        "POST / HTTP/1.1\r\nContent-Length: 99999999999\r\n\r\n", "POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n"})
        CHECK(readAsked(bad, a, used) == Reading::Bad);
    CHECK(readAsked(std::string(9000, 'a'), a, used) == Reading::Bad);

    Pressed p;
    CHECK(readPressed("toggle 12", p) && p.number && p.value == 12 && readPressed("look_at -1", p) && p.value == -1 && readPressed("next_and_look", p) && !p.number && readPressed("section/next", p) && readPressed("checklist/reset", p) && readPressed("settings/auto_next 1", p));
    for (const char *no : {"", " ", "edit", "edit 1", "window_open 0", "window/hide", "window/toggle", "checklist/auto_next", "window/pop_out", "checklist/reload", "checklist/self_tick", "section/", "/next", "toggle", "next 1", "toggle x", "toggle 1 2", "toggle -", "toggle 99999999", "settings/aircraft_folder_first 1", "phone 2"})
        CHECK(!readPressed(no, p));
    CHECK(isHome(0xC0A80105) && isHome(0x7F000001) && isHome(0x0A000001) && isHome(0xAC1F0001) && !isHome(0xAC200001) && !isHome(0x08080808));
    const std::string code = newCode();
    CHECK(code.size() == 9 && code[4] == '-' && code != newCode() && sameCode(code, code) && !sameCode("", code) && !sameCode("", "") && !sameCode(code.substr(0, 8), code));
    CHECK(sameCode("ab cd-ef23", "ABCD-EF23") && !sameCode("ABCD-EF24", "ABCD-EF23"));

    Phone phone;
    Page page;
    page["/"] = {"text/html", "hello"};
    CHECK(phone.start(false, "ABCD-EF23", page) && phone.on() && phone.address().compare(0, 10, "127.0.0.1:") == 0);
    if (!phone.on()) return;
    const std::string at = phone.address(), host = "Host: " + at + "\r\n", mine = host + "X-CheckDeck-Code: abcdef23\r\n";
    const auto starts = [](const std::string &s, const char *with) { return s.compare(0, std::string(with).size(), with) == 0; };
    std::string got = talk(at, "GET / HTTP/1.1\r\n" + host + "\r\n");
    CHECK(starts(got, "HTTP/1.1 200") && got.find("\r\n\r\nhello") != std::string::npos && got.find("Content-Security-Policy") != std::string::npos && got.find("Access-Control") == std::string::npos);
    CHECK(starts(talk(at, "GET /../CheckDeck.key HTTP/1.1\r\n" + mine + "\r\n"), "HTTP/1.1 404"));
    CHECK(starts(talk(at, "GET / HTTP/1.1\r\nHost: evil.example\r\n\r\n"), "HTTP/1.1 403") && starts(talk(at, "GET / HTTP/1.1\r\n\r\n"), "HTTP/1.1 403"));
    CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + "Origin: http://evil.example\r\nContent-Length: 4\r\n\r\nnext"), "HTTP/1.1 403"));
    CHECK(starts(talk(at, "GET /live HTTP/1.1\r\n" + host + "\r\n"), "HTTP/1.1 401") && starts(talk(at, "OPTIONS /do HTTP/1.1\r\n" + host + "\r\n"), "HTTP/1.1 404"));
    CHECK(starts(talk(at, "rubbish\r\n\r\n"), "HTTP/1.1 400"));
    CHECK(phone.pressed().empty());
    const std::string of = "X-CheckDeck-Revision: 7\r\n";
    CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + of + "Origin: http://" + at + "\r\nContent-Length: 8\r\n\r\ntoggle 3"), "HTTP/1.1 200"));
    CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + of + "Content-Length: 6\r\n\r\nreload"), "HTTP/1.1 400"));
    for (const char *no : {"", "X-CheckDeck-Revision: \r\n", "X-CheckDeck-Revision: -7\r\n", "X-CheckDeck-Revision: 9999999999\r\n"})       // pressed in which checklist?
        CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + no + "Content-Length: 8\r\n\r\ntoggle 4"), "HTTP/1.1 400"));
    const auto heard = phone.pressed();
    CHECK(heard.size() == 1 && heard[0].name == "toggle" && heard[0].value == 3 && heard[0].of == 7 && phone.pressed().empty());
    phone.tell("state", "{\"a\":1}");
    phone.tell("list", "null");
    CHECK(talk(at, "GET /live HTTP/1.1\r\n" + mine + "\r\n", "\"a\":1}}\n").find("{\"list\":null}\n{\"state\":{\"a\":1}}\n") != std::string::npos);
    std::string last;
    for (int i = 0; i < 11; ++i) last = talk(at, "GET /live HTTP/1.1\r\n" + host + "X-CheckDeck-Code: AAAA-AAA" + char('A' + i) + "\r\n\r\n");
    CHECK(starts(last, "HTTP/1.1 429") && starts(talk(at, "GET /live HTTP/1.1\r\n" + mine + "\r\n"), "HTTP/1.1 429"));
    phone.stop();
    CHECK(!phone.on() && phone.address().empty() && talk(at, "GET / HTTP/1.1\r\n" + host + "\r\n").empty());
    CHECK(phone.start(false, "ABCD-EF23", page));          // and again, on the same port
}

std::string pressed;
const Remote::Hooks kPressed{[] { return Page(); }, [] {}, [](const std::string &n) { pressed += n + ";"; }, [](const std::string &n, int v) { pressed += n + "=" + std::to_string(v) + ";"; }};

int pagesMade = 0, addresses = 0;

void thePhone() {
    Desk d;
    pagesMade = addresses = 0;
    Remote r(d.list, d.look, d.session, d.settings, d.keys, d.hangar, {[] { ++pagesMade; return Page{{"/", {"text/html", "x"}}}; }, [] { ++addresses; }, [](const std::string &) {}, [](const std::string &, int) {}});
    r.start();
    CHECK(!r.on() && !pagesMade);                                      // off until the pilot turns it on
    r.set(1);
    CHECK(r.on() && d.settings.phone == 1 && d.hangar.saves > 0 && addresses == 1 && has(r.address(), ":") && has(d.hangar.said, "in a browser on this PC"));
    const std::string code = d.keys.code();
    r.newCode();
    CHECK(r.on() && d.keys.code() != code && addresses == 2);
    canSave = false;
    r.newCode();
    CHECK(!r.on() && d.settings.phone == 0 && addresses == 3);         // the old code would be good again after a restart: nobody gets in
    r.set(1);
    CHECK(!r.on() && d.settings.phone == 0);
    d.settings.phone = 1;                                               // read again from a file that could not be written either
    r.start();
    CHECK(!r.on());
    canSave = true;
    r.set(1);
    CHECK(r.on() && d.settings.phone == 1 && has(keyFile, d.keys.code()));
    r.set(0);
    CHECK(!r.on() && d.settings.phone == 0);
}

// More than it keeps, a code forgotten again and again, and somebody who follows.
void muchAtOnce() {
    Phone phone;
    CHECK(phone.start(false, "ABCD-EF23", {{"/", {"text/html", "hello"}}}));
    if (!phone.on()) return;
    const std::string at = phone.address(), host = "Host: " + at + "\r\n", mine = host + "X-CheckDeck-Code: ABCD-EF23\r\n";
    CHECK(has(talk(at, "GET / HTTP/1.1\r\nHost: localhost" + at.substr(at.find(':')) + "\r\n\r\n"), "hello"));
    for (int i = 0; i < 12; ++i) CHECK(has(talk(at, "GET /live HTTP/1.1\r\n" + host + "X-CheckDeck-Code: \r\n\r\n"), "HTTP/1.1 401"));        // no guess, so never too many
    for (int i = 0; i < 70; ++i) talk(at, "POST /do HTTP/1.1\r\n" + mine + "X-CheckDeck-Revision: 1\r\nContent-Length: 9\r\n\r\ntoggle " + std::to_string(10 + i));
    const auto kept = phone.pressed();
    CHECK(kept.size() == 64);
    for (size_t i = 0; i < kept.size(); ++i) CHECK(kept[i].value == 10 + int(i));          // the first ones
    phone.tell("state", "1");
    const std::string live = talk(at, "GET /live HTTP/1.1\r\n" + mine + "\r\n", "{\"state\":3}\n", [&](const std::string &back) {
        if (has(back, "{\"state\":1}\n")) phone.tell("list", "2");
        if (has(back, "{\"list\":2}\n")) phone.tell("state", "3");
    });
    std::string said;                                                        // without the empty lines that only say "still here"
    for (char c : live.substr(std::min(live.size(), live.find("\r\n\r\n") + 4))) if (c != '\n' || (!said.empty() && said.back() != '\n')) said += c;
    CHECK(said == "{\"state\":1}\n{\"list\":2}\n{\"state\":3}\n");              // each change once
}

// All the way: from a request to the hook, and from the checklist to who listens.
void overTheWire() {
    Desk d;
    pressed.clear();
    Remote r(d.list, d.look, d.session, d.settings, d.keys, d.hangar, kPressed);
    r.set(1);
    CHECK(r.on());
    if (!r.on()) return;
    const std::string mine = "Host: " + r.address() + "\r\nX-CheckDeck-Code: " + d.keys.code() + "\r\n";
    const auto press = [&](const std::string &what, int revision) {
        talk(r.address(), "POST /do HTTP/1.1\r\n" + mine + "X-CheckDeck-Revision: " + std::to_string(revision) + "\r\nContent-Length: " + std::to_string(what.size()) + "\r\n\r\n" + what);
    };
    press("next", d.session.revision());
    press("next_and_look", d.session.revision() - 1);
    press("look_at 0", d.session.revision());
    CHECK(pressed.empty());                                             // nothing on the server's own thread
    r.everyFrame();
    CHECK(pressed == "next;look_at=0;");
    const std::string live = talk(r.address(), "GET /live HTTP/1.1\r\n" + mine + "\r\n", "\"livery_offer\":\"\"}}\n");
    CHECK(live.find("{\"list\":" + d.session.json() + "}\n") != std::string::npos && live.find("{\"state\":" + r.state() + "}\n") != std::string::npos);
    d.hangar.acf.clear();
    d.begin();
    r.everyFrame();
    CHECK(talk(r.address(), "GET /live HTTP/1.1\r\n" + mine + "\r\n", "\"livery_offer\":\"\"}}\n").find("{\"list\":null}\n") != std::string::npos);
}

void pressedOutThere() {
    Desk d;
    pressed.clear();
    Remote r(d.list, d.look, d.session, d.settings, d.keys, d.hangar, kPressed);
    const int now = d.session.revision();
    r.take({"next", 0, false, now});
    r.take({"toggle", 1, true, now});
    CHECK(pressed == "next;toggle=1;");
    r.take({"next", 0, false, now - 1});                                // in a checklist that is gone
    r.take({"toggle", 1, true, -1});
    r.take({"settings/auto_next", 1, true, now - 1});                   // these are not about one
    CHECK(pressed == "next;toggle=1;settings/auto_next=1;");
    d.set("look_at", 0);
    d.set("toggle", 1);
    std::string s = r.state();
    CHECK(has(s, "{\"revision\":" + std::to_string(now) + ",\"name\":\"Desk\",\"note\":\"\",\"ticks\":[0,1,0,0,0,0],\"met\":[-1,-1,-1,-1,-1,-1],\"current\":0,\"current_has_view\":1,\"section\":0,\"choice\":0,\"look_at\":0,"));
    CHECK(has(s, "\"settings/self_tick\":0,\"settings/look_back_seconds\":5,\"settings/auto_next\":0,\"livery_offer\":\"\"}"));
    d.set("look_at", -1);
    CHECK(has(r.state(), "\"look_at\":-1,"));
    d.hangar.acf.clear();
    d.begin();
    s = r.state();
    CHECK(has(s, "\"note\":\"No aircraft yet\",\"ticks\":[],\"met\":[],\"current\":-1,\"current_has_view\":0,\"section\":-1,"));
}

void thePage() {
    MadeUpHangar h;
    for (const char *f : {"index.html", "app.css", "app.js", "edit.js", "typing.js", "remote.js", "link.js"}) h.put(std::string("page/") + f, f);
    h.put("fonts/Roboto-Bold.ttf", "bold");
    const Page p = readPage(h.root() / "page", h.root() / "fonts");
    CHECK(p.size() == 7 && p.at("/").text == "index.html" && p.at("/link.js").text == "remote.js" && p.at("/fonts/Roboto-Bold.ttf").type == "font/ttf" && has(p.at("/app.css").type, "text/css"));
}

} // namespace

void testPhone() {
    phoning();
    thePhone();
    muchAtOnce();
    overTheWire();
    pressedOutThere();
    thePage();
}
