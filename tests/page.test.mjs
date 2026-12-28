// The real page against a small stand-in for the plugin that answers when it is told to: what
// happens when a pilot is faster than X-Plane, or the checklist changes under an open editor.
//   node --test tests/
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { JSDOM } from "jsdom";

const from = process.env.PAGE || new URL("../page/", import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, "$1");
const read = (f) => readFileSync(`${from}/${f}`, "utf8");
const item = (text, action = "", ...lines) => ({ text, action, panel: "", heading: "", lines, view: lines.some((l) => l.startsWith("at:")) });
const checklist = (choices, ...sections) => ({ name: "Test", choices, problems: [], sections: sections.map(([name, items, more]) => ({ name, choice: "", group: "", items, ...more })) });
const copy = (x) => JSON.parse(JSON.stringify(x));

function open(profile) {
  const dom = new JSDOM(read("index.html").replace(/<script.*<\/script>/g, ""), { url: "http://localhost/index.html?key=secret", runScripts: "outside-only", pretendToBeVisual: true });
  const w = dom.window, d = w.document;
  w.Element.prototype.scrollIntoView = () => {};
  w.TextEncoder = TextEncoder;
  w.matchMedia = () => ({ matches: false, addEventListener() {} });
  const p = { sent: [], set: [], waiting: [], tell: null };
  const s = p.state = { status: "live", ticks: [], met: [], current: 0, choice: 0, look_at: -1, section: 0, note: "", name: "Test", file: "Aircraft/x/checkdeck.txt", revision: 7, "settings/text_size": 1, livery: { name: "", liveries: 0 },
    edit_state: { id: 0, revision: 7, error: "", section: -1, item: -1, undo: 0, pick: { step: "" }, watch: { step: "" }, files: [], others: [], liveries: [] } };
  const items = () => s.profile.sections.flatMap((x) => x.items);
  const at = (n) => { for (const [k, x] of s.profile.sections.entries()) { if (n < x.items.length) { return [k, n]; } n -= x.items.length; } return [-1, -1]; };
  function load(q) { s.profile = copy(q); s.ticks = items().map(() => 0); s.met = items().map(() => -1); }
  load(profile);
  p.tell = () => { p.change({ ...s, edit_state: { ...s.edit_state } }); };
  p.load = (q) => { load(q); s.revision++; p.tell(); };                    // read again, or another aircraft
  p.step = (what, more) => { s.edit_state[what] = { step: "", ...more }; p.tell(); };
  p.answer = (after) => {                                                       // the oldest request that waits
    const { id, words, of } = p.waiting.shift(), [first, ...rest] = words.split("\n"), [verb, a, b] = first.split(" ");
    const e = Object.assign(s.edit_state, { id, error: "", section: -1, item: -1 }), q = copy(s.profile), [k, n] = at(+a);
    if (!/^(pick|watch|files)/.test(verb)) {
      if (of !== s.revision) { e.error = "The checklist changed in the meantime."; e.revision = s.revision; p.tell(); return; }
      if (verb === "item") { const [text, action = "", panel = ""] = rest[0].split(" | "); Object.assign(q.sections[k].items[n], { text, action, panel, lines: rest.slice(1) }); e.section = k; e.item = +a; }
      else if (verb === "remove") { q.sections[k].items.splice(n, 1); e.section = k; }
      else if (verb === "add") { q.sections[+a].items.push(item(rest[0])); e.section = +a; e.item = +b + 1; }
      else if (verb === "remove_list") { q.sections.splice(+a, 1); e.section = Math.min(+a, q.sections.length - 1); }
      else if (verb === "move") { const x = q.sections[k].items; x.splice(n + +b, 0, ...x.splice(n, 1)); e.section = k; e.item = +a + +b; }
      else if (verb === "about") { q.choices = rest[0].slice(9).split(" | ").filter(Boolean); }
      else { assert.fail("the stand-in does not know " + verb); }
      load(q);
      s.revision++;
    }
    e.revision = s.revision;
    if (after) { after(); } else { p.tell(); }
  };
  p.all = () => { while (p.waiting.length) { p.answer(); } };
  w.eval(`var CheckDeck = {}; ${read("edit.js")}; window.CheckDeckEditor = CheckDeckEditor; window.CheckDeck = CheckDeck;`);
  w.CheckDeck.connect = ({ change }) => {
    p.change = change;
    return { state: s, fire() {}, watch() {}, set(name, v) { p.set.push([name, v]); }, edit(id, words) { if (s.status !== "live") { return false; } p.sent.push(words); p.waiting.push({ id, words, of: s.revision }); return true; } };
  };
  w.eval(read("app.js"));
  p.tell();
  p.press = (sel, n = 0) => { const b = d.querySelectorAll(sel)[n]; assert.ok(b, "no " + sel); d.activeElement.blur(); b.click(); };
  p.type = (name, text) => { const f = d.querySelector(`[data-field="${name}"]`); f.focus(); f.value = text; f.dispatchEvent(new w.Event("input", { bubbles: true })); return f; };
  p.leave = (f) => { f.dispatchEvent(new w.Event("change", { bubbles: true })); f.blur(); };
  p.edit = (n) => { p.press("#edit"); p.press('[data-open="edit"]'); p.press('.row [data-edit="item"]', 2 * n); };       // the words and the arrow of each row
  p.names = () => items().map((i) => i.text + (i.action ? "=" + i.action : ""));
  p.word = () => (d.getElementById("word").hidden ? "" : d.getElementById("word").textContent);
  p.d = d;
  p.close = () => w.close();
  return p;
}
const THREE = checklist([], ["One", [item("A"), item("B"), item("C")]], ["Two", [item("D")]], ["Three", [item("E")]]);
function run(name, profile, how) { test(name, () => { const p = open(profile); try { how(p); } finally { p.close(); } }); }

