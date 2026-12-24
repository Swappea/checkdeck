// The window. It keeps nothing of its own but which page is open: it shows the
// plugin's state and asks the plugin to change it.
(function () {
  "use strict";
  var $ = function (id) { return document.getElementById(id); };
  var EYE = '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M2 12s3.6-6.5 10-6.5S22 12 22 12s-3.6 6.5-10 6.5S2 12 2 12z"/><circle cx="12" cy="12" r="2.8"/></svg>';
  var TICK = '<i><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M5 12.5l5 5L19.5 7"/></svg></i>';
  var SETTINGS = [
    ["self_tick", "Tick items when the aircraft shows them done", [[1, "On"], [0, "Off"]]],
    ["look_back_seconds", "In flight, look back by itself after", [[3, "3 s"], [5, "5 s"], [10, "10 s"], [0, "Never"]]],
    ["text_size", "Text size", [[0, "Small"], [1, "Medium"], [2, "Large"]]],
    ["open_with_aircraft", "Open this window with the aircraft", [[1, "On"], [0, "Off"]]],
    ["aircraft_folder_first", "Look for a checklist first in", [[1, "Aircraft"], [0, "CheckDeck"]]]
  ];
  var deck, state = { status: "waiting" };
  var view = "list", sections = [], built = "", seen = -1, sure = 0;

  function make(tag, cls, text) {
    var e = document.createElement(tag);
    if (cls) { e.className = cls; }
    if (text) { e.textContent = text; }
    return e;
  }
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

  // One height for every row, in every checklist. The few long ones get smaller type to fit;
  // if that is still not enough (large text in a narrow window) all rows grow together.
  function even() {
    var main = $("view"), rows = main.querySelectorAll(".row"), high = 0;
    if (!rows.length) { return; }
    main.style.removeProperty("--row");
    var one = Math.ceil(parseFloat(getComputedStyle(main).fontSize) * 3.6) + 1;
    rows.forEach(function (r) {
      var panel = r.querySelector(".panel"), words = r.querySelector(".words");
      function fits() { return r.getBoundingClientRect().height <= one + 1 && panel.scrollWidth <= panel.clientWidth; }
      words.classList.remove("small", "smaller");
      if (!fits()) { words.classList.add("small"); if (!fits()) { words.classList.add("smaller"); } }
      high = Math.max(high, r.getBoundingClientRect().height);
    });
    main.style.setProperty("--row", (high <= one + 1 ? one : Math.ceil(high)) + "px");
  }

  // ---- the four pages ----

  function buildList(main, s) {
    s.items.forEach(function (it, k) {
      if (it.heading) { main.appendChild(make("h2", "heading", it.heading)); }
      var row = make("div", "row"), box = make("button", "box"), words = make("div", it.action ? "words" : "words alone"), left = make("div");
      row.dataset.i = s.first + k;
      box.innerHTML = TICK;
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
        eye.innerHTML = EYE;
        eye.dataset.act = "look";
        eye.setAttribute("aria-label", "Look at " + it.text);
        row.appendChild(eye);
      }
      main.appendChild(row);
    });
    even();
    seen = -1;
  }

  function buildIndex(main) {
    var group = "";
    sections.filter(inPlay).forEach(function (s) {
      if (s.group !== group) { group = s.group; main.appendChild(make("h2", "heading", group)); }
      var b = make("button", "entry");
      b.dataset.section = s.index;
      b.appendChild(make("span", "", s.name));
      b.appendChild(make("small"));
      main.appendChild(b);
    });
  }

  function buildSettings(main) {
    var about = make("div", "about");
    about.appendChild(make("p", "", state.profile ? state.name || "Checklist" : "No checklist"));
    about.appendChild(make("p", "", state.file || state.note));
    [["reload", "Read the file again"], ["links", "Show linked items"]].forEach(function (x) {
      if (x[0] === "links" && !state.profile) { return; }
      var b = make("button", "", x[1]);
      b.dataset.go = x[0];
      about.appendChild(b);
    });
    main.appendChild(about);
    SETTINGS.forEach(function (x) {
      var line = make("div", "set"), pick = make("div", "pick");
      line.appendChild(make("span", "", x[1]));
      x[2].forEach(function (o) {
        var b = make("button", "", o[1]);
        b.dataset.setting = x[0];
        b.dataset.value = o[0];
        pick.appendChild(b);
      });
      line.appendChild(pick);
      main.appendChild(line);
    });
  }

  // For whoever writes the checklist: what each item waits for, and what the aircraft says.
  function buildLinks(main) {
    var all = [], links = state.links || [];
    sections.forEach(function (s) { s.items.forEach(function (it) { all.push([s, it]); }); });
    if (!links.length) { say(main, "Nothing is linked", "Add “when: dataref = value” under an item in the checklist file, and it ticks itself."); return; }
    var last = null;
    links.forEach(function (l) {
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

  function say(main, title, text) {
    var m = make("div", "message");
    m.appendChild(make("p", "", title));
    m.appendChild(make("p", "", text));
    main.appendChild(m);
  }

  // ---- drawing ----

  function draw() {
    var live = state.status === "live", some = live && state.profile, main = $("view");
    if (!live || (!some && view !== "settings")) { view = "list"; }
    document.documentElement.dataset.size = live ? state["settings/text_size"] : 1;
    if (some && (!sections.of || sections.of !== state.revision)) { sections = flatten(state.profile); sections.of = state.revision; }
    var here = some ? sections[state.section] : null;

    $("title").disabled = $("prev").disabled = $("following").disabled = $("resetOne").disabled = $("resetAll").disabled = !some;
    $("settings").disabled = !live;
    $("title").firstElementChild.textContent = view === "settings" ? "Settings" : view === "links" ? "Linked items" : view === "index" ? "All checklists" : here ? here.name : "CheckDeck";
    $("title").setAttribute("aria-expanded", view === "index");
    $("settings").setAttribute("aria-expanded", view === "settings" || view === "links");
    $("settings").textContent = view === "settings" || view === "links" ? "Close" : "Settings";
    $("count").textContent = here ? (view === "list" ? ticked(here) + " of " + here.count + " done" : state.items_done + " of " + state.items + " done") : "";
    $("resetOne").hidden = view !== "list";
    document.querySelector("footer").hidden = !some || view !== "list";

    var bar = $("choices"), ahead = here && sections[here.index + 1];
    bar.hidden = !(here && view === "list" && (here.choice || (ahead && ahead.choice)));
    if (!bar.hidden && bar.childElementCount !== state.profile.choices.length) {
      bar.textContent = "";
      state.profile.choices.forEach(function (c, k) { var b = make("button", "", c); b.dataset.choice = k; bar.appendChild(b); });
    }
    Array.prototype.forEach.call(bar.children, function (b, k) { b.setAttribute("aria-pressed", k === state.choice); });

    var key = [state.status, view, state.revision, state["settings/text_size"], view === "list" ? state.section : state.choice, view === "links" && !!state.links, state.note].join();
    if (built !== key) {
      built = key;
      main.textContent = "";
      main.scrollTop = 0;
      if (!live) {
        if (state.status === "absent") { say(main, "The CheckDeck plugin is not running", "Turn it on in Plugins > Plugin Admin."); }
        else { say(main, "Looking for X-Plane", "This page follows the checklist in X-Plane."); }
      } else if (view === "settings") { buildSettings(main); }
      else if (!some) {
        if (/, line \d/.test(state.note)) { say(main, "The checklist has a mistake in it", state.note); }
        else { say(main, state.note || "No checklist", "Put a checkdeck.txt in the aircraft's folder, or a file in CheckDeck's checklists folder. Then choose Settings, Read the file again."); }
      } else if (view === "index") { buildIndex(main); }
      else if (view === "links") { if (state.links) { buildLinks(main); } }
      else { buildList(main, here); }
    }
    if (view === "links") { drawLinks(); }

    main.querySelectorAll(".pick button").forEach(function (b) { b.setAttribute("aria-pressed", state["settings/" + b.dataset.setting] === +b.dataset.value); });
    main.querySelectorAll(".entry").forEach(function (b) {
      var s = sections[+b.dataset.section], n = ticked(s);
      b.lastElementChild.textContent = n + " of " + s.count;
      b.classList.toggle("full", n === s.count);
      b.classList.toggle("here", s === here);
    });
    if (!here || view !== "list") { return; }

    main.querySelectorAll(".row").forEach(function (row) {
      var i = +row.dataset.i, t = state.ticks[i], now = i === state.current, it = here.items[i - here.first];
      var odd = t === 1 && state.met[i] === 0;       // ticked by hand, and the aircraft says otherwise
      row.classList.toggle("done", !!t);
      row.classList.toggle("now", now);
      row.classList.toggle("odd", odd);
      row.querySelector(".panel").textContent = odd ? "Not set in the aircraft yet" : it.panel;
      row.firstElementChild.setAttribute("aria-pressed", !!t);
      var eye = row.querySelector(".eye");
      if (eye) { eye.setAttribute("aria-pressed", state.look_at === i); }
      if (now && seen !== i) { seen = i; row.scrollIntoView({ block: "center" }); }
    });
    var full = ticked(here) === here.count, last = !sections.some(function (s) { return s.index > here.index && !s.group && inPlay(s); });
    $("next").textContent = full ? "Next checklist" : "Tick, look at next";
    $("next").disabled = full && (!!here.group || last);
    $("look").textContent = state.look_at >= 0 ? "Look back" : "Look";
    $("look").disabled = state.look_at < 0 && !state.current_has_view;
  }

  // ---- what the pilot does ----

  function show(v) {
    if (view === "links") { deck.watch("links", false); state.links = null; }
    view = v;
    if (v === "links") { deck.watch("links", true); }
    draw();
  }
  function unsure() { clearTimeout(sure); sure = 0; $("resetAll").textContent = "Reset all"; $("resetAll").className = ""; }

  $("title").onclick = function () { show(view === "list" ? "index" : "list"); };
  $("settings").onclick = function () { show(view === "settings" || view === "links" ? "list" : "settings"); };
  $("prev").onclick = function () { show("list"); deck.fire("previous_section"); };
  $("following").onclick = function () { show("list"); deck.fire("next_section"); };
  $("resetOne").onclick = function () { deck.fire("reset_section"); };
  $("resetAll").onclick = function () {      // hours of ticks: ask once more, right here
    if (sure) { unsure(); show("list"); deck.fire("reset_all"); return; }
    this.textContent = "Sure? Reset all";
    this.className = "sure";
    sure = setTimeout(unsure, 4000);
  };
  $("back").onclick = function () { deck.fire("back"); };
  $("look").onclick = function () { deck.fire("look"); };
  $("next").onclick = function () { deck.fire("next_and_look"); };
  $("choices").onclick = function (e) { if (e.target.dataset.choice) { deck.set("choice", +e.target.dataset.choice); } };
  $("view").onclick = function (e) {
    var b = e.target.closest("[data-act],[data-section],[data-setting],[data-go]");
    if (!b) { return; }
    var d = b.dataset;
    if (d.section) { deck.set("section", +d.section); show("list"); return; }
    if (d.setting) { deck.set("settings/" + d.setting, +d.value); return; }
    if (d.go) { if (d.go === "links") { show("links"); } else { deck.fire("reload"); } return; }
    var i = +b.closest(".row").dataset.i;
    if (d.act === "look" && state.look_at === i) { deck.set("look_at", -1); return; }
    if (d.act === "look") { deck.set("current", i); deck.set("look_at", i); }
    else { deck.set(d.act, i); }
  };
  window.addEventListener("resize", even);

  var host = "127.0.0.1:8086";
  function begin() { deck = CheckDeck.connect({ host: host, change: function (s) { state = s; draw(); } }); }
  begin();
}());
