#include "Editor.h"
#include "Checklist.h"

#include <iterator>
#include <sstream>

namespace {
constexpr int kLongest = 65536;        // bytes in one request
}

std::optional<std::string> Editor::piece(const char *text, int at, int n) {
    if (at <= 0) pieces_.clear();
    if (!text || n <= 0 || at < 0 || size_t(at) != pieces_.size() || n > kLongest - at) { pieces_.clear(); return std::nullopt; }
    pieces_.append(text, size_t(n));
    const auto end = pieces_.find("\n.\n");
    if (end == std::string::npos) return std::nullopt;
    std::string whole = pieces_.substr(0, end);
    pieces_.clear();
    return whole;
}

Editor::Request Editor::split(std::string what) {
    while (!what.empty() && (what.back() == '\0' || what.back() == '\n')) what.pop_back();
    Request r;
    const auto line = what.find('\n');
    std::istringstream first(what.substr(0, line));
    if (line != std::string::npos) r.more = what.substr(line + 1);
    first >> r.word;
    std::getline(first, r.rest);
    if (!r.rest.empty() && r.rest[0] == ' ') r.rest.erase(0, 1);
    r.what = std::move(what);
    return r;
}

void Editor::ask(const std::string &request) {
    std::istringstream in(request);
    int id = 0, revision = -1;
    std::string given, line;
    in >> id >> revision >> given;
    if (!keys_.opens(given)) { hangar_.log("a change without the right key was refused"); return; }
    std::getline(in, line);
    Request r = split(std::string(std::istreambuf_iterator<char>(in), {}));
    r.revision = revision;
    id_ = id;
    came_ = {};
    if (!place(r) && !find(r) && !phone(r) && !files(r)) change(r);
    left_ = session_.revision();
    touch();
}

bool Editor::place(const Request &r) {
    if (r.word == "pick") {
        if (cockpit_.headset()) came_.error = "Take the headset off for this: it needs clicks on the screen.";
        else if (!cockpit_.inside()) came_.error = "Go to the 3D cockpit first.";
        else pick_.start(r.rest);
    } else if (r.word == "pick_click") {
        double x = 0.5, y = 0.5;
        std::istringstream(r.rest) >> x >> y;
        hooks_.click(x, y);
    } else if (r.word == "pick_end") hooks_.endPick();
    else return false;
    return true;
}

bool Editor::find(const Request &r) {
    if (r.word == "watch") finder_.start(r.rest, cockpit_.now());
    else if (r.word == "watch_set") finder_.read(true, cockpit_.now());
    else if (r.word == "watch_back") finder_.read(false, cockpit_.now());
    else if (r.word == "watch_end") finder_.stop();
    else return false;
    return true;
}

bool Editor::phone(const Request &r) {
    if (r.word == "phone") hooks_.setPhone(r.rest == "2" ? 2 : r.rest == "1");
    else if (r.word == "phone_code") hooks_.newPhoneCode();
    else return false;
    return true;
}

bool Editor::files(const Request &r) {
    if (r.word == "files") session_.listFiles();
    else if (r.word == "use") came_ = session_.use(r.rest);
    else if (r.word == "liveries") session_.askLiveries(r.rest);
    else if (r.word == "link" || r.word == "unlink") came_ = session_.link(r.rest, r.more, r.word == "link");
    else if (r.word == "others") came_ = session_.useForOthers(r.rest);
    else if (r.word == "undo_links") session_.takeBackLinks();
    else if (r.word == "create") came_ = session_.create(readOrder(r.rest, r.more));
    else return false;
    return true;
}

// These have numbers of items in them, which mean something else in another revision.
void Editor::change(const Request &r) {
    if (r.revision != session_.revision()) came_.error = "The checklist changed in the meantime. Please do that once more.";
    else if (r.word == "undo") came_ = session_.takeBack();
    else came_ = session_.change(r.what);
}

const std::string &Editor::state() {
    const std::pair<int, int> turn{turn_, session_.turn()};
    if (made_ == turn) return state_;
    static const char *const picks[] = {"", "first", "aside", "second", "done", "missed"}, *const finds[] = {"", "quiet", "ready", "reading", "found"};
    const auto n = [](auto v) { return std::to_string(v); };
    const auto more = [](const std::string &s) { return s.empty() ? s : "," + s; };
    const Overview &lists = session_.overview();
    const Imported &made = session_.made();
    state_ = "{\"id\":" + n(id_) + ",\"revision\":" + n(left_) + ",\"error\":" + ::quoted(came_.error) + ",\"section\":" + n(came_.section) + ",\"item\":" + n(came_.item) +
        ",\"undo\":" + n(session_.steps()) + ",\"pick\":{\"step\":\"" + picks[int(pick_.state())] + "\"" + more(pick_.found()) +
        "},\"watch\":{\"step\":\"" + finds[int(finder_.state())] + "\",\"again\":" + (finder_.again() ? "true" : "false") + more(finder_.found()) +
        "},\"files\":" + lists.files() + ",\"others\":" + lists.others() + ",\"liveries\":" + lists.liveries() + ",\"undo_links\":" + n(session_.linkSteps()) +
        ",\"made\":[" + n(made.items) + "," + n(made.linked) + "," + n(made.left) + "]}";
    made_ = turn;
    return state_;
}