run("a change is saved", THREE, (p) => {
  p.edit(1);
  p.leave(p.type("action", "ON"));
  p.all();
  assert.deepEqual(p.names(), ["A", "B=ON", "C", "D", "E"]);
});

run("a late answer does not turn the next change onto the item before", THREE, (p) => {
  p.edit(0);
  p.leave(p.type("text", "A2"));
  p.press('[data-edit="list_back"]');
  p.press('.row [data-edit="item"]', 2);
  p.leave(p.type("action", "ON"));
  p.all();
  assert.deepEqual(p.names(), ["A2", "B=ON", "C", "D", "E"]);
  assert.equal(p.d.querySelector('[data-field="text"]').value, "B");
});

run("pressing Delete twice deletes one", THREE, (p) => {
  p.press("#edit"); p.press('[data-open="edit"]'); p.press('[data-edit="list"]');
  p.press('[data-edit="remove_list"]'); p.press('[data-edit="remove_list"]');
  p.all();
  assert.equal(p.state.profile.sections.length, 2);
});

run("what was typed does not go into another checklist", THREE, (p) => {
  p.edit(0);
  const f = p.type("text", "Typed");
  p.load(checklist([], ["Other", [item("X", "OFF"), item("Y")]]));
  p.leave(f);
  if (p.d.activeElement) { p.d.activeElement.blur(); }
  p.all();
  assert.deepEqual(p.names(), ["X=OFF", "Y"]);
  assert.match(p.word(), /changed outside/);
});

run("typing goes on while the change before is saved", THREE, (p) => {
  p.edit(0);
  p.leave(p.type("text", "A2"));
  p.type("action", "HALF");
  p.all();
  const f = p.d.activeElement;
  assert.equal(f.dataset.field + f.value, "actionHALF");
  f.blur();
  p.all();
  assert.deepEqual(p.names().slice(0, 2), ["A2=HALF", "B"]);
});

run("a place in the cockpit goes to the item it was asked for", THREE, (p) => {
  p.edit(0);
  p.press('[data-edit="pick"]');
  p.all();
  p.step("pick", { step: "first" });
  p.press("#title");                       // away from it, without Done
  p.all();
  p.press('[data-edit="open"]');
  p.press('.row [data-edit="item"]', 2);
  p.step("pick", { step: "done", at: "1 2 3", eye: "0 0 0", zoom: "50" });
  p.all();
  assert.ok(p.state.profile.sections[0].items.every((i) => !i.lines.length));
});

run("and is saved there when all goes well", THREE, (p) => {
  p.edit(1);
  p.press('[data-edit="pick"]');
  p.all();
  p.step("pick", { step: "done", at: "1 2 3", eye: "0 0 0", zoom: "50" });
  p.all();
  assert.deepEqual(p.state.profile.sections[0].items.map((i) => i.lines), [[], ["at: 1 2 3"], []]);
});

run("Link it again keeps the link until there is a new one", checklist([], ["One", [item("A", "ON", "when: a/b = 1")]]), (p) => {
  p.edit(0);
  p.press('[data-edit="relink"]');
  p.all();
  assert.deepEqual(p.state.profile.sections[0].items[0].lines, ["when: a/b = 1"]);
  p.press('[data-edit="relink_end"]');
  assert.ok(p.d.querySelector('[data-edit="relink"]'));
  p.press('[data-edit="relink"]');
  p.press('[data-edit="watch"]');
  p.all();
  p.step("watch", { step: "found", count: 1, found: [{ name: "c/d", was: 0, now: 1, when: "c/d = 1" }] });
  p.press('[data-edit="use"].found');
  p.all();
  assert.deepEqual(p.state.profile.sections[0].items[0].lines, ["when: c/d = 1"]);
});

