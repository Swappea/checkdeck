// The checklist, as the plugin has it. This page keeps nothing of its own: it
// shows the plugin's state and asks the plugin to change it.
(function () {
  "use strict";
  var $ = function (id) { return document.getElementById(id); };
  var EYE = '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M2 12s3.6-6.5 10-6.5S22 12 22 12s-3.6 6.5-10 6.5S2 12 2 12z"/><circle cx="12" cy="12" r="2.8"/></svg>';
  var deck, state = { status: "waiting" };
  var sections = [], shown = -1, built = null, lastCurrent = null;

  function make(tag, cls, content) {
    var e = document.createElement(tag);
    if (cls) { e.className = cls; }
    if (content) { e.textContent = content; }
    return e;
  }
  // Notes may carry <b> from the web version; here they are plain words.
  function plain(s) { return String(s || "").replace(/<[^>]*>/g, ""); }

  function flatten(profile) {
    var n = 0;
    return profile.sections.map(function (s) {
      var first = n;
      n += (s.items || []).length;
      return { data: s, first: first, count: n - first };
    });
  }
  function sectionOf(i) {
    for (var s = 0; s < sections.length; s++) { if (i >= sections[s].first && i < sections[s].first + sections[s].count) { return s; } }
    return -1;
  }
  function inPlay(s) {
    var c = sections[s].data.choice;
    return !c || c === state.profile.choices[state.choice];
  }
  function ticked(s) {
    var k = 0;
    for (var i = sections[s].first; i < sections[s].first + sections[s].count; i++) { if (state.ticks[i]) { k++; } }
    return k;
  }

  function build(s) {
    shown = s;
    var main = $("items"), sec = sections[s];
    main.textContent = "";
    if (sec.data.tip) { main.appendChild(make("p", "tip", plain(sec.data.tip))); }
    (sec.data.items || []).forEach(function (it, k) {
      var i = sec.first + k;
      if (it.head) { main.appendChild(make("h2", "", plain(it.head))); }
      var row = make("div", "item"), box = make("button", "box"), mid = make("div"), line = make("div", "line"), more = make("div", "more");
      row.dataset.i = i;
      box.dataset.act = "toggle";
      box.setAttribute("aria-label", "Tick " + it.do);
      line.appendChild(make("span", "name", it.do));
      line.appendChild(make("span", "set", it.set));
      line.dataset.act = "current";
      if (it.where) { more.appendChild(make("p", "", it.where)); }
      if (it.note) { more.appendChild(make("p", "note", plain(it.note))); }
      if (it.keys) { more.appendChild(make("p", "keys", it.keys)); }
      mid.appendChild(line); mid.appendChild(more);
      row.appendChild(box); row.appendChild(mid);
      if (it.at && it.at.length) {
        var eye = make("button", "eye");
        eye.innerHTML = EYE;
        eye.dataset.act = "look";
        eye.setAttribute("aria-label", "Show me " + it.do);
        row.appendChild(eye);
      }
      main.appendChild(row);
    });
    main.appendChild(make("p", "end"));
    main.scrollTop = 0;
  }

  function options() {
    var list = $("section");
    list.textContent = "";
    sections.forEach(function (s, k) {
      if (!s.count || !inPlay(k)) { return; }
      var o = make("option", "", s.data.name);
      o.value = k;
      var box = list;
      if (s.data.group) {
        box = list.lastElementChild;
        if (!box || box.label !== s.data.group) { box = make("optgroup"); box.label = s.data.group; list.appendChild(box); }
      }
      box.appendChild(o);
    });
  }

  function draw() {
    var live = state.status === "live" && state.profile;
    $("message").hidden = !!live;
    document.querySelector("footer").hidden = !live;
    document.querySelector("header").hidden = !live;
    if (!live) {
      $("items").textContent = ""; $("choices").hidden = true; built = null; shown = -1; lastCurrent = null;
      $("message").textContent = state.status === "live" ? (state.note || "No checklist for this aircraft") + ". Checklists go in X-Plane's Output/checkdeck folder."
        : state.status === "absent" ? "X-Plane is running, but the CheckDeck plugin is not." : "Looking for X-Plane…";
      return;
    }
    var key = state.revision + ":" + state.choice;
    if (built !== key) { built = key; sections = flatten(state.profile); shown = -1; options(); }
    var here = sectionOf(state.current);
    if (here < 0) { return; }
    if (here !== shown) { build(here); }
    $("section").value = here;
    var sec = sections[here], done = ticked(here);
    $("count").textContent = done + "/" + sec.count;

    // The approach buttons, on the approach pages only.
    var bar = $("choices"), want = state.profile.choices && state.profile.choices.length &&
      (sec.data.choice || (sections[here + 1] && sections[here + 1].data.choice));
    bar.hidden = !want;
    if (want && bar.childElementCount !== state.profile.choices.length) {
      bar.textContent = "";
      state.profile.choices.forEach(function (c, k) { var b = make("button", "", c); b.dataset.choice = k; bar.appendChild(b); });
    }
    Array.prototype.forEach.call(bar.children, function (b, k) { b.setAttribute("aria-pressed", k === state.choice); });

    Array.prototype.forEach.call(document.querySelectorAll(".item"), function (row) {
      var i = +row.dataset.i, t = state.ticks[i], now = i === state.current;
      row.classList.toggle("done", !!t);
      row.classList.toggle("now", now);
      row.querySelector(".box").textContent = t ? "✓" : "";
      row.querySelector(".box").setAttribute("aria-pressed", !!t);
      // Ticked by hand while the aircraft says otherwise: worth a word.
      var odd = t === 1 && state.met[i] === 0, s = row.querySelector(".still");
      if (odd && !s) { row.querySelector(".more").appendChild(make("p", "still", "The aircraft does not show this yet")); }
      if (!odd && s) { s.remove(); }
      var eye = row.querySelector(".eye");
      if (eye) { eye.setAttribute("aria-pressed", state.look_at === i); }
      if (now && lastCurrent !== i) { row.scrollIntoView({ block: "center" }); }
    });
    lastCurrent = state.current;
    var full = done === sec.count;
    document.querySelector(".end").textContent = full ? "All done. " + (sec.data.extra ? "" : "Press the orange button for the next checklist.") : "";
    $("next").textContent = full && !sec.data.extra ? "Next checklist" : "Tick, look at next";
    $("look").setAttribute("aria-pressed", state.look_at >= 0);
    $("look").disabled = state.look_at < 0 && !document.querySelector(".item.now .eye");
  }

  document.addEventListener("click", function (e) {
    var b = e.target.closest("[data-act],[data-choice]");
    if (!b) { return; }
    if (b.dataset.choice) { deck.set("choice", +b.dataset.choice); return; }
    var i = +b.closest(".item").dataset.i;
    if (b.dataset.act === "look") {
      if (state.look_at === i) { deck.set("look_at", -1); }
      else { deck.set("current", i); deck.set("look_at", i); }
    } else { deck.set(b.dataset.act, i); }
  });
  $("section").addEventListener("change", function () {
    var s = sections[+this.value], i = s.first;
    while (i < s.first + s.count - 1 && state.ticks[i]) { i++; }
    deck.set("current", i);
    this.blur();
  });
  $("prev").onclick = function () { deck.fire("previous_section"); };
  $("nextSection").onclick = function () { deck.fire("next_section"); };
  $("back").onclick = function () { deck.fire("back"); };
  $("look").onclick = function () { deck.fire("look"); };
  $("next").onclick = function () { deck.fire("next_and_look"); };

  var host = "127.0.0.1:8086";
  function begin() {
    deck = CheckDeck.connect({ host: host, change: function (s) { state = s; draw(); } });
  }
  begin();
}());
