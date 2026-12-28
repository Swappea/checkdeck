// The same line as link.js, for a phone or a browser: not over X-Plane's web API, but from the
// small server in the plugin (src/Phone.h), which hands this file out under the name link.js.
// It can tick, move on and look. It cannot change a checklist file.
var CheckDeck = (function () {
  "use strict";
  var KEEP = "checkdeck.code", SIZE = "checkdeck.size";
  function kept(name) { try { return localStorage.getItem(name) || ""; } catch (e) { return ""; } }
  function keep(name, v) { try { localStorage.setItem(name, v); } catch (e) { /* a private window: asked again next time */ } }

  function connect(options) {
    var state = { status: "waiting", ticks: [], met: [], current: -1, choice: 0, look_at: -1, profile: null };
    var code = kept(KEEP), timer = 0, line = null, heard = 0, order = Promise.resolve();
    state["settings/text_size"] = +(kept(SIZE) || 1);

    function tell() { options.change(state); }
    function status(s, wrong) { state.status = s; state.wrong = wrong || ""; tell(); }
    function again(ms) { clearTimeout(timer); timer = setTimeout(start, ms); }
    function take(text) {
      heard = Date.now();
      if (!text) { return; }
      var m = JSON.parse(text);
      if ("list" in m) { state.profile = m.list; }
      if (m.state) { Object.keys(m.state).forEach(function (k) { state[k] = m.state[k]; }); state.status = "live"; tell(); }
    }

    // One answer that never ends: a line of JSON for each change, an empty one now and then.
    function start() {
      clearTimeout(timer);
      if (line) { line.abort(); }
      if (!code) { status("code"); return; }
      var mine = line = new AbortController(), rest = "", words = new TextDecoder();
      heard = Date.now();
      fetch("/live", { headers: { "X-CheckDeck-Code": code }, signal: mine.signal }).then(function (r) {
        if (r.status === 401) { code = ""; keep(KEEP, ""); status("code", "That is not the code."); return null; }
        if (r.status === 429) { status("code", "Too many wrong codes. Wait a minute, then try again."); return null; }
        if (!r.ok) { throw new Error(); }
        keep(KEEP, code);
        var reader = r.body.getReader();
        return (function next() {
          return reader.read().then(function (part) {
            if (part.done) { throw new Error(); }
            var lines = (rest + words.decode(part.value, { stream: true })).split("\n");
            rest = lines.pop();
            lines.forEach(take);
            return next();
          });
        }());
      }).catch(function () { if (line === mine) { status("waiting"); again(2000); } });
    }
    // A phone that slept does not notice that nobody is there any more.
    function awake() { if (code && Date.now() - heard > 12000) { start(); } }
    setInterval(awake, 3000);
    document.addEventListener("visibilitychange", function () { if (!document.hidden) { awake(); } });

    // One after the other: "this item", then "look at it".
    // With the revision of the checklist on show, so that nothing is ticked in one that came since.
    function press(body) {
      var of = state.revision;
      order = order.then(function () {
        return fetch("/do", { method: "POST", headers: { "X-CheckDeck-Code": code, "X-CheckDeck-Revision": String(of), "Content-Type": "text/plain" }, body: body });
      }).catch(function () { /* the line says so too */ });
      return true;
    }

    setTimeout(start);
    return {
      state: state,
      fire: press,
      set: function (name, value) {
        if (name !== "settings/text_size") { return press(name + " " + value); }
        keep(SIZE, value);
        state[name] = value;
        tell();
        return true;
      },
      pair: function (typed) { code = typed.trim(); if (code) { start(); } },
      watch: function () { return false; },
      edit: function () { return false; }
    };
  }
  return { connect: connect, remote: true };
}());