run("a change that is too long says so, and the next one is saved", checklist([], ["One", [item("A", "", ...Array(6000).fill("at: 0 0 -1")), item("B")]]), (p) => {
  p.edit(0);
  p.leave(p.type("action", "ON"));
  assert.equal(p.waiting.length, 0);
  assert.match(p.word(), /too much/);
  p.press('[data-edit="list_back"]');
  p.press('.row [data-edit="item"]', 2);
  p.leave(p.type("action", "ON"));
  p.all();
  assert.deepEqual(p.names(), ["A", "B=ON"]);
});

run("X-Plane going away with something unsaved is told", THREE, (p) => {
  p.edit(0);
  p.leave(p.type("text", "A2"));
  p.leave(p.type("action", "ON"));
  p.state.status = "waiting";
  p.tell();
  assert.match(p.word(), /may not be saved/);
});

run("choices are those of this checklist", checklist(["ILS", "Visual"], ["One", [item("A")], { choice: "ILS" }]), (p) => {
  p.load(checklist(["VOR", "RNAV"], ["One", [item("A")], { choice: "VOR" }]));
  assert.deepEqual([...p.d.querySelectorAll("#choices button")].map((b) => b.textContent), ["VOR", "RNAV"]);
});

run("a saved change is no licence for the next one when another checklist came right after", THREE, (p) => {
  p.edit(0);
  p.leave(p.type("text", "A2"));
  p.leave(p.type("action", "ON"));
  p.answer(() => p.load(checklist([], ["Other", [item("Y")]])));
  p.all();
  assert.deepEqual(p.names(), ["Y"]);
});

run("nothing can be typed while the numbers change", THREE, (p) => {
  p.edit(0);
  p.press('[data-edit="remove"]');
  assert.ok([...p.d.querySelectorAll("#view input")].every((i) => i.disabled));
  p.all();
  assert.deepEqual(p.names(), ["B", "C", "D", "E"]);
  p.press('.row [data-edit="item"]', 0);
  assert.ok([...p.d.querySelectorAll("#view input")].every((i) => !i.disabled));
});

run("a row held while another checklist comes moves nothing in it", THREE, (p) => {
  p.press("#edit"); p.press('[data-open="edit"]');
  const w = p.d.defaultView, grip = p.d.querySelector(".grip");
  grip.setPointerCapture = () => {};
  grip.dispatchEvent(new w.MouseEvent("pointerdown", { bubbles: true, clientY: 0 }));
  p.load(checklist([], ["X", [item("1")]], ["Y", [item("2")]], ["Z", [item("3")]]));
  p.d.dispatchEvent(new w.MouseEvent("pointerup", { bubbles: true, clientY: 300 }));
  assert.ok(!p.sent.some((x) => x.startsWith("move")));
});

run("taking out a choice does not rename the one after the next", checklist(["Old", "ILS", "RNAV"], ["One", [item("A")]]), (p) => {
  p.press("#edit"); p.press('[data-open="edit-lists"]'); p.press('[data-edit="about"]');
  p.leave(p.type("choice0", ""));
  assert.ok(p.d.querySelector('[data-field="choice1"]').disabled);
  p.all();
  p.leave(p.type("choice0", "LOC"));
  p.all();
  assert.deepEqual(p.state.profile.choices, ["LOC", "RNAV"]);
});

run("Cancel keeps the link, also after typing another", checklist([], ["One", [item("A", "ON", "when: a/b = 1")]]), (p) => {
  const link = () => p.state.profile.sections[0].items[0].lines;
  p.edit(0);
  p.press('[data-edit="relink"]'); p.press('[data-edit="typing"]');
  p.leave(p.type("when", "c/d = 1"));
  p.press('[data-edit="relink_end"]');
  p.all();
  assert.deepEqual(link(), ["when: a/b = 1"]);
  p.press('[data-edit="relink"]'); p.press('[data-edit="typing"]');
  p.leave(p.type("when", "c/d = 1"));
  p.press('[data-edit="typed"]');
  p.all();
  assert.deepEqual(link(), ["when: c/d = 1"]);
});

run("the plugin is told to stop placing, whatever went wrong before", THREE, (p) => {
  p.edit(0);
  p.press('[data-edit="pick"]');
  p.all();
  p.step("pick", { step: "first" });
  p.leave(p.type("action", "x".repeat(70000)));
  p.press('[data-edit="pick_end"]');
  p.all();
  assert.equal(p.sent.at(-1), "pick_end");
  p.step("pick", { step: "" });
  p.press('[data-edit="tour"]');
  p.all();
  p.step("pick", { step: "first" });
  p.press('[data-edit="tour_skip"]'); p.press('[data-edit="tour_end"]');
  p.all();
  assert.equal(p.sent.at(-1), "pick_end");
});

run("and also when the checklist turns out to be another one", THREE, (p) => {
  p.edit(0);
  p.press('[data-edit="pick"]');
  p.all();
  p.step("pick", { step: "first" });
  p.leave(p.type("action", "ON"));
  p.press('[data-edit="pick_end"]');
  p.state.revision++;
  p.all();
  assert.equal(p.sent.at(-1), "pick_end");
});
