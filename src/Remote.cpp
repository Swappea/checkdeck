#include "Remote.h"
#include "Checklist.h"
#include "Files.h"

#include <array>
#include <utility>
#include <vector>

Page readPage(const std::filesystem::path &page, const std::filesystem::path &fonts) {
    const std::string html = "text/html; charset=utf-8", css = "text/css; charset=utf-8", js = "text/javascript; charset=utf-8";
    const std::vector<std::array<std::string, 3>> files = {{"/", "index.html", html}, {"/app.css", "app.css", css}, {"/typing.js", "typing.js", js},
        {"/edit.js", "edit.js", js}, {"/app.js", "app.js", js}, {"/link.js", "remote.js", js}};      // out there the line goes to us, not to X-Plane
    Page p;
    for (const auto &f : files) p[f[0]] = {f[2], slurp(page / f[1])};
    for (const char *f : {"Roboto-Regular", "Roboto-Bold", "RobotoCondensed-Regular"}) {
        std::string data = slurp(fonts / (std::string(f) + ".ttf"));
        if (!data.empty()) p["/fonts/" + std::string(f) + ".ttf"] = {"font/ttf", std::move(data)};
    }
    return p;
}

void Remote::start() {
    phone_.stop();
    if (!settings_.phone || !keys_.codeCounts()) return;
    if (!phone_.start(settings_.phone == 2, keys_.code(), hooks_.page())) { hangar_.log("could not start the page for a phone"); return; }
    hangar_.log(settings_.phone == 2 ? "the checklist can be opened in the home network" : "the checklist can be opened in a browser on this PC");
}

void Remote::set(int v) {
    settings_.phone = v && (keys_.codeCounts() || keys_.newCode()) ? v : 0;
    hangar_.saveSettings();
    start();
    hooks_.newAddress();
}

void Remote::newCode() {
    if (!keys_.newCode()) { set(0); return; }
    start();
    hooks_.newAddress();
}

void Remote::everyFrame() {
    if (!phone_.on()) return;
    for (const auto &p : phone_.pressed()) take(p);
    if (told_ != session_.revision()) { told_ = session_.revision(); phone_.tell("list", session_.json().empty() ? "null" : session_.json()); }
    phone_.tell("state", state());
}

// Phone.h only lets through what is on its list.
void Remote::take(const Pressed &p) {
    if (p.of != session_.revision() && p.name.compare(0, 9, "settings/") != 0) return;       // pressed in a checklist that is gone: it would tick something else
    if (p.number) hooks_.write(p.name, p.value); else hooks_.press(p.name);
}

// The names are those of our datarefs: the page reads both the same way.
std::string Remote::state() const {
    const auto n = [](int v) { return std::to_string(v); };
    const auto all = [&](const std::vector<int> &v) {
        std::string s = "[";
        for (int i : v) s += (s.size() > 1 ? "," : "") + n(i);
        return s + "]";
    };
    const int current = list_.current();
    const bool hasView = current >= 0 && !list_.profile().items[size_t(current)].at.empty();
    return "{\"revision\":" + n(session_.revision()) + ",\"name\":" + ::quoted(list_.profile().name) + ",\"note\":" + ::quoted(session_.note()) +
        ",\"ticks\":" + all(list_.ticks()) + ",\"met\":" + all(list_.met()) + ",\"current\":" + n(current) +
        ",\"current_has_view\":" + n(hasView) + ",\"section\":" + n(list_.sectionOf(current)) +
        ",\"choice\":" + n(list_.choice()) + ",\"look_at\":" + n(look_.on() ? look_.item() : -1) +
        ",\"settings/self_tick\":" + n(settings_.selfTick) + ",\"settings/look_back_seconds\":" + n(settings_.lookBack) +
        ",\"settings/auto_next\":" + n(settings_.autoNext) + ",\"livery_offer\":" + ::quoted(session_.offer()) + "}";
}
