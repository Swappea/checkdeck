// Making and changing checklists, their sections and items in the window. Every change is saved at once, by the plugin,
// into the checklist's own file; Undo takes it back. "app" is what app.js lends us.
var CheckDeckEditor = function (app) {
  "use strict";
  var make = app.make, svg = app.svg, paint = app.paint;
  var GRIP = svg('<path d="M7 9h10M7 15h10"/>'), GO = svg('<path d="M9.5 6l6 6-6 6"/>');
  var UNDO = svg('<path d="M9 6L4.5 10.5 9 15M5 10.5h9.5a4.5 4.5 0 0 1 0 9H10"/>');
  var BIN = svg('<path d="M5 7.5h14M10 7V5h4v2M7 7.5l.8 11.5h8.4L17 7.5M10.5 11v4.5M13.5 11v4.5"/>');
  var RINGS = [["0.015", "Small"], ["", "Medium"], ["0.05", "Large"]];
  var section = 0, item = -1;            // what is being edited
  var use = null, typing = false, shelf = null, where = null;   // see listForm, linkCard, eyeCard, buildNew
  var from = "empty", called = "My checklist";                   // and these: buildNew
  var tour = false, mine = "mine";       // showing one place after the other, and where to look from then: see eyeCard
  var queue = [], busy = null, id = 1 + Math.floor(Math.random() * 1000000000);
  var rev = null;                        // the revision all numbers here belong to; null: X-Plane is not there
  var BRINGS = /^(use|link|unlink|others|undo_links|create)\b/, ASKS = /^(files|liveries|pick|pick_end|watch|watch_\w+)\b/;      // may bring another file; changes none. All else is a change to this one
  var about = "", query = "", only = false;                       // the checklist whose liveries are on show, what is searched, and buildNew: for this livery only
  var refused = 0, picked = "", picking = null, wordTimer = 0;        // picking: the item this page wants a place for
  var watching = false, relinking = false;                        // this page asked to find a switch; for an item that has a link, which stays until then

  function state() { return app.state(); }
  function edited() { return state().edit_state || { pick: {}, watch: {}, undo: 0 }; }
  function lists() { return app.sections(); }
  // The section and the item that are open, or those a request was made for: by the time it is
  // sent, another one may be open.
  function here(of) { return of ? lists()[of.section] : lists()[section] || lists()[0]; }
  function thing(of) { var s = here(of); return s && s.items[(of || { item: item }).item - s.first]; }

  // ---- asking the plugin ----

  // One at a time: the next change is worded when the last one is in, from what is saved by then.
  // "of" is the section and the item it is for.
  function ask(words, then, of) { queue.push({ words: words, then: then, of: of || { section: section, item: item } }); pump(); }
  // One after which the numbers mean something else. Until its answer is in, nothing can be pressed.
  function shift(words, then) { queue.push({ words: words, then: then, of: { section: section, item: item }, shifts: true }); still(); pump(); }
  function still() { document.querySelectorAll("#view input").forEach(function (i) { i.disabled = true; }); }
  function shifting() { return !!(busy && busy.shifts) || queue.some(function (q) { return q.shifts; }); }
  // What has to end in the plugin is asked for whatever went wrong before it.
  function end(what) { queue.push({ words: function () { return what; }, of: {}, ends: true }); pump(); }
  function clear() { queue = queue.filter(function (q) { return q.ends; }); }
  function forget() { if (busy) { clearTimeout(busy.timer); } busy = null; clear(); }
  function pump() {
    if (busy || !queue.length) { return; }
    var next = busy = queue.shift(), text = next.words(next.of);
    if (!text) { busy = null; pump(); return; }
    next.id = ++id;
    next.file = state().file;
    next.brings = BRINGS.test(text);
    next.edits = !next.brings && !ASKS.test(text);
    if (new TextEncoder().encode(text).length > 65000) { giveUp("That is too much for one change. Please use a text editor for this item."); return; }     // the plugin takes no more
    if (!app.deck().edit(id, text)) { giveUp("X-Plane is not there. That was not saved."); return; }
    next.timer = setTimeout(function () { if (busy === next) { giveUp("X-Plane did not answer. Look whether that was saved."); } }, 10000);
  }
  function giveUp(why) { forget(); refused++; word(why, true); setTimeout(app.draw); pump(); }
  // The checklist is another one than the one the numbers here were for: read again, or changed
  // somewhere else. What is typed or waiting belonged to the old one.
  function strange(why) {
    forget();
    drag = null;
    rev = state().revision;
    pump();
    var view = app.view(), f = document.activeElement;
    if (view === "edit-files" || view === "edit-new" || view === "edit-liveries") { return; }
    if (f && f.dataset && f.dataset.field) { delete f.dataset.field; delete f.dataset.dirty; }
    if (!PAGES[view]) { return; }
    DO.quiet();
    section = Math.max(0, state().section); item = -1; use = null;
    word(why || "The checklist was changed outside this window, or read again.", true);
    app.show("edit-lists");
  }
  // Called whenever the plugin has something new.
  function heard() {
    var e = edited(), now = state().revision;
    if (state().status !== "live") {
      if (queue.length || (busy && busy.edits)) { word("X-Plane went away. Your last change may not be saved: look at it when X-Plane is back.", true, false, true); }
      forget();
      queue = [];
      rev = null;
      return;
    }
    if (rev === null) { rev = now; }
    if (busy && e.id === busy.id && now >= e.revision) {
      var done = busy;
      clearTimeout(done.timer);
      busy = null;
      if (done.brings || (done.edits && !e.error)) { rev = e.revision; }                // that was us
      if (now !== rev) { strange(e.error); return; }
      if (done.shifts) { builtOf = ""; }          // a field there now may be another item's
      if (e.error) { clear(); word(e.error, true); refused++; }        // the page shows what is saved again
      else {
        if (done.shifts && e.section >= 0) { section = e.section; }
        if (done.shifts && e.item >= 0) { item = e.item; }
        if (state().file !== done.file && done.edits) { word("Saved as your own copy. The one that came with CheckDeck stays as it was."); }
        if (done.then) { done.then(done.of); }
      }
      pump();
    }
    if (!busy && now !== rev) { strange(); return; }
    var step = (e.pick || {}).step || "";
    if (step !== picked) {
      picked = step;
      if (step === "done" && picking) { var place = picking; picking = null; gotPlace(e.pick, place); }
      if (step === "missed" && picking && tour) { word("Those two clicks were not at the same place. Once more, please.", true); askPlace(); }
      else if (step === "missed" && picking) { picking = null; word("Those two clicks were not at the same place. Try again, a bit more exactly.", true); }
    }
  }

  function askPlace() { picking = { section: section, item: item }; ask(function (of) { return "pick " + (thing(of) ? thing(of).text : ""); }); }

  // keep: also where nothing is being edited
  function word(text, bad, undo, keep) {
    var w = document.getElementById("word");
    w.dataset.keep = keep ? "1" : "";
    w.textContent = "";
    w.className = bad ? "bad" : "";
    w.appendChild(make("span", "", text));
    if (undo) { w.appendChild(button("Undo", "undo")); }
    w.hidden = false;
    clearTimeout(wordTimer);
    wordTimer = setTimeout(function () { w.hidden = true; }, bad ? 9000 : 6000);
  }

  // ---- an item, as the file has it ----

  function lines(it, keys) { return (it.lines || []).filter(function (l) { return keys.indexOf(l.split(":")[0].trim().toLowerCase()) >= 0; }); }
  function without(it, keys) { return (it.lines || []).filter(function (l) { return keys.indexOf(l.split(":")[0].trim().toLowerCase()) < 0; }); }
  function value(it, key) { var l = lines(it, [key])[0]; return l ? l.slice(l.indexOf(":") + 1).trim() : ""; }
  // "|" separates the parts of an item in the file, so it cannot be in one.
  function clean(s) { return s.replace(/\|/g, "/").replace(/\s+/g, " ").trim(); }
  function itemText(it, more) {
    var parts = [it.text, it.action, it.panel].map(clean);
    while (parts.length > 1 && !parts[parts.length - 1]) { parts.pop(); }
    return parts.join(" | ") + (more || it.lines || []).map(function (l) { return "\n" + l; }).join("");
  }
  function saveLines(change, then, of) {
    ask(function (at) { var it = thing(at); return it && "item " + at.item + "\n" + itemText(it, change(it)); }, then, of);
  }

  // ---- pieces of a page ----

  function button(text, act, cls) { var b = make("button", cls || "", text); b.dataset.edit = act; return b; }
  function round(icon, act, title) { var b = make("button", "icon"); paint(b, icon); b.dataset.edit = act; b.title = title; b.setAttribute("aria-label", title); return b; }
  function card(title, text) {
    var c = make("section", "card about");
    if (title) { c.appendChild(make("p", "", title)); }
    if (text) { c.appendChild(make("p", "", text)); }
    return c;
  }
  function row(c, buttons) { var d = make("div"); buttons.forEach(function (b) { if (b) { d.appendChild(b); } }); c.appendChild(d); return d; }
  function field(name, label, text, example, hint) {
    var l = make("label", "field"), i = make("input");
    l.appendChild(make("span", "", label));
    i.type = "text"; i.value = text || ""; i.placeholder = example || ""; i.dataset.field = name;
    i.spellcheck = false; i.autocomplete = "off"; i.maxLength = 160;
    l.appendChild(i);
    if (hint) { l.appendChild(make("small", "", hint)); }
    return l;
  }
  function pick(name, options, now) {
    var p = make("div", "pick");
    options.forEach(function (o) {
      var b = button(o[1], name);
      b.dataset.value = o[0];
      b.setAttribute("aria-pressed", o[0] === now);
      p.appendChild(b);
    });
    return p;
  }
  function line(c, text, control) { var d = make("div", "set"); d.appendChild(make("span", "", text)); d.appendChild(control); c.appendChild(d); }
  function lines2(text, small) { var d = make("div"); d.appendChild(make("div", "item", text)); d.appendChild(make("div", "panel", small)); return d; }
  function bar(main, back, nodes) {
    var f = document.getElementById("tools");
    f.textContent = "";
    var u = round(UNDO, "undo", "Undo");
    u.disabled = !edited().undo;
    f.appendChild(u);
    nodes.forEach(function (n) { f.appendChild(n); });
    f.appendChild(button("Done", back, "go"));
  }

  // ---- the pages ----

  function rowFor(k, act, text, small, action) {
    var r = make("div", "row"), grip = make("button", "grip"), words = make("div", action ? "words" : "words alone"), go = make("button", "eye");
    r.dataset.k = k;
    r.dataset.part = "";
    paint(grip, GRIP);
    grip.title = "Drag to move";
    grip.setAttribute("aria-label", "Move " + text + ": drag, or the arrow keys");
    words.appendChild(lines2(text, small));
    if (action) { words.appendChild(make("div", "action", action)); }
    paint(go, GO);
    go.setAttribute("aria-label", "Change " + text);
    words.dataset.edit = go.dataset.edit = act;
    r.appendChild(grip); r.appendChild(words); r.appendChild(go);
    return r;
  }
  function useOf(s) { return s.group ? "When needed, under " + s.group : s.choice ? "Only for " + s.choice : "Every flight"; }

  function buildList(main) {
    var s = here(), top = make("button", "entry about-list"), left = make("div");
    top.dataset.edit = "list";
    left.appendChild(make("b", "", s.name));
    left.appendChild(make("small", "", useOf(s)));
    top.appendChild(left);
    top.appendChild(make("small", "", "Name and use"));
    paint(top, GO);
    main.appendChild(top);
    if (!s.count) { main.appendChild(make("p", "hint", "No items yet. An item is one thing to do or check: “Battery, ON”.")); }
    s.items.forEach(function (it, k) {
      if (it.heading) { var h = make("h2", "heading", it.heading); h.dataset.part = ""; main.appendChild(h); }
      main.appendChild(rowFor(s.first + k, "item", it.text, it.panel, it.action));
    });
    bar(main, "leave", [button("Add item", "add"), button("Add section", "add_list")]);
  }

  function buildLists(main) {
    var group = "";
    lists().forEach(function (s, k) {
      if (s.group !== group) { group = s.group; if (group) { main.appendChild(make("h2", "heading", group)); } }
      main.appendChild(rowFor(k, "open", s.name, (s.choice ? "Only for " + s.choice + ", " : "") + (s.count === 1 ? "1 item" : s.count + " items")));
    });
    var blind = state().profile.sections.reduce(function (n, s) { return n + s.items.filter(function (it) { return !it.view; }).length; }, 0), c;
    if (blind) {
      c = card(blind === 1 ? "1 item has no eye" : blind + " items have no eye", "Show CheckDeck where to look for them, one after the other. Skip the ones that need none, and stop whenever you like.");
      row(c, [button("Show the places", "tour_all", "go")]);
      c.classList.add("last");
      main.appendChild(c);
    }
    c = card(state().name || "This checklist", state().file);
    row(c, [button("Name and choices", "about"), button("Other checklists", "files")]);
    c.classList.add("last");
    main.appendChild(c);
    bar(main, "leave", [button("Add section", "add_list")]);
  }

  function buildItem(main) {
    var it = thing();
    if (!it) { return; }
    var c = make("section", "card fields");
    c.appendChild(field("text", "Item", it.text, "Battery"));
    c.appendChild(field("action", "Set to", it.action, "ON"));
    c.appendChild(field("panel", "Where", it.panel, "Overhead panel"));
    c.appendChild(field("heading", "Heading above", it.heading, "None", "For a new part of the section that starts with this item."));
    main.appendChild(c);
    main.appendChild(eyeCard(it));
    main.appendChild(linkCard(it));
    bar(main, "list_back", [round(BIN, "remove", "Delete this item"), button("Add another", "add")]);
  }

  function eyeCard(it) {
    var step = edited().pick.step, places = lines(it, ["at"]), c;
    if (step === "first" || step === "aside" || step === "second") {
      c = card(step === "first" ? "Now click the control in the cockpit" : "Click the same control once more",
        step === "first" ? "Move the view first if you cannot see it. Your click only marks the place, it does not move the switch." : "The view has moved a little to the side. From two sides, CheckDeck knows how far away the control is.");
      c.classList.add("busy");
      if (tour) {
        c.insertBefore(make("p", "", "Next: " + it.text + (it.action ? ", " + it.action : "") + (it.panel ? ". " + it.panel : "")), c.firstChild);
        line(c, "Look from", pick("tour_from", [["near", "Close by"], ["mine", "Where I am"]], mine));
        row(c, [button("Skip this one", "tour_skip"), button("Stop", "tour_end")]);
      } else { row(c, [button("Cancel", "pick_end")]); }
      return c;
    }
    if (!places.length) {
      c = card("No eye yet", "Show CheckDeck where the control is, and this item gets an eye: it moves your view there and puts a ring around it.");
      row(c, [button("Show where it is", "pick", "go"), button("This and all that follow", "tour")]);
      return c;
    }
    c = card("It has an eye", places.length > 1 ? places.length + " controls with a ring around them." : "One control with a ring around it.");
    var ring = value(it, "ring"), known = RINGS.some(function (r) { return r[0] === ring; });
    line(c, "Ring", pick("ring", known ? RINGS : RINGS.concat([[ring, "As it is"]]), ring));
    var own = value(it, "eye");
    if (own || (shelf && shelf.at === places.join())) { line(c, "Look from", pick("from", [["near", "Close by"], ["mine", "Where I was"]], own ? "mine" : "near")); }
    row(c, [button("Look at it", "try"), button("Place it again", "pick"), button("Add a control", "pick_more"), button("Remove the eye", "no_eye")]);
    return c;
  }

  function linkCard(it) {
    var w = edited().watch, linked = lines(it, ["when"]), c, goal = it.action ? "“" + it.action + "”" : "where it should be";
    if (w.step === "quiet" || w.step === "reading") {
      c = card("Hands off for a moment", "CheckDeck is reading the aircraft.");
      c.classList.add("busy");
      return c;
    }
    if (w.step === "ready") {
      c = card(w.again ? "Now set it once more" : "Now move the switch to " + goal, "Move only this one, in the cockpit. Wait until it stands still, then press the button.");
      c.classList.add("busy");
      row(c, [button("It is set", "watch_set", "go"), button("Cancel", "watch_end")]);
      return c;
    }
    if (w.step === "found") {
      if (!w.count) {
        c = card("Nothing changed with it", "Some switches in some aircraft do not tell. Was it on " + goal + " already? Then put it the other way and start again.");
        row(c, [button("Start again", "watch"), button("Cancel", "watch_end")]);
        return c;
      }
      c = card(w.count === 1 ? "Found it" : "These changed with it", w.count === 1 ? "Press it to link this item to it." : "Press the one that sounds like the switch. The most likely is at the top.");
      w.found.forEach(function (f, k) {
        var b = button("", "use", "found");
        b.dataset.value = k;
        b.appendChild(make("span", "", f.name.split("/").join("/\u200b")));
        b.appendChild(make("small", "", f.was + " to " + f.now));
        c.appendChild(b);
      });
      if (w.count > w.found.length) { c.appendChild(make("p", "", "And " + (w.count - w.found.length) + " more.")); }
      if (w.count > 1) { c.appendChild(make("p", "", "Not sure? Put the switch back, press “It is back”, and set it once more: what only changed by chance drops out.")); }
      row(c, [w.count > 1 && button("It is back", "watch_back"), button("Cancel", "watch_end")]);
      return c;
    }
    if (!linked.length || relinking) {
      c = card(relinking ? "Link it again" : "Not linked to the aircraft", (relinking ? "The link it has stays until a new one is found. " : "Linked, CheckDeck sees when it is done: the ring turns green and, if you want, the item ticks itself. ") + "First put the switch the other way" + (it.action ? ", not on " + goal : "") + ".");
      if (typing) { c.appendChild(field("when", "Dataref", "", "sim/cockpit2/switches/beacon_on = 1", "Its name, then =, !=, <, > and a number.")); }
      row(c, [button("It is the other way", "watch", "go"), !typing && button("I know the dataref", "typing"), relinking && typing && button("Use this", "typed", "go"), relinking && button("Cancel", "relink_end")]);
      return c;
    }
    c = card("Linked to the aircraft", "");
    linked.forEach(function (l) { c.appendChild(make("p", "raw", l.slice(l.indexOf(":") + 1).trim().split("/").join("/\u200b"))); });
    var now = make("p", "met");
    now.dataset.met = "";
    c.appendChild(now);
    if (!state()["settings/self_tick"]) { c.appendChild(make("p", "", "To have it tick itself as well, turn that on in Settings.")); }
    row(c, [button("Link it again", "relink"), button("Remove the link", "no_link")]);
    return c;
  }

  // use: what was picked under "When", until there is enough to save it
  function buildListForm(main) {
    var s = here(), choices = state().profile.choices, now = use || (s.group ? "group" : s.choice ? "choice" : "always");
    var c = make("section", "card fields");
    c.appendChild(field("list_name", "Name", s.name, "Before start"));
    main.appendChild(c);
    c = card("When is it used?", now === "always" ? "On every flight, in its turn." : now === "choice" ? "Only when that choice is picked, such as one kind of approach." : "Not part of the flight. It waits under its own heading in the list, for icing or a failure.");
    c.appendChild(pick("use", [["always", "Every flight"], ["choice", "Only for"], ["group", "When needed"]], now));
    if (now === "choice" && choices.length) { c.appendChild(pick("choice", choices.map(function (x) { return [x, x]; }), s.choice)).classList.add("wrap"); }
    if (now === "choice") { row(c, [button(choices.length ? "Change the choices" : "Add choices first", "about")]); }
    if (now === "group") { c.appendChild(field("group", "Heading", s.group || "Emergencies", "Emergencies")); }
    main.appendChild(c);
    bar(main, "list_back", [round(BIN, "remove_list", "Delete this section")]);
  }

  function buildAbout(main) {
    var p = state().profile, c = make("section", "card fields");
    c.appendChild(field("file_name", "Name", p.name, "My aircraft"));
    main.appendChild(c);
    c = card("Choices", "For flights that differ, such as ILS or visual approaches. You pick one in the checklist, and sections that are only for another one are left out.");
    p.choices.concat([""]).forEach(function (x, k) { c.appendChild(field("choice" + k, x ? "Choice " + (k + 1) : "Add one", x, x ? "" : "ILS")); });
    main.appendChild(c);
    c = card("Where it is saved", state().file);
    c.appendChild(make("p", "", /^Resources\//.test(state().file) ? "This one came with CheckDeck. Your first change makes your own copy, in Output/CheckDeck." : "The first time you change it, CheckDeck puts a copy beside it, with .bak at the end."));
    main.appendChild(c);
    bar(main, "lists", []);
  }

  function buildNew(main) {
    if (where === null) { where = state()["settings/aircraft_folder_first"] ? "aircraft" : "checkdeck"; }
    var some = state().profile, other = edited().others || [], c = make("section", "card fields");
    if (from === "copy" ? !some : from !== "empty" && other.indexOf(from) < 0) { from = "empty"; }
    c.appendChild(field("new_name", "Name", called, "My checklist"));
    main.appendChild(c);
    c = card("Start with", from === "copy" ? "Everything in “" + state().name + "”, for you to change. That one stays as it is." :
      from === "empty" ? "One section with one item. Add your own from there." :
        "The sections and items of " + from.split("/").pop() + ", linked to the aircraft where they were. That file stays as it is. It has no places in it: you show CheckDeck where to look, one item after the other, now or later.");
    var starts = [["empty", "An empty one"]].concat(some ? [["copy", "A copy of this one"]] : [], other.map(function (o) { return [o, "Xchecklist: " + o.split("/").pop()]; }));
    if (starts.length > 1) { c.appendChild(pick("start", starts, from)).classList.toggle("wrap", starts.length > 2); }
    main.appendChild(c);
    c = card("Where should it live?", where === "aircraft" ? "In the aircraft's folder: it goes along when you copy or share the aircraft." : "With CheckDeck, in Output/CheckDeck: it stays when you update the aircraft or CheckDeck.");
    c.appendChild(pick("where", [["aircraft", "Aircraft's folder"], ["checkdeck", "CheckDeck's folder"]], where));
    main.appendChild(c);
    if (liveries().length) {
      var mine = !!own();
      c = card("Which livery should use it?", mine || only ? "“" + app.liveryName(flying()) + "”, the one you are flying. You can choose more afterwards, under Checklists." : "Every livery that has no checklist of its own.");
      if (!mine) { c.appendChild(pick("only", [["", "All liveries"], ["1", "Only this one"]], only ? "1" : "")); }
      main.appendChild(c);
    }
    var f = document.getElementById("tools");
    f.textContent = "";
    f.appendChild(button("Not now", some ? "files" : "leave"));
    f.appendChild(button("Make it", "create", "go"));
  }

  // ---- checklists, and which livery uses which ----

  function flying() { return (state().livery || {}).name || ""; }
  function liveries() { return edited().liveries || []; }
  function fileCalled(name) { return (edited().files || []).filter(function (f) { return f.file === name; })[0]; }
  function nameOf(f) { return f.name || "Without a name"; }
  // The checklist this livery has for itself, if it has one.
  function own() { var l = liveries().filter(function (x) { return x.name === flying(); })[0]; return l ? l.file : ""; }
  function usedBy(f) {
    var some = f.liveries === 1 ? "1 livery" : f.liveries + " liveries";
    return !f.aircrafts ? f.liveries ? some : "Choose liveries" : f.liveries ? some + " and all others" : liveries().some(function (l) { return l.file; }) ? "All others" : "All liveries";
  }

  // The checklists there are for this aircraft: press one to use it.
  function buildFiles(main) {
    var all = edited().files || [], painted = liveries().length > 0;
    if (painted) {
      var l = state().livery || {}, top = make("div", "uses plain"), words = make("div");
      top.appendChild(app.picture(l.picture));
      words.appendChild(make("b", "", app.liveryName(l.name)));
      words.appendChild(make("small", "", "You are flying this livery"));
      top.appendChild(words);
      main.appendChild(top);
    }
    main.appendChild(make("p", "hint", !all.length ? "There is none for this aircraft yet." :
      own() ? "Press the one this livery should use. Press its button to choose the liveries for it." :
        "Press the one you want to use. CheckDeck remembers it for this aircraft." + (painted ? " Press its button to choose the liveries for it." : "")));
    all.forEach(function (x, k) {
      var line = make("div", "entry file" + (x.used ? " here" : "")), b = make("button", "use"), left = make("div");
      b.dataset.edit = "use_file";
      b.dataset.value = k;
      b.setAttribute("aria-pressed", x.used);
      paint(b, svg('<circle cx="12" cy="12" r="9"/>' + (x.used ? '<circle cx="12" cy="12" r="4.2" fill="currentColor"/>' : "")));
      left.appendChild(make("b", "", nameOf(x)));
      left.appendChild(make("small", "", x.file));
      if (x.error) { left.appendChild(make("small", "bad", "Has a mistake: " + x.error)); }
      b.appendChild(left);
      line.appendChild(b);
      if (painted) {
        var many = button(usedBy(x), "liveries", "many");
        many.dataset.value = k;
        many.title = "Choose the liveries for this checklist";
        line.appendChild(many);
      } else { line.appendChild(make("small", "", x.used ? "In use" : x.items === 1 ? "1 item" : x.items + " items")); }
      main.appendChild(line);
    });
    var f = document.getElementById("tools");
    f.textContent = "";
    f.appendChild(button("New checklist", "new"));
    f.appendChild(button("Done", "leave", "go"));
  }

  // The liveries for one checklist. Each tick is saved at once.
  function buildLiveries(main) {
    if (!fileCalled(about)) { app.show("edit-files"); return; }
    if (liveries().length > 9) {
      var find = make("label", "find"), i = make("input");
      paint(find, svg('<circle cx="10.5" cy="10.5" r="6"/><path d="M15 15l5 5"/>'));
      i.type = "text"; i.value = query; i.placeholder = "Search " + (liveries().length - 1) + " liveries"; i.dataset.field = "find";
      i.setAttribute("aria-label", "Search the liveries");
      i.spellcheck = false; i.autocomplete = "off"; i.maxLength = 80;
      find.appendChild(i);
      main.appendChild(find);
    }
    var list = make("div");
    list.id = "liveries";
    main.appendChild(list);
    fillLiveries();
    bar(main, "files", []);
    document.querySelector("#tools [data-edit=undo]").dataset.edit = "undo_links";
  }
  function liveryRow(act, value, name, path) {
    var b = button("", act, "liv"), box = make("span", "sq"), words = make("div");
    paint(box, svg('<path d="M5 12.5l5 5L19.5 7"/>'));
    b.appendChild(box);
    if (path !== null) { b.appendChild(app.picture(path)); }
    words.appendChild(make("b", "", name));
    words.appendChild(make("small"));
    b.appendChild(words);
    b.dataset.value = value;
    b.setAttribute("role", "checkbox");
    return b;
  }
  // Every word that is typed has to be in the name.
  function matching() {
    var words = query.toLowerCase().split(/\s+/).filter(Boolean);
    return liveries().filter(function (l) { var n = app.liveryName(l.name).toLowerCase(); return words.every(function (w) { return n.indexOf(w) >= 0; }); });
  }
  function fillLiveries() {
    var list = document.getElementById("liveries"), some = matching(), asked = !!query.trim();
    list.textContent = "";
    function group(title, rows) {
      if (!rows.length) { return; }
      if (title) { list.appendChild(make("h2", "heading", title)); }
      rows.forEach(function (l) { list.appendChild(liveryRow("livery", liveries().indexOf(l), app.liveryName(l.name), l.picture)); });
    }
    if (asked) {
      if (!some.length) { list.appendChild(make("p", "hint", "No livery has that in its name.")); return; }
      list.appendChild(button("", "all_found", "found-all"));
      group("", some);
    } else {
      var near = some.filter(function (l) { return l.near; });
      list.appendChild(liveryRow("rest", "", "Any other livery", null)).lastChild.lastChild.textContent = "Every one without a checklist of its own";
      group("Similar name", near);
      group(near.length ? "All others" : "Liveries", some.filter(function (l) { return !l.near; }));
    }
    drawLiveries();
  }
  // Ticks come and go without building the page again: nothing moves, and no picture blinks.
  function drawLiveries() {
    var mine = fileCalled(about), all = liveries(), some = matching(), u = document.querySelector("#tools [data-edit=undo_links]");
    if (u) { u.disabled = !edited().undo_links; }
    if (!mine) { return; }
    document.querySelectorAll("#liveries .liv").forEach(function (b) {
      var l = all[+b.dataset.value], rest = b.dataset.edit === "rest", on = rest ? mine.aircrafts : !!l && l.file === about;
      b.classList.toggle("on", on);
      b.setAttribute("aria-checked", on);
      if (rest || !l) { return; }
      var now = l.name === flying(), other = l.file && !on ? fileCalled(l.file) : null;
      b.classList.toggle("here", now);
      b.lastChild.lastChild.textContent = [now && "You are flying this one", other && "Uses " + nameOf(other)].filter(Boolean).join(". ");
    });
    var f = document.querySelector("#liveries .found-all");
    if (f) { f.textContent = (some.every(function (l) { return l.file === about; }) ? "Untick " : "Tick ") + (some.length === 1 ? "the one found" : "all " + some.length + " found"); }
  }
  // After a change of who uses what: say so when it changed what is on show.
  function relinked(before) {
    if (state().file !== before) { section = 0; item = -1; word("“" + state().name + "” is in use now, for the livery you are flying."); }
    else if (state().livery_offer) { word("There are ticks in “" + state().name + "”, so it stays for now. The main view asks before it changes."); }
  }
  function linkThem(some, on) {
    var before = state().file, file = about;
    ask(function () { return (on ? "link " : "unlink ") + file + some.map(function (l) { return "\n=" + l.name; }).join(""); }, function () { relinked(before); });
  }

  var PAGES = { edit: buildList, "edit-lists": buildLists, "edit-item": buildItem, "edit-list": buildListForm, "edit-about": buildAbout, "edit-new": buildNew, "edit-files": buildFiles, "edit-liveries": buildLiveries };
  var TITLES = { "edit-lists": "Edit sections", "edit-item": "Item", "edit-list": "Section", "edit-about": "Name and choices", "edit-new": "New checklist", "edit-files": "Checklists" };

  // What is typed must survive a page that is built again under it.
  // But only into the same field of the same item.
  function build(main, view) {
    var of = [view, section, item].join(), f = document.activeElement, was = f && f.dataset && f.dataset.field && of === builtOf ? { name: f.dataset.field, text: f.value, a: f.selectionStart, b: f.selectionEnd } : null, top = main.scrollTop;
    builtOf = of;
    drag = null;
    building = true;            // a field that goes away is not one that was left
    main.textContent = "";
    building = false;
    if ((view === "edit-files" || view === "edit-new") && shownView !== view) { ask(function () { return "files"; }); }
    if (view === "edit-liveries" && shownView !== view) { ask(function () { return "liveries " + about; }); }
    shownView = view;
    if (view === "edit-item" && !thing()) { app.show("edit"); return; }
    PAGES[view](main);
    main.scrollTop = top;
    var step = edited().watch.step + edited().pick.step, card = main.querySelector(".busy, .found");
    if (step !== shown && card) { card.closest(".card").scrollIntoView({ block: "nearest" }); }
    shown = step;
    if (wanted) { was = null; f = main.querySelector('[data-field="' + wanted + '"]'); wanted = ""; if (f) { f.focus(); f.select(); } }
    if (was && (f = main.querySelector('[data-field="' + was.name + '"]'))) { if (f.value !== was.text) { f.dataset.dirty = 1; f.value = was.text; } f.focus(); f.setSelectionRange(was.a, was.b); }
    if (shifting()) { still(); }
  }
  var builtOf = "", building = false;
  var shownView = "", shown = "", wanted = "";            // the step the page stood at, and the field to type in on the next page

  function key() { var e = edited(); return [refused, section, item, use, typing, relinking, where, from, tour, mine, JSON.stringify(e.others), app.view() === "edit-files" && JSON.stringify([e.files, state().livery]), app.view() === "edit-liveries" && about + JSON.stringify(liveries().map(function (l) { return [l.name, l.near]; })), only, own(), e.undo, e.pick.step, e.watch.step, e.watch.count, state()["settings/self_tick"]].join(); }
  function draw() {
    if (app.view() === "edit-liveries") { drawLiveries(); return; }
    var l = document.querySelector('[data-edit="try"]');
    if (l) { l.textContent = state().look_at === item ? "Look back" : "Look at it"; }
    var n = document.querySelector("[data-met]"), met = state().met[item];
    if (n) { n.textContent = met === 1 ? "Set now" : met === 0 ? "Not set now" : "This aircraft does not have that"; n.className = "met " + (met === 1 ? "yes" : met === 0 ? "no" : "missing"); }
  }

  // ---- saving what is typed ----

  function save(f) {
    var name = f.dataset.field, text = clean(f.value);
    if (name === "find" || (name === "when" && relinking)) { return; }          // the link it has goes when "Use this" is pressed
    if (name === "new_name") { called = text; return; }
    if (name === "text" || name === "action" || name === "panel") {
      ask(function (of) {
        var it = thing(of), n;
        if (!it || it[name] === text) { return ""; }
        n = { text: it.text, action: it.action, panel: it.panel, lines: it.lines };
        n[name] = text;
        return "item " + of.item + "\n" + itemText(n);
      });
    } else if (name === "heading") {
      ask(function (of) { var it = thing(of); return it && it.heading !== text && "heading " + of.item + "\n" + text; });
    } else if (name === "when" && text) {
      typing = relinking = false;
      saveLines(function (it) { return without(it, ["when"]).concat("when: " + text); });
    } else if (name === "list_name" || name === "group") {
      ask(function (of) { var s = here(of); return s && listText(s, name === "list_name" ? text : s.name, name === "group" ? "group: " + (text || "Emergencies") : null); });
      if (name === "group") { use = null; }
    } else if (name === "file_name" || name.indexOf("choice") === 0) {
      (name === "file_name" || text ? ask : shift)(function () {          // without one, those after it move up
        var p = state().profile, all = p.choices.slice();
        if (name === "file_name") { return "about\nname: " + text; }
        all[+name.slice(6)] = text;
        return "about\nchoices: " + all.filter(Boolean).join(" | ");
      });
    }
  }
  function listText(s, name, how) {
    return "list " + s.index + "\n" + name + "\n" + (how === null ? (s.group ? "group: " + s.group : s.choice ? "only for: " + s.choice : "") : how);
  }
  // Whatever is still being typed counts before a button does something.
  function flush() { var f = document.activeElement; if (f && f.dataset && f.dataset.field) { f.blur(); } }

  function gotPlace(p, of) {
    var more = shelf && shelf.more, own = ["eye: " + p.eye, "zoom: " + p.zoom];
    saveLines(function (it) {
      var at = "at: " + p.at;
      if (more) { return it.lines.concat(at); }
      return [at].concat(tour && mine === "mine" ? own : [], without(it, ["at", "face", "eye", "zoom"]));
    }, function () {
      if (tour) { onward(of.item + 1); return; }
      if (app.view() !== "edit-item" || item !== of.item) { return; }
      var it = thing();
      shelf = { eye: ["eye: " + p.eye, "zoom: " + p.zoom], at: it ? lines(it, ["at"]).join() : "" };
      app.deck().set("look_at", item);
      word("That is where the eye goes now.", false, true);
    }, of);
  }

  // The next item without an eye, from k on: shows it and asks for its place.
  function onward(k) {
    flush();
    var next = null;
    lists().forEach(function (s) { s.items.forEach(function (it, n) { if (!next && s.first + n >= k && !it.view) { next = [s.index, s.first + n]; } }); });
    if (!next) { tour = false; word("That was the last one without an eye."); app.show("edit"); return; }
    section = next[0]; item = next[1]; shelf = null; typing = relinking = false;
    app.show("edit-item");
    askPlace();
  }

  // ---- what is pressed ----

  var DO = {
    undo: function () {
      var many = [lists().length, state().met.length];
      if (picking) { DO.tour_end(); }
      relinking = false;
      shift(function () { return "undo"; }, function () {
        document.getElementById("word").hidden = true;
        section = Math.min(section, state().profile.sections.length - 1);
        // What this page was about is gone, or back: its numbers now mean something else.
        if (app.view() === "edit-list" && many[0] !== state().profile.sections.length) { app.show("edit-lists"); }
        if (app.view() === "edit-item" && many[1] !== state().met.length) { item = -1; app.show("edit"); }
      });
    },
    leave: function () { DO.quiet(); if (here() && here().count && state().section !== section) { app.deck().set("section", section); } app.show("list"); },
    list_back: function () { DO.quiet(); use = null; app.show("edit"); },
    lists: function () { app.show("edit-lists"); },
    list: function () { use = null; app.show("edit-list"); },
    about: function () { app.show("edit-about"); },
    open: function (k) { section = k; app.show("edit"); },
    item: function (k) { item = k; typing = relinking = false; shelf = null; app.show("edit-item"); },
    quiet: function () {           // nothing half done, and no view left behind
      tour = false;
      if (picking) { DO.pick_end(); }
      if (watching || edited().watch.step) { DO.watch_end(); }
      if (state().look_at >= 0) { app.deck().set("look_at", -1); }
      typing = relinking = false;
    },
    add: function () {
      var after = app.view() === "edit-item" ? item : -1;
      DO.quiet();
      shift(function (of) { return "add " + of.section + " " + after + "\nNew item"; }, function () { wanted = "text"; shelf = null; app.show("edit-item"); });
    },
    remove: function () {
      var name = thing() ? thing().text : "";
      DO.quiet();
      shift(function (of) { return "remove " + of.item; }, function () { item = -1; app.show("edit"); word("“" + name + "” is deleted.", false, true); });
    },
    // After the one that is open, and under the same heading; from the list, after the flight's last one.
    add_list: function () { shift(function () {
      var s = here(), after = lists().filter(function (x) { return !x.group; }).pop();
      if (app.view() === "edit-lists") { s = after; }
      return "add_list " + (s ? s.index : -1) + "\nNew section" + (s && s.group ? "\ngroup: " + s.group : "");
    }, function () { wanted = "list_name"; use = null; app.show("edit-list"); }); },
    remove_list: function () {
      var name = here().name;
      shift(function (of) { return "remove_list " + of.section; }, function () { app.show("edit-lists"); word("“" + name + "” is deleted.", false, true); });
    },
    files: function () { app.show("edit-files"); },
    "new": function () { from = state().profile ? from : "empty"; wanted = "new_name"; app.show("edit-new"); },
    start: function (v) { from = v; app.draw(); },
    use_file: function (k) {
      var f = edited().files[k];
      if (f.used) { return; }
      DO.quiet();
      var mine = !!own();
      shift(function () { return "use " + f.file; }, function () { section = 0; item = -1; word("“" + nameOf(f) + "” is in use now" + (mine ? ", for this livery." : ".")); });
    },
    liveries: function (k) { about = edited().files[k].file; query = ""; app.show("edit-liveries"); },
    livery: function (k) { var l = liveries()[k]; linkThem([l], l.file !== about); },
    all_found: function () {
      var some = matching(), on = !some.every(function (l) { return l.file === about; });
      linkThem(some.filter(function (l) { return (l.file === about) !== on; }), on);
    },
    rest: function () {
      var before = state().file, file = about;
      if (fileCalled(about).aircrafts) { word("Some checklist has to be for the others. Open the one it should be, and tick this there."); return; }
      ask(function () { return "others " + file; }, function () { relinked(before); });
    },
    undo_links: function () { var before = state().file; ask(function () { return "undo_links"; }, function () { document.getElementById("word").hidden = true; relinked(before); }); },
    only: function (v) { only = !!v; app.draw(); },
    create: function () {
      var one = only || !!own();
      shift(function () { return "create " + where + " " + from + "\n" + called + (one ? "\nlivery" : ""); }, function () {
        section = 0; item = -1;
        var made = edited().made || [0, 0, 0], brought = from !== "copy" && from !== "empty";
        app.show(from === "empty" ? "edit" : "edit-lists");
        word(brought ? made[0] + " items, " + made[1] + " linked to the aircraft." + (made[2] ? " " + made[2] + " had conditions CheckDeck cannot use: tick those by hand." : "") : "“" + state().name + "” is made, and in use.");
        from = "empty"; called = "My checklist"; only = false;
      });
    },
    where: function (v) { where = v; app.draw(); },
    use: function (v, b) {
      if (b.classList.contains("found")) {
        var f = edited().watch.found[+v];
        DO.watch_end();
        saveLines(function (it) { return without(it, ["when"]).concat("when: " + f.when); });
        return;
      }
      use = v === "choice" ? v : null;
      if (v === "choice") { app.draw(); return; }
      ask(function (of) { var s = here(of); return s && listText(s, s.name, v === "group" ? "group: " + (s.group || "Emergencies") : ""); });
    },
    choice: function (v) { use = null; ask(function (of) { var s = here(of); return s && listText(s, s.name, "only for: " + v); }); },
    pick: function () { shelf = null; askPlace(); },
    pick_more: function () { shelf = { more: true }; askPlace(); },
    pick_end: function () { picking = null; end("pick_end"); },
    tour: function () { tour = true; onward(item); },
    tour_all: function () { tour = true; onward(0); },
    tour_skip: function () { ask(function () { return "pick_end"; }, function (of) { if (tour) { onward(of.item + 1); } }); },
    tour_end: function () { tour = false; DO.pick_end(); },
    tour_from: function (v) { mine = v; app.draw(); },
    try: function () { app.deck().set("look_at", state().look_at === item ? -1 : item); },
    ring: function (v) { saveLines(function (it) { return without(it, ["ring"]).concat(v ? "ring: " + v : []); }); },
    from: function (v) {
      saveLines(function (it) {
        var own = lines(it, ["eye", "zoom"]);
        if (v === "near") { if (own.length) { shelf = { eye: own, at: lines(it, ["at"]).join() }; } return without(it, ["eye", "zoom"]); }
        return without(it, ["eye", "zoom"]).concat(shelf ? shelf.eye : own);
      }, function (of) { app.deck().set("look_at", of.item); });
    },
    no_eye: function () { if (state().look_at >= 0) { app.deck().set("look_at", -1); } saveLines(function (it) { return without(it, ["at", "face", "eye", "ring", "zoom"]); }); },
    watch: function () { typing = false; watching = true; ask(function (of) { var it = thing(of); return it && "watch " + it.text + " " + it.action; }); },
    watch_set: function () { ask(function () { return "watch_set"; }); },
    watch_back: function () { ask(function () { return "watch_back"; }); },
    watch_end: function () { watching = relinking = false; end("watch_end"); },
    relink: function () { relinking = true; app.draw(); },
    typed: function () { var f = document.querySelector('[data-field="when"]'); if (f && clean(f.value)) { relinking = false; save(f); } },
    relink_end: function () { relinking = typing = false; app.draw(); },
    no_link: function () { saveLines(function (it) { return without(it, ["when"]); }); },
    typing: function () { typing = true; wanted = "when"; app.draw(); }
  };

  document.addEventListener("click", function (e) {
    var b = e.target.closest && e.target.closest("[data-edit]");
    if (!b || shifting()) { return; }
    flush();
    var r = b.closest(".row"), v = b.dataset.value !== undefined ? b.dataset.value : r ? +r.dataset.k : undefined;
    DO[b.dataset.edit](v, b);
  });
  document.addEventListener("input", function (e) {
    if (e.target.dataset.field !== "find") { return; }
    query = e.target.value;
    fillLiveries();
  });
  document.addEventListener("change", function (e) { if (e.target.dataset.field && !building) { save(e.target); } });
  document.addEventListener("focusout", function (e) { if (e.target.dataset && e.target.dataset.dirty && !building) { delete e.target.dataset.dirty; save(e.target); } });
  document.addEventListener("keydown", function (e) {
    var f = e.target.dataset && e.target.dataset.field;
    if (f && e.key === "Enter") {
      var all = Array.prototype.slice.call(document.querySelectorAll("#view [data-field]")), next = all[all.indexOf(e.target) + 1];
      e.preventDefault();
      if (f === "when") { DO.typed(); return; }
      if (f === "panel" || !next) { e.target.blur(); } else { next.focus(); next.select(); }
    }
    if (e.target.classList && e.target.classList.contains("grip") && (e.key === "ArrowUp" || e.key === "ArrowDown")) {
      e.preventDefault();
      move(+e.target.closest(".row").dataset.k, e.key === "ArrowUp" ? -1 : 1);
    }
  });

  function writing() { var f = document.activeElement; return !!(f && f.dataset && f.dataset.field); }
  // A click gives the page the keys by itself. Asking X-Plane for them as well takes the focus
  // away from the browser, and then it draws neither the text cursor nor the outline. So we
  // only ask where no click did it, and always for the window outside X-Plane.
  if (app.ours) {
    var keys = function (on) { app.deck().set("keyboard", on); };
    document.addEventListener("focusin", function (e) {
      if (!e.target.dataset.field) { return; }
      if (app.away) { keys(1); return; }
      setTimeout(function () { if (writing() && !document.hasFocus() && !state().keyboard) { keys(1); } }, 150);
    });
    document.addEventListener("focusout", function () {
      // X-Plane's own keys work again as soon as nothing is being typed. Asking and giving
      // back is what takes them from the browser.
      setTimeout(function () {
        if (writing()) { return; }
        if (!app.away && document.hasFocus()) { keys(1); }
        setTimeout(function () { if (!writing()) { keys(0); } }, 100);
      }, 60);
      // A window outside X-Plane keeps the keys, whatever we ask for.
      setTimeout(function () { if (!writing() && state().keyboard && app.view() !== "list") { word("Your keys still go to this window. Click in X-Plane to use them there."); } }, 1500);
    });
  }

  // ---- moving rows ----

  function move(k, by) {
    var list = app.view() === "edit-lists";
    if (by && !shifting()) { shift(function () { return (list ? "move_list " : "move ") + k + " " + by; }); }
  }
  var drag = null;
  document.addEventListener("pointerdown", function (e) {
    var grip = e.target.closest && e.target.closest(".grip");
    if (!grip || e.button) { return; }
    var r = grip.closest(".row"), main = document.getElementById("view");
    var parts = Array.prototype.slice.call(main.querySelectorAll("[data-part]"));
    drag = { row: r, main: main, parts: parts, from: parts.indexOf(r), to: parts.indexOf(r), y: e.clientY, at: e.clientY, scroll: main.scrollTop,
      mids: parts.map(function (p) { return p.offsetTop + p.offsetHeight / 2; }) };
    grip.setPointerCapture(e.pointerId);
    r.classList.add("held");
    requestAnimationFrame(carry);
  });
  function carry() {
    if (!drag) { return; }
    var d = drag, box = d.main.getBoundingClientRect(), high = d.row.offsetHeight;
    if (d.at < box.top + 36) { d.main.scrollTop -= 8; }
    if (d.at > box.bottom - 36) { d.main.scrollTop += 8; }
    var by = d.at - d.y + d.main.scrollTop - d.scroll, mid = d.mids[d.from] + by;
    d.to = d.from;
    while (d.to < d.parts.length - 1 && mid > d.mids[d.to + 1]) { d.to++; }
    while (d.to > 0 && mid < d.mids[d.to - 1]) { d.to--; }
    d.parts.forEach(function (p, k) {
      p.style.transform = k === d.from ? "translateY(" + by + "px)" : k > d.from && k <= d.to ? "translateY(" + -high + "px)" : k < d.from && k >= d.to ? "translateY(" + high + "px)" : "";
    });
    requestAnimationFrame(carry);
  }
  document.addEventListener("pointermove", function (e) { if (drag) { drag.at = e.clientY; } });
  function drop(e) {
    if (!drag) { return; }
    var d = drag;
    drag = null;
    d.row.classList.remove("held");
    if (e.type === "pointercancel" || d.to === d.from || shifting()) { d.parts.forEach(function (p) { p.style.transform = ""; }); return; }
    move(+d.row.dataset.k, d.to - d.from);
  }
  document.addEventListener("pointerup", drop);
  document.addEventListener("pointercancel", drop);

  return {
    is: function (view) { return !!PAGES[view]; },
    title: function (view) { var f = view === "edit-liveries" && fileCalled(about); return f ? "Liveries for " + nameOf(f) : TITLES[view] || (here() ? here().name : ""); },
    addSection: function () { DO.add_list(); },
    begin: function () { section = Math.max(0, state().section); item = -1; },
    leave: function () { DO.leave(); },
    quiet: function () { use = null; DO.quiet(); },
    build: build, draw: draw, key: key, heard: heard
  };
};
