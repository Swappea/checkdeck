// Typing. X-Plane 12.4 on Windows hands a page the keys that go down and up, but not always
// the letters they make, and then a text field stays empty. So: when a printable key brings no
// letter, we put it in ourselves, and keep doing so. Where letters come by themselves this
// never starts.
(function () {
  "use strict";
  var self = null;             // does the browser type by itself? Shows at the first letter
  var waiting = null, last = 0;

  function editable(e) { return e && e.tagName === "INPUT" && !e.readOnly && !e.disabled; }
  function put(field, letter) {
    if (document.activeElement !== field) { field.focus(); }
    document.execCommand("insertText", false, letter);
  }
  function settle() {
    if (!waiting) { return; }
    var w = waiting;
    waiting = null;
    self = false;
    put(w.field, w.letter);
  }
  function came() { waiting = null; if (self === null) { self = true; } }

  addEventListener("keydown", function (e) {
    settle();
    last = Date.now();
    if (!editable(e.target) || !e.key || e.key.length !== 1 || e.ctrlKey || e.metaKey || e.altKey || e.isComposing) { return; }
    if (self === false) { e.preventDefault(); put(e.target, e.key); }
    else if (self === null) { waiting = { field: e.target, letter: e.key }; }
  }, true);
  addEventListener("keypress", came, true);
  addEventListener("beforeinput", came, true);
  addEventListener("keyup", settle, true);

  // Keys that X-Plane gave to the plugin, because the page did not get them at all.
  window.typed = function (code) {
    var field = document.activeElement;
    if (Date.now() - last < 150 || !editable(field)) { return; }
    if (code === 8) { document.execCommand("delete"); }
    else if (code === 13 || code === 9) { field.dispatchEvent(new KeyboardEvent("keydown", { key: "Enter", bubbles: true })); last = 0; }
    else if (code >= 32 && code !== 127) { document.execCommand("insertText", false, String.fromCharCode(code)); }
  };
}());
