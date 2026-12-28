#include "Offers.h"
#include "Box.h"

#include <algorithm>

namespace {

const std::string kNone;

const Item *item(const Offered &o) { return o.list.current() < 0 ? nullptr : &o.list.profile().items[size_t(o.list.current())]; }
const std::string &ofItem(const Offered &o, std::string Item::*what) {
    const Item *i = item(o);
    return i ? i->*what : kNone;
}
int sectionNow(const Offered &o) { return o.list.sectionOf(o.list.current()); }
const Section *section(const Offered &o) { return sectionNow(o) < 0 ? nullptr : &o.list.profile().sections[size_t(sectionNow(o))]; }

int inFlight(const Checklist &list, bool done) {      // items there are, or items ticked, in the checklists of this flight
    int n = 0;
    const auto &sections = list.profile().sections;
    for (size_t s = 0; s < sections.size(); ++s) if (list.inFlow(int(s))) n += done ? list.ticked(int(s)) : sections[s].count;
    return n;
}

void offerChecklist(Offers &offers, Offered &o) {
    offers.number("checkdeck/revision", [&o] { return o.session.revision(); });          // goes up when a checklist is read
    offers.text("checkdeck/version", [&o]() -> const std::string & { return o.version; });
    offers.text("checkdeck/name", [&o]() -> const std::string & { return o.list.profile().name; });
    offers.text("checkdeck/file", [&o]() -> const std::string & { return o.session.file(); });
    offers.text("checkdeck/note", [&o]() -> const std::string & { return o.session.note(); });
    offers.text("checkdeck/livery", [&o]() -> const std::string & { return o.session.livery(); });              // its folder; empty: the aircraft's own paint
    offers.text("checkdeck/livery_offer", [&o]() -> const std::string & { return o.session.offer(); });       // the name of its checklist, while the ticks in another one are in the way
    offers.text("checkdeck/livery_info", [&o]() -> const std::string & { return o.session.liveryInfo(); });
    offers.number("checkdeck/editing", [&o] { return int(o.editor.open()); }, [&o](int v) { o.editor.setOpen(v != 0); });       // the page's: no other checklist now
    offers.text("checkdeck/json", [&o]() -> const std::string & { return o.session.json(); });
    offers.text("checkdeck/links", [&o]() -> const std::string & { return o.checker.links(o.session.revision()); });
    offers.numbers("checkdeck/ticks", [&o]() -> const std::vector<int> & { return o.list.ticks(); });
    offers.numbers("checkdeck/met", [&o]() -> const std::vector<int> & { return o.list.met(); });
    offers.number("checkdeck/items", [&o] { return inFlight(o.list, false); });
    offers.number("checkdeck/items_done", [&o] { return inFlight(o.list, true); });
}

void offerItem(Offers &offers, Offered &o) {
    offers.number("checkdeck/current", [&o] { return o.list.current(); }, [&o](int i) { o.actions.goTo(i); });
    offers.text("checkdeck/current_text", [&o]() -> const std::string & { return ofItem(o, &Item::text); });
    offers.text("checkdeck/current_action", [&o]() -> const std::string & { return ofItem(o, &Item::action); });
    offers.text("checkdeck/current_panel", [&o]() -> const std::string & { return ofItem(o, &Item::panel); });
    offers.number("checkdeck/current_tick", [&o] { return item(o) ? o.list.ticks()[size_t(o.list.current())] : 0; });
    offers.number("checkdeck/current_met", [&o] { return item(o) ? o.list.met()[size_t(o.list.current())] : -1; });
    offers.number("checkdeck/current_has_view", [&o] { return int(item(o) && !item(o)->at.empty()); });
}

void offerSection(Offers &offers, Offered &o) {
    offers.number("checkdeck/section", [&o] { return sectionNow(o); }, [&o](int s) { o.actions.goToSection(s); });
    offers.text("checkdeck/section_name", [&o]() -> const std::string & { const Section *s = section(o); return s ? s->name : kNone; });
    offers.number("checkdeck/section_items", [&o] { return section(o) ? section(o)->count : 0; });
    offers.number("checkdeck/section_done", [&o] { return o.list.ticked(sectionNow(o)); });
    offers.number("checkdeck/sections", [&o] { return int(o.list.profile().sections.size()); });

    offers.number("checkdeck/choice", [&o] { return o.list.choice(); }, [&o](int i) { o.actions.choose(i); });
    offers.text("checkdeck/choice_name", [&o]() -> const std::string & {
        const auto &all = o.list.profile().choices;
        return o.list.choice() < int(all.size()) ? all[size_t(o.list.choice())] : kNone;
    });
}

void offerWindow(Offers &offers, Offered &o) {
    // Write an item's number to look at it, -1 to look back.
    offers.number("checkdeck/look_at", [&o] { return o.look.on() ? o.look.item() : -1; }, [&o](int i) { o.actions.look(i); });
    offers.number("checkdeck/window_open", [&o] { return int(o.window.shown()); }, [&o](int v) { o.window.show(v != 0); });
    offers.number("checkdeck/window_popped_out", [&o] { return int(o.window.isOutside()); });
    offers.number("checkdeck/window_own_frame", [&o] { return int(o.window.movable()); });
    offers.number("checkdeck/window_drag", [&o] { return o.window.hold(); }, [&o](int v) { o.window.drag(std::clamp(v, int(Drop), int(Left))); });
    offers.number("checkdeck/keyboard", [&o] { return int(o.window.hasKeys()); }, [&o](int v) { o.window.takeKeys(v != 0); });
    offers.text("checkdeck/edit_state", [&o]() -> const std::string & { return o.editor.state(); });
    offers.written("checkdeck/edit", [&o](const char *text, int at, int n) {        // see Editor.h
        if (const auto request = o.editor.piece(text, at, n)) o.editor.ask(*request);
    });
    offers.number("checkdeck/ring_shape", [] { return 0; });               // for ring.obj, which gets its number another way
}

void offerRest(Offers &offers, Offered &o) {
    // Write only: they do something once and read -1.
    offers.number("checkdeck/toggle", [] { return -1; }, [&o](int i) { o.actions.toggle(i); });
    offers.number("checkdeck/reset_section", [] { return -1; }, [&o](int s) { o.actions.resetSection(s); });
    for (int i = 0; i < kPilotSettings; ++i) {       // the window's place is ours alone
        const Setting &s = kSettings[i];
        offers.number(std::string("checkdeck/settings/") + s.name, [&o, &s] { return o.settings.*s.value; }, [&o, &s](int v) { o.actions.set(s, v); });
    }
}

} // namespace

void offerAll(Offers &offers, Offered &o) {
    offerChecklist(offers, o);
    offerItem(offers, o);
    offerSection(offers, o);
    offerWindow(offers, o);
    offerRest(offers, o);
}
