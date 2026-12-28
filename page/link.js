// The line between a page and the CheckDeck plugin, over X-Plane's own web API.
// Used by our page, and by any other page that wants to follow the checklist:
//
//   const deck = CheckDeck.connect({ change(state) { … } });      // and key, to edit
//   deck.set("look_at", 12);
//   deck.fire("next");
//
// state: { status, profile, and every dataref in READS by its name }
// profile: the checklist itself, { name, choices, sections: [{ name, choice, group, items }] }
// status: "waiting" (no X-Plane), "absent" (X-Plane without the plugin), "live"
//
// Everything goes through one WebSocket: X-Plane's plain HTTP route refuses the
// browser's permission question (OPTIONS) that a write from a page would ask first.
var CheckDeck = (function () {
  "use strict";
  var READS = ["revision", "json", "name", "file", "note", "ticks", "met", "items", "items_done", "current", "current_has_view",
    "section", "choice", "look_at", "settings/self_tick", "settings/look_back_seconds", "settings/text_size",
    "settings/open_with_aircraft", "settings/aircraft_folder_first", "settings/own_frame", "settings/auto_next", "window_own_frame", "window_popped_out", "edit_state", "keyboard", "livery_info", "livery_offer", "version"];
  var OTHERS = ["toggle", "reset_section", "links", "edit", "window_drag", "editing"];
  var TEXTS = ["json", "name", "file", "note", "links", "edit_state", "livery_info", "livery_offer", "version"], PARSED = { json: "profile", links: "links", edit_state: "edit_state", livery_info: "livery" };

  function text(base64) {
    var raw = atob(base64), bytes = new Uint8Array(raw.length);
    for (var i = 0; i < raw.length; i++) { bytes[i] = raw.charCodeAt(i); }
    return new TextDecoder().decode(bytes).replace(/\0+$/, "");
  }

  function connect(options) {
    var host = options.host || "127.0.0.1:8086";
    var state = { status: "waiting", ticks: [], met: [], current: -1, choice: 0, look_at: -1, profile: null };
    var ids = {}, names = {}, commands = {}, socket = null, request = 0, timer = 0, stopped = false, raw = {};

    function tell() { options.change(state); }
    function status(s) { if (state.status !== s) { state.status = s; tell(); } }
    function again(ms) { clearTimeout(timer); if (!stopped) { timer = setTimeout(start, ms); } }
    function send(type, params) {
      if (!socket || socket.readyState !== 1) { return false; }
      socket.send(JSON.stringify({ req_id: ++request, type: type, params: params }));
      return true;
    }

    // Ids are new every session, and the list is empty for the first seconds of one.
    function start() {
      var query = READS.concat(OTHERS).map(function (n) { return "filter[name]=checkdeck/" + n; }).join("&");
      fetch("http://" + host + "/api/v2/datarefs?" + query).then(function (r) {
        return r.ok ? r.json() : { data: [] };
      }).then(function (body) {
        ids = {}; names = {}; commands = {};
        (body.data || []).forEach(function (d) {
          var n = d.name.slice("checkdeck/".length);
          ids[n] = d.id; names[d.id] = n;
        });
        if (!READS.concat(OTHERS).every(function (n) { return ids[n] !== undefined; })) { status("absent"); again(3000); return; }
        open();
      }).catch(function () { status("waiting"); again(3000); });
    }

    function open() {
      var s = socket = new WebSocket("ws://" + host + "/api/v2");
      s.onopen = function () {
        send("dataref_subscribe_values", { datarefs: READS.map(function (n) { return { id: ids[n] }; }) });
      };
      s.onmessage = function (e) {
        var m = JSON.parse(e.data);
        if (m.type !== "dataref_update_values") { return; }
        Object.keys(m.data).forEach(function (id) { take(names[id], m.data[id]); });
        state.status = "live";
        tell();
      };
      s.onclose = function () { if (socket === s) { socket = null; status("waiting"); again(1500); } };
    }

    function take(name, value) {
      if (!name) { return; }
      if (TEXTS.indexOf(name) < 0) { state[name] = value; return; }
      if (raw[name] === value) { return; }
      raw[name] = value;
      var s = typeof value === "string" ? text(value) : "";
      if (!PARSED[name]) { state[name] = s; return; }
      try { s = s ? JSON.parse(s) : null; } catch (err) { s = null; }
      state[PARSED[name]] = s;
    }

    // Follow one more dataref for a while ("links": big, and only its own page needs it).
    function watch(name, on) {
      delete raw[name];
      send(on ? "dataref_subscribe_values" : "dataref_unsubscribe_values", { datarefs: [{ id: ids[name] }] });
    }

    // The same commands a Stream Deck key fires: next, next_and_look, back, look...
    function fire(name) {
      var base = "http://" + host + "/api/v2/";
      return (commands[name] ? Promise.resolve(commands[name]) : fetch(base + "commands?filter[name]=checkdeck/" + name)
        .then(function (r) { return r.json(); }).then(function (b) { return (commands[name] = b.data[0].id); }))
        .then(function (id) {
          // text/plain: X-Plane does not answer the question a browser asks before it sends JSON
          return fetch(base + "command/" + id + "/activate", { method: "POST", headers: { "Content-Type": "text/plain" }, body: '{"duration":0}' });
        }).catch(function () { commands = {}; });
    }

    // Change the checklist: "item 3\nBattery | ON", as in the plugin's Edit.h. The answer comes in
    // state.edit_state, with the same id. Needs options.key, from Output/preferences/CheckDeck.key.
    function edit(id, words) {
      var raw = new TextEncoder().encode(id + " " + state.revision + " " + options.key + "\n" + words + "\n.\n"), s = "";
      for (var i = 0; i < raw.length; i++) { s += String.fromCharCode(raw[i]); }
      return send("dataref_set_values", { datarefs: [{ id: ids.edit, value: btoa(s) }] });
    }

    start();
    return {
      edit: edit,
      state: state,
      fire: fire,
      watch: watch,
      set: function (name, value) { return send("dataref_set_values", { datarefs: [{ id: ids[name], value: value }] }); },
      close: function () { stopped = true; clearTimeout(timer); if (socket) { socket.close(); } }
    };
  }
  return { connect: connect };
}());
