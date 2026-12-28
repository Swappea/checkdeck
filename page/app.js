// The window. It keeps nothing of its own but which page is open: it shows the
// plugin's state and asks the plugin to change it.
(function () {
  "use strict";
  var $ = function (id) { return document.getElementById(id); };
  function svg(inner) { return '<svg viewBox="0 0 24 24" aria-hidden="true">' + inner + "</svg>"; }
  var EYE = document.querySelector("#look svg").outerHTML;
  var TICK = "<i>" + svg('<path d="M5 12.5l5 5L19.5 7"/>') + "</i>";
  var RING = svg('<circle class="rail" cx="12" cy="12" r="9.5"/><circle class="arc" cx="12" cy="12" r="9.5" pathLength="100"/><path class="tick" d="M8 12.3l2.8 2.8L16 9.5"/>');
  var WARN = svg('<path d="M12 4.6L20.6 19.4H3.4z"/><path d="M12 10.4v4M12 16.9v.1"/>');
  var GO = svg('<path d="M9.5 6l6 6-6 6"/>');
  var PLANE = svg('<path d="M12 3.500c.9 0 1.400 1 1.400 2.300v4l6.600 4.200v1.700l-6.600-2v4l2 1.500v1.300l-3.400-1-3.400 1v-1.300l2-1.500v-4l-6.600 2v-1.700l6.600-4.200v-4c0-1.300.5-2.300 1.400-2.300z"/>');
  // [name, what it does, the choices; none means on or off, more to say where there are liveries]
  var SETTINGS = [
    ["self_tick", "Tick items when the aircraft shows them done"],
    ["auto_next", "After the last item, go to the next section"],
    ["open_with_aircraft", "Open this window with the aircraft"],
    ["look_back_seconds", "In flight, look back after", [[3, "3 s"], [5, "5 s"], [10, "10 s"], [0, "Never"]]],
    ["text_size", "Text size", [[0, "Small"], [1, "Medium"], [2, "Large"]]],
    ["aircraft_folder_first", "Look for a checklist first in", [[1, "Aircraft"], [0, "CheckDeck"]], "Liveries keep the checklist you chose for them"],
    ["own_frame", "Window frame", [[1, "None"], [0, "X-Plane's"]]]
  ];
  var REMOTE = ["self_tick", "auto_next", "look_back_seconds", "text_size"];         // the ones that make sense out there
  var deck, state = { status: "waiting" };
  var told = null;                                // whether the plugin knows that a checklist is being edited
  var finished = false;                           // the section on show: then the buttons go to another one
  var view = "list", page = "", sections = [], built = "", seen = -1;
  var away = location.hash === "#outside";       // in the window outside X-Plane
  var given = new URLSearchParams(location.search);
  var secret = given.get("key") || "";            // lets us change the file; only the plugin's windows get it
  var remote = !!CheckDeck.remote;                // on a phone or in a browser: see remote.js
  var ours = !!secret;                            // in the plugin's windows, not in a browser
  function frame(word) { if (window.xplane && xplane.frame) { xplane.frame(word); } else { deck.set("window_drag", ["drop", "drag", "corner", "right", "bottom", "left"].indexOf(word)); } }

  function make(tag, cls, text) {
    var e = document.createElement(tag);
    if (cls) { e.className = cls; }
    if (text) { e.textContent = text; }
    return e;
  }
  // The only way markup gets into the page, and only our own drawings may take it. What a
  // checklist says is somebody else's text: that goes through make(), as text.
  // eslint-disable-next-line no-unsanitized/method
  function paint(e, drawing) { e.insertAdjacentHTML("beforeend", drawing); return e; }
  function flatten(profile) {
    var n = 0;
    return profile.sections.map(function (s, k) {
      n += s.items.length;
      return { index: k, name: s.name, group: s.group, choice: s.choice, items: s.items, first: n - s.items.length, count: s.items.length };
    });
  }
  function ticked(s) {
    return state.ticks.slice(s.first, s.first + s.count).filter(Boolean).length;
  }
  function inPlay(s) { return s.count && (!s.choice || s.choice === state.profile.choices[state.choice]); }

  // Items that should check themselves and cannot, and lines of the file that were left out.
  function silent(s) {
    return state.met.slice(s.first, s.first + s.count).filter(function (m) { return m === -2; }).length;
  }
  function troubled(s) { return silent(s) + s.items.filter(function (it, k) { return it.problem && state.met[s.first + k] !== -2; }).length; }
  function notice(main, before) {
    var b = make("button", "notice");
    paint(b, WARN);
    b.appendChild(make("span"));
    b.dataset.go = "trouble";
    b.id = "notice";
    b.hidden = true;
    main.insertBefore(b, before || null);
  }
  function drawNotice(some) {
    var b = $("notice"), n = some.reduce(function (sum, s) { return sum + troubled(s); }, 0), left = state.profile.problems.length;
    if (!b) { return; }
    var text = n ? (n === 1 ? "1 item needs a look" : n + " items need a look") : left ? (left === 1 ? "1 line of the file was left out" : left + " lines of the file were left out") : "";
    if (b.lastChild.textContent === text) { return; }
    b.lastChild.textContent = text;
    b.hidden = !text;
    slide(false);
  }

  // One height for every row, in every checklist. The few long ones get smaller type to fit;
  // if that is still not enough (large text in a narrow window) all rows grow together.
  function even() {
    var main = $("view"), rows = main.querySelectorAll(".row"), high = 0;
    if (!rows.length) { return; }
    main.style.removeProperty("--row");
    var one = Math.ceil(parseFloat(getComputedStyle(main).fontSize) * 3.2);
    rows.forEach(function (r) {
      var panel = r.querySelector(".panel"), words = r.querySelector(".words");
      function fits() { return r.getBoundingClientRect().height <= one + 1 && panel.scrollWidth <= panel.clientWidth; }
      words.classList.remove("small", "smaller");
      if (!fits()) { words.classList.add("small"); if (!fits()) { words.classList.add("smaller"); } }
      high = Math.max(high, r.getBoundingClientRect().height);
    });
    main.style.setProperty("--row", (high <= one + 1 ? one : Math.ceil(high)) + "px");
    slide(false);
  }
  // The card behind the item it is the turn of.
  function slide(gently) {
    var row = document.querySelector(".row.now"), cursor = $("cursor");
    if (!cursor) { return; }
    cursor.hidden = !row;
    if (!row) { return; }
    cursor.classList.toggle("still", !gently);
    cursor.style.transform = "translateY(" + row.offsetTop + "px)";
  }

  // ---- the four pages ----

  function buildList(main, s) {
    var cursor = make("div");
    cursor.id = "cursor";
    main.appendChild(cursor);
    notice(main);
    s.items.forEach(function (it, k) {
      if (it.heading) { main.appendChild(make("h2", "heading", it.heading)); }
      var row = make("div", "row"), box = make("button", "box"), words = make("div", it.action ? "words" : "words alone"), left = make("div");
      row.dataset.i = s.first + k;
      paint(box, TICK);
      box.dataset.act = "toggle";
      box.setAttribute("aria-label", "Tick " + it.text);
      left.appendChild(make("div", "item", it.text));
      left.appendChild(make("div", "panel", it.panel));
      words.appendChild(left);
      if (it.action) { words.appendChild(make("div", "action", it.action)); }
      words.dataset.act = "current";
      row.appendChild(box);
      row.appendChild(words);
      if (it.view) {
        var eye = make("button", "eye");
        paint(eye, EYE);
        eye.dataset.act = "look";
        eye.setAttribute("aria-label", "Look at " + it.text);
        row.appendChild(eye);
      }
      main.appendChild(row);
    });
    var track = $("track");
    track.textContent = "";
    s.items.forEach(function () { track.appendChild(make("i")); });
    seen = -1;
  }

  function buildIndex(main) {
    var group = "";
    notice(main);
    sections.filter(inPlay).forEach(function (s) {
      if (s.group !== group) { group = s.group; main.appendChild(make("h2", "heading", group)); }
      var b = make("button", "entry");
      b.dataset.section = s.index;
      paint(b, RING);
      b.appendChild(make("span", "", s.name));
      b.appendChild(make("small"));
      main.appendChild(b);
    });
  }

  // Letting a phone in. What it needs comes in our address, which only our windows get: X-Plane
  // shows datarefs to every web page on this PC.
  function buildPhone(main) {
    var on = +given.get("phone") || 0, at = given.get("at"), card = make("section", "card about"), pick = make("div", "pick");
    card.appendChild(make("p", "", "Use CheckDeck on a phone, a tablet or in a browser"));
    card.appendChild(make("p", "", "It shows the same checklist and can tick, move on and look. It cannot change the checklist file."));
    [[0, "Off"], [1, "On this PC"], [2, "Home network"]].forEach(function (o) {
      var b = make("button", "", o[1]);
      b.dataset.phone = o[0];
      b.setAttribute("aria-pressed", o[0] === on);
      pick.appendChild(b);
    });
    card.appendChild(pick);
    main.appendChild(card);
    if (!on) { return; }
    card = make("section", "card about");
    if (!at) {
      card.appendChild(make("p", "", "It did not start"));
      card.appendChild(make("p", "", "Another program may be using its place on the network. Turn it off and on again."));
      main.appendChild(card);
      return;
    }
    card.appendChild(make("p", "", on === 2 ? "On the phone, open" : "In a browser on this PC, open"));
    card.appendChild(make("p", "at", "http://" + at));
    card.appendChild(make("p", "", "and type this code once:"));
    card.appendChild(make("p", "code", given.get("code")));
    var row = make("div"), b = make("button", "", "New code");
    b.dataset.phone = "code";
    row.appendChild(b);
    card.appendChild(row);
    main.appendChild(card);
    card = make("section", "card about");
    card.appendChild(make("p", "", "Good to know"));
    if (on === 2) { card.appendChild(make("p", "", "The phone has to be in the same network as this PC. Windows may ask whether X-Plane may use the network: allow private ones. What is sent is not encrypted, so leave this off in a network you share with strangers.")); }
    card.appendChild(make("p", "", "It stays on until you turn it off here. A new code shuts out whoever has the old one."));
    main.appendChild(card);
  }
  // On the phone: the code, once.
  function buildPair(main) {
    var form = make("form", "card about pair"), field = make("label", "field"), i = make("input"), row = make("div"), b = make("button", "go", "Connect");
    form.appendChild(make("p", "", "Type the code"));
    form.appendChild(make("p", state.wrong ? "bad" : "", state.wrong || "CheckDeck in X-Plane shows it: press the phone at the top of its window."));
    field.appendChild(make("span", "", "Code"));
    i.type = "text"; i.maxLength = 12; i.autocomplete = "off"; i.spellcheck = false; i.setAttribute("autocapitalize", "characters");
    field.appendChild(i);
    form.appendChild(field);
    b.type = "submit";
    row.appendChild(b);
    form.appendChild(row);
    form.onsubmit = function (e) { e.preventDefault(); deck.pair(i.value); };
    main.appendChild(form);
    i.focus();
  }

  function buildSettings(main) {
    var about = make("div", "card about"), buttons = make("div"), card = make("div", "card");
    about.appendChild(make("p", "", state.profile ? state.name || "Checklist" : "No checklist"));
    about.appendChild(make("p", "", remote ? "In X-Plane" : state.file || state.note));
    [["edit-files", "Checklists"], ["links", "Show linked items"], ["reload", "Read the file again"]].forEach(function (x) {
      if (remote || x[0] === "links" && !state.profile || x[0] === "edit-files" && !secret) { return; }
      var b = make("button", "", x[1]);
      b.dataset.go = x[0];
      buttons.appendChild(b);
    });
    about.appendChild(buttons);
    main.appendChild(about);
    SETTINGS.forEach(function (x) {
      if (x[0] === "own_frame" && !ours || remote && REMOTE.indexOf(x[0]) < 0) { return; }
      var line = make("div", "set"), pick = make(x[2] ? "div" : "button", x[2] ? "pick" : "switch");
      var words = make("span", "", x[1]);
      if (x[3] && liveries()) { words.appendChild(make("small", "", x[3])); }
      line.appendChild(words);
      (x[2] || []).forEach(function (o) {
        var b = make("button", "", o[1]);
        b.dataset.setting = x[0];
        b.dataset.value = o[0];
        pick.appendChild(b);
      });
      if (!x[2]) {
        pick.setAttribute("role", "switch");
        pick.setAttribute("aria-label", x[1]);
        pick.dataset.setting = x[0];
      }
      line.appendChild(pick);
      card.appendChild(line);
    });
    main.appendChild(card);
    if (state.version) { main.appendChild(make("p", "hint", "CheckDeck " + state.version)); }
  }

  // For whoever writes the checklist: what each item waits for, and what the aircraft says.
  function buildLinks(main) {
    var all = [], links = state.links || [];
    sections.forEach(function (s) { s.items.forEach(function (it) { all.push([s, it]); }); });
    if (!links.length) { say(main, "Nothing is linked", "Add “when: dataref = value” under an item in the checklist file, and it ticks itself."); return; }
    var last = null;
    links.forEach(function (l) {
      if (!all[l.item]) { return; }                 // of a checklist that is not here yet, or not any more
      var s = all[l.item][0], it = all[l.item][1], box = make("div", "link");
      if (s !== last) { last = s; main.appendChild(make("h2", "heading", s.name)); }
      box.appendChild(make("b", "", it.text));
      box.appendChild(make("small", "", "Line " + it.line));
      l.when.forEach(function (w, k) {
        box.appendChild(make("span", "want", w.text));
        var v = make("span", "now-is");
        v.dataset.link = l.item + "." + k;
        box.appendChild(v);
      });
      main.appendChild(box);
    });
  }
  // What does not work in this checklist, and that the rest does.
  function buildTrouble(main) {
    var card = make("section", "card about");
    card.appendChild(make("p", "", "The rest of the checklist works"));
    card.appendChild(make("p", "", "Tick what is listed here by hand. An update of the aircraft may have renamed something, or a line in the checklist file cannot be read." + (secret ? " To mend one, press the pencil, then the item, and link it again." : "")));
    main.appendChild(card);
    state.profile.problems.forEach(function (t, k) {
      if (!k) { main.appendChild(make("h2", "heading", "Checklist file")); }
      var box = make("div", "link");
      box.appendChild(make("b", "", t.charAt(0).toUpperCase() + t.slice(1)));
      main.appendChild(box);
    });
    sections.forEach(function (s) {
      var headed = false;
      s.items.forEach(function (it, k) {
        if (state.met[s.first + k] !== -2 && !it.problem) { return; }
        if (!headed) { headed = true; main.appendChild(make("h2", "heading", s.name)); }
        var box = make("div", "link");
        box.appendChild(make("b", "", it.text));
        box.appendChild(make("small", "", "Line " + it.line));
        if (it.problem) { box.appendChild(make("span", "why", "Left out, " + it.problem)); }
        else {
          box.appendChild(make("span", "why", "This aircraft does not have what it looks at:"));
          (it.lines || []).forEach(function (l) { if (/^when\s*:/i.test(l)) { box.appendChild(make("span", "why want", l.slice(l.indexOf(":") + 1).trim())); } });
        }
        main.appendChild(box);
      });
    });
  }

  function drawLinks() {
    (state.links || []).forEach(function (l) {
      l.when.forEach(function (w, k) {
        var e = document.querySelector('[data-link="' + l.item + "." + k + '"]'), missing = w.now === null;
        if (!e) { return; }
        e.textContent = missing ? "Not found" : "Now " + w.now;
        e.className = "now-is " + (missing ? "missing" : state.met[l.item] === 1 ? "yes" : "no");
      });
    });
  }

  function editButton(word, act) { var b = make("button", "", word); b.dataset.go = act; return b; }
  function say(main, title, text, button) {
    var m = make("div", "message");
    paint(m, svg('<circle cx="12" cy="12" r="9" stroke-dasharray="3 3.283"/>'));
    m.appendChild(make("p", "", title));
    m.appendChild(make("p", "", text));
    if (button) { m.appendChild(button); }
    main.appendChild(m);
  }

  // ---- the livery ----

  function liveries() { return state.livery ? state.livery.liveries : 0; }
  function liveryName(name) { return name || "The aircraft's own paint"; }
  // X-Plane's picture of it, from the livery's folder. Without one, or when it does not load, a plain aircraft.
  function picture(path) {
    var box = make("span", "pic"), i;
    paint(box, PLANE);
    if (!path) { return box; }
    i = make("img");
    i.alt = "";
    i.loading = "lazy";
    i.onload = function () { box.classList.add("there"); };
    i.src = (/^([a-z]:)?\//i.test(path) ? "file:///" : "../../../../") + path.replace(/^\//, "").split("/").map(function (p, k) { return !k && /^[a-z]:$/i.test(p) ? p : encodeURIComponent(p); }).join("/");
    box.appendChild(i);
    return box;
  }
  // Which checklist this livery uses, and the way to change that. Or, when the livery changed and
  // there are ticks to lose, the question.
  function drawLivery(main) {
    var offer = main && state.livery_offer, line = main && !offer && secret && liveries(), l = state.livery || {}, box = $("uses"), ask = $("offer");
    var n = main ? state.ticks.filter(Boolean).length : 0, key = [offer, line, l.name, l.picture, state.name, n].join("|");
    box.hidden = !line;
    ask.hidden = !offer;
    if (box.dataset.key === key) { return; }
    box.dataset.key = key;
    box.textContent = ask.textContent = "";
    var words = make("div");
    if (line) {
      words.appendChild(make("b", "", state.name || "Checklist"));
      words.appendChild(make("small", "", l.name ? "Livery: " + l.name : liveryName("")));
      box.appendChild(picture(l.picture));
      box.appendChild(words);
      paint(box, GO);
    }
    if (offer) {
      var top = make("div", "in"), row = make("div", "btn");
      words.appendChild(make("b", "", "This livery uses " + offer));
      words.appendChild(make("small", "", "Changing starts from the top. You have " + ticks(n) + " here."));
      if (secret) { top.appendChild(picture(l.picture)); }
      top.appendChild(words);
      [["checklist/stay", "Stay with this one", ""], ["checklist/change", "Change", "go"]].forEach(function (x) {
        var b = make("button", x[2], x[1]);
        b.onclick = function () { deck.fire(x[0]); };
        row.appendChild(b);
      });
      ask.appendChild(top);
      ask.appendChild(row);
    }
  }

  function ticks(n) { return n === 1 ? "1 tick" : n + " ticks"; }

  // ---- drawing ----

  function draw() {
    var live = state.status === "live", some = live && state.profile, main = $("view");
    if (state.status === "waiting" && given.get("open") === "phone" && !built) { return; }      // back in a moment, on that page
    if (!live || (!some && view !== "settings" && view !== "phone" && view !== "edit-new" && view !== "edit-files" && view !== "edit-liveries")) { view = "list"; }
    document.documentElement.dataset.size = live || remote ? state["settings/text_size"] : 1;
    if (some && sections.of !== state.profile) { sections = flatten(state.profile); sections.of = state.profile; }
    var here = some ? sections[state.section] : null, editing = editor.is(view);
    editor.heard();
    if (editing !== editor.is(view)) { return; }           // it turned the page, and drew that

    var list = view === "list", aside = view === "settings" || view === "links" || view === "trouble", phone = view === "phone";
    document.documentElement.dataset.frame = ours && live && state.window_own_frame ? "own" : "theirs";
    var out = state.window_popped_out, word = out ? "Move back into X-Plane" : "Move to its own window";
    $("pop").hidden = !(ours && live && (out || state.window_own_frame));   // X-Plane's frame has a button for it
    $("pop").title = word;
    $("pop").setAttribute("aria-label", word);
    $("pop").classList.toggle("in", !!out);
    var files = view === "edit-new" || view === "edit-files" || view === "edit-liveries";
    $("title").disabled = !some || files;
    $("prev").disabled = $("following").disabled = !some;
    $("reset").disabled = !some || !state.ticks.some(Boolean);
    $("settings").disabled = !live;
    $("title").firstElementChild.textContent = view === "settings" ? "Settings" : phone ? "Phone or browser" : view === "links" ? "Linked items" : view === "trouble" ? "Needs a look" : view === "index" ? "All sections" : editing ? editor.title(view) : here ? here.name : "CheckDeck";
    $("title").lastElementChild.style.display = some && !aside && !phone && !files ? "" : "none";
    $("title").setAttribute("aria-expanded", view === "index" || view === "edit-lists");
    $("reset").hidden = $("settings").hidden = editing;
    $("edit").hidden = $("phone").hidden = editing || !secret;
    $("phone").disabled = !live;
    $("phone").classList.toggle("on", !!+given.get("phone"));
    $("phone").setAttribute("aria-expanded", phone);
    $("edit").disabled = !live;
    $("choose").hidden = !some || !secret || view !== "index";
    $("tools").hidden = !editing;
    if (!editing && !$("word").dataset.keep) { $("word").hidden = true; }
    $("settings").setAttribute("aria-expanded", aside);
    document.querySelector(".where").hidden = !here || !list;
    document.querySelector("footer").hidden = !here || !list;
    if (here) {
      $("count").textContent = ticked(here) + " of " + here.count;
      $("resetOne").disabled = !ticked(here);
      $("resetOne").lastElementChild.textContent = ticks(ticked(here));
      $("resetAll").lastElementChild.textContent = ticks(state.ticks.filter(Boolean).length);
    }

    drawLivery(some && list);
    // Another livery brings no other checklist while this one is being changed.
    var busy = editing && view !== "edit-files" && view !== "edit-liveries";
    if (!live) { told = null; } else if (ours && told !== busy) { told = busy; deck.set("editing", +busy); }

    if (editing) { menu(""); }
    var bar = $("choices"), ahead = here && sections[here.index + 1];
    bar.hidden = !(here && view === "list" && (here.choice || (ahead && ahead.choice)));
    if (!bar.hidden && bar.dataset.of !== state.profile.choices.join("|")) {
      bar.dataset.of = state.profile.choices.join("|");
      bar.textContent = "";
      state.profile.choices.forEach(function (c, k) { var b = make("button", "", c); b.dataset.choice = k; bar.appendChild(b); });
    }
    Array.prototype.forEach.call(bar.children, function (b, k) { b.setAttribute("aria-pressed", k === state.choice); });

    var key = [state.status, view, state.revision, state["settings/text_size"], view === "list" ? state.section : state.choice, view === "links" && !!state.links, view === "trouble" && state.met.map(function (m) { return m === -2 ? 1 : ""; }).join(""), state.note, state.wrong, editing && editor.key()].join();
    if (built !== key) {
      built = key;
      if (!editing) { main.textContent = ""; main.scrollTop = 0; }
      main.classList.toggle("editing", editing);
      if (editing) { if (page !== view) { main.scrollTop = 0; } page = view; editor.build(main, view); even(); }
      else if (!live) {
        if (state.status === "code") { buildPair(main); }
        else if (state.status === "absent") { say(main, "The CheckDeck plugin is not running", "Turn it on in Plugins > Plugin Admin."); }
        else { say(main, "Looking for X-Plane", remote ? "This page follows the checklist in X-Plane. The phone at the top of CheckDeck's window there has to be on." : "This page follows the checklist in X-Plane."); }
      } else if (phone) { buildPhone(main); }
      else if (view === "settings") { buildSettings(main); }
      else if (!some) {
        if (/, line \d/.test(state.note)) { say(main, "The checklist has a mistake in it", state.note); }
        else { say(main, state.note || "No checklist", remote ? "Make or pick one in CheckDeck's window in X-Plane." : "Make one here, or put a checkdeck.txt in the aircraft's folder and choose Settings, Read the file again.", secret && editButton("Make a checklist", "edit-new")); }
      } else if (view === "index") { buildIndex(main); }
      else if (view === "links") { if (state.links) { buildLinks(main); } }
      else if (view === "trouble") { buildTrouble(main); }
      else { buildList(main, here); }
      if (!editing) { page = view; }
    }
    if (editing) { editor.draw(); return; }
    if (view === "links") { drawLinks(); }
    main.querySelectorAll(".switch").forEach(function (b) { b.setAttribute("aria-checked", !!state["settings/" + b.dataset.setting]); });
    main.querySelectorAll(".pick [data-setting]").forEach(function (b) { b.setAttribute("aria-pressed", state["settings/" + b.dataset.setting] === +b.dataset.value); });
    main.querySelectorAll(".entry").forEach(function (b) {
      var s = sections[+b.dataset.section], n = ticked(s);
      b.lastElementChild.textContent = n + " of " + s.count;
      b.querySelector(".arc").style.strokeDasharray = 100 * n / s.count + " 100";
      b.classList.toggle("full", n === s.count);
      b.classList.toggle("here", s === here);
    });
    if (some && view === "index") { drawNotice(sections.filter(inPlay)); }
    if (!here || !list) { return; }
    drawNotice([here]);

    var bits = $("track").children, first = seen < 0, moved = 0;
    main.querySelectorAll(".row").forEach(function (row) {
      var i = +row.dataset.i, t = state.ticks[i], now = i === state.current, it = here.items[i - here.first];
      var odd = t === 1 && state.met[i] === 0;       // ticked by hand, and the aircraft says otherwise
      row.classList.toggle("done", !!t);
      row.classList.toggle("now", now);
      row.classList.toggle("odd", odd);
      var warn = state.met[i] === -2 || !!it.problem, panel = row.querySelector(".panel");
      if (warn !== row.classList.contains("warn")) {
        row.classList.toggle("warn", warn);
        if (warn) { paint(row.firstElementChild, WARN); } else { row.firstElementChild.lastElementChild.remove(); }
      }
      row.title = !warn ? "" : state.met[i] === -2 ? "Cannot check itself: tick it by hand" : "A line of this item was left out";
      panel.textContent = odd ? "Not set in the aircraft yet" : it.panel;
      row.firstElementChild.setAttribute("aria-pressed", !!t);
      var eye = row.querySelector(".eye");
      if (eye) { eye.setAttribute("aria-pressed", state.look_at === i); }
      bits[i - here.first].className = (t ? "done " : "") + (now ? "now" : "");
      if (now && seen !== i) { seen = i; moved = row; }
    });
    if (first) { even(); } else if (moved) { slide(true); }
    if (moved) { moved.scrollIntoView({ block: "center", behavior: first ? "auto" : "smooth" }); }
    var full = finished = ticked(here) === here.count, none = !sections.some(function (s) { return s.index < here.index && !s.group && inPlay(s); }), last = !sections.some(function (s) { return s.index > here.index && !s.group && inPlay(s); });
    $("next").textContent = full ? "Next section" : "Done, look at next";
    $("next").disabled = full && (!!here.group || last);
    $("look").hidden = full && state.look_at < 0;
    $("before").hidden = !$("look").hidden;
    $("before").disabled = none;
    $("look").lastElementChild.textContent = state.look_at >= 0 ? "Look back" : "Look";
    $("look").setAttribute("aria-pressed", state.look_at >= 0);
    $("look").title = $("look").lastElementChild.textContent;
    $("look").setAttribute("aria-label", $("look").title);
    $("look").disabled = state.look_at < 0 && !state.current_has_view;
  }

  // ---- what the pilot does ----

  function show(v) {
    if (view === "links") { deck.watch("links", false); state.links = null; }
    view = v;
    if (v === "links") { deck.watch("links", true); }
    draw();
  }
  $("uses").onclick = function () { editor.begin(); show("edit-files"); };
  function menu(which) {
    [["menu", "reset"], ["editMenu", "edit"]].forEach(function (m) { $(m[0]).hidden = m[0] !== which; $(m[1]).setAttribute("aria-expanded", m[0] === which); });
  }

  $("title").onclick = function () {
    if (view === "edit-lists") { editor.leave(); }
    else if (editor.is(view)) { editor.quiet(); show("edit-lists"); }
    else { show(view === "list" ? "index" : "list"); }
  };
  function openEditor(e) {
    var b = e.target.closest("[data-open]");
    if (!b) { return; }
    menu("");
    editor.begin();
    if (b.dataset.open === "section") { editor.addSection(); } else { show(b.dataset.open); }
  }
  $("editMenu").onclick = $("choose").onclick = openEditor;
  $("edit").onclick = function () { if (state.profile) { menu($("editMenu").hidden ? "editMenu" : ""); } else { show("edit-files"); } };
  $("settings").onclick = function () { show(view === "settings" || view === "links" || view === "trouble" ? "list" : "settings"); };
  $("phone").onclick = function () { show(view === "phone" ? "list" : "phone"); };
  $("prev").onclick = function () { show("list"); deck.fire("section/previous"); };
  $("following").onclick = function () { show("list"); deck.fire("section/next"); };
  $("reset").onclick = function () { menu($("menu").hidden ? "menu" : ""); };
  $("resetOne").onclick = function () { menu(""); deck.fire("section/reset"); };
  $("resetAll").onclick = function () { menu(""); show("list"); deck.fire("checklist/reset"); };
  document.addEventListener("pointerdown", function (e) { if (!e.target.closest(".menu, #reset, #edit")) { menu(""); } });
  document.addEventListener("keydown", function (e) { if (e.key === "Escape") { menu(""); } });
  // X-Plane's browser opens a menu of its own, such as Back and Print. On a phone or in a browser it is the user's.
  if (ours) { document.addEventListener("contextmenu", function (e) { e.preventDefault(); }, true); }
  $("back").onclick = function () { deck.fire("back"); };
  $("look").onclick = function () { deck.fire("look"); };
  $("before").onclick = function () { deck.fire("section/previous"); };
  $("next").onclick = function () { deck.fire(finished ? "section/next" : "next_and_look"); };
  $("choices").onclick = function (e) { if (e.target.dataset.choice) { deck.set("choice", +e.target.dataset.choice); } };
  $("view").onclick = function (e) {
    var b = e.target.closest("[data-act],[data-section],[data-setting],[data-go],[data-phone]");
    if (!b) { return; }
    var d = b.dataset;
    if (d.phone) {                // the plugin does it, and opens this page anew with what came of it
      deck.edit(0, d.phone === "code" ? "phone_code" : "phone " + d.phone);
      return;
    }
    if (d.section) { deck.set("section", +d.section); show("list"); return; }
    if (d.setting) { deck.set("settings/" + d.setting, d.value === undefined ? +!state["settings/" + d.setting] : +d.value); return; }
    if (d.go) {
      if (d.go === "reload") { deck.fire("checklist/reload"); }
      else { show(d.go); }
      return;
    }
    var i = +b.closest(".row").dataset.i;
    if (d.act === "look" && state.look_at === i) { deck.set("look_at", -1); return; }
    if (d.act === "look") { deck.set("current", i); deck.set("look_at", i); }
    else { deck.set(d.act, i); }
  };
  window.addEventListener("resize", even);
  if (document.fonts) { document.fonts.ready.then(even); }

  // Without X-Plane's frame the top of the page moves the window. The plugin follows the
  // mouse itself: under a moving window the page's own coordinates are no use. The buttons
  // up there are a handle too, as they fill it, so letting go after a move is no click. The
  // plugin calls carried() once the window has moved; a flick is over before that.
  if (ours) {
    var held = false, moved = false, x = 0, y = 0, tells = false;             // tells: moves say which button is down
    var drop = function () { if (held) { held = false; frame("drop"); } };
    var went = function (e) { if (held && Math.max(Math.abs(e.clientX - x), Math.abs(e.clientY - y)) > 4) { moved = true; } };
    window.carried = function () { if (held) { moved = true; } };
    $("top").addEventListener("pointerdown", function (e) {
      drop();
      moved = false;
      if (e.button === 0 && !e.target.closest(".menu") && document.documentElement.dataset.frame === "own") { held = true; x = e.clientX; y = e.clientY; frame("drag"); }
    });
    ["corner", "right", "bottom", "left"].forEach(function (side) {
      $("pull-" + side).addEventListener("pointerdown", function (e) { drop(); if (e.button === 0) { held = true; x = e.clientX; y = e.clientY; frame(side); } });
    });
    // The new size is on its way to the screen: the plugin takes its cover off the window.
    window.addEventListener("resize", function () { requestAnimationFrame(function () { requestAnimationFrame(function () { if (window.xplane && xplane.frame) { xplane.frame("fits"); } }); }); });
    window.addEventListener("pointerup", function (e) { went(e); drop(); });
    window.addEventListener("pointercancel", drop);
    window.addEventListener("pointermove", function (e) { if (held && e.buttons) { tells = true; went(e); } else if (tells) { drop(); } });
    $("top").addEventListener("click", function (e) {
      if (moved && e.detail) { e.stopPropagation(); e.preventDefault(); }          // detail 0: from the keyboard
      moved = false;
    }, true);
    $("close").onclick = function () { deck.fire("window/hide"); };
    $("pop").onclick = function () { deck.fire("window/pop_out"); };
  }

  var editor = CheckDeckEditor({ make: make, svg: svg, paint: paint, picture: picture, liveryName: liveryName, show: show, draw: draw, ours: ours, away: away, view: function () { return view; },
    state: function () { return state; }, deck: function () { return deck; }, sections: function () { return sections; } });

  if (given.get("open") === "phone") { view = "phone"; }
  deck = CheckDeck.connect({ key: secret, change: function (s) { state = s; draw(); } });
}());
