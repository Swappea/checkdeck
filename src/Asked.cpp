#include "Asked.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <random>

namespace {

constexpr size_t kLongestAsked = 8192;          // a request, with the browser's own headers
constexpr size_t kLongestBody = 64;

const char *const kNumbers[] = {"current", "look_at", "section", "choice", "toggle", "reset_section", "settings/self_tick", "settings/look_back_seconds", "settings/auto_next"};
const char *const kKeys[] = {"next", "next_and_look", "back", "look", "item/next", "item/previous", "item/look_back", "section/next", "section/previous", "section/reset", "checklist/reset", "checklist/change", "checklist/stay"};

} // namespace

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
