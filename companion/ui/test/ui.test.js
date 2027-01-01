"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const test = require("node:test");
const { Backend, findCompanion, knowsWindow } = require("../backend");
const languages = require("../languages");
const words = require("../renderer/words");

const read = (f) => fs.readFileSync(path.join(__dirname, "..", f), "utf8");

test("a command line is split into words and put together again", () => {
  for (const [line, want] of [
    ["", []],
    ["  a  b ", ["a", "b"]],
    ['openrgb -d "my case" -c FF0000', ["openrgb", "-d", "my case", "-c", "FF0000"]],
    [`a 'b "c"' d\\ e ""`, ["a", 'b "c"', "d e", ""]],
    ["$HOME ~ | x", ["$HOME", "~", "|", "x"]],
  ]) {
    assert.deepEqual(words.split(line), want);
    assert.deepEqual(words.split(words.join(want)), want);
  }
  assert.deepEqual(words.split(words.join(["C:\\x", 'q"', "'", "a\tb"])), ["C:\\x", 'q"', "'", "a\tb"]);
  assert.throws(() => words.split('a "b'));
});

test("English and German are complete, every text is used", () => {
  const en = JSON.parse(read("locales/en.json"));
  const source = read("renderer/app.js") + read("renderer/index.html");
  for (const f of fs.readdirSync(path.join(__dirname, "..", "locales"))) {
    const m = JSON.parse(read(`locales/${f}`));
    if (f === "de.json") assert.deepEqual(Object.keys(m), Object.keys(en), f);
    for (const k of Object.keys(m)) { // other languages may lack texts
      assert.ok(k in en, `${f}: unknown key ${k}`);
      assert.deepEqual((m[k].match(/\{\w+\}/g) ?? []).sort(), (en[k].match(/\{\w+\}/g) ?? []).sort(), `${f}: ${k}`);
    }
  }
  for (const [, k] of source.matchAll(/(?:data-t="|\bt\(")([\w.]+)"/g)) assert.ok(k in en, `no text for ${k}`);
  for (const k of Object.keys(en)) {
    const built = /^(commands\.(dnd|working|free|away|default)|service\.(running|running_once|stopped|missing))$/.test(k);
    assert.ok(built || source.includes(`"${k}"`), `${k} is not used`);
  }
});

test("the language is found, and a new file is all a translation needs", (t) => {
  const known = ["de", "en", "pt", "pt-BR"];
  for (const [wanted, want] of [
    [["de-AT"], "de"], [["de_AT.UTF-8"], "de"], [["pt-br"], "pt-BR"], [["pt-PT"], "pt"],
    [["", undefined, "sv", "de"], "de"], [["sv"], "en"], [[], "en"], [["C"], "en"],
  ]) assert.equal(languages.pick(wanted, known), want, String(wanted));

  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "doormutex-ui-"));
  t.after(() => fs.rmSync(dir, { recursive: true }));
  fs.writeFileSync(path.join(dir, "en.json"), '{"yes":"yes","no":"no"}');
  fs.writeFileSync(path.join(dir, "fr.json"), '{"yes":"oui"}');
  assert.deepEqual(languages.texts("fr", dir), { yes: "oui", no: "no" });
  assert.deepEqual(languages.names(dir), [["en", "English"], ["fr", "Français"]]);
});

test("the companion is found without ~/.local/bin in PATH", () => {
  const env = { HOME: "/home/u", PATH: "/usr/bin" };
  assert.equal(findCompanion(env, (p) => p.startsWith("/home/u/")), "/home/u/.local/bin/doormutex-companion");
  assert.equal(findCompanion(env, (p) => p.startsWith("/usr/bin")), "/usr/bin/doormutex-companion");
  assert.equal(findCompanion(env, () => false), null);
  assert.equal(findCompanion({ ...env, DOORMUTEX_COMPANION: "/x" }, () => false), "/x");
});

test("a companion that is too old does not hide a newer one", (t) => {
  const env = { HOME: "/home/u", PATH: "/home/u/.local/bin:/usr/bin" };
  const both = (p) => p.startsWith("/home/u/") || p.startsWith("/usr/bin");
  assert.equal(findCompanion(env, both, () => true), "/home/u/.local/bin/doormutex-companion");
  assert.equal(findCompanion(env, both, (p) => p.startsWith("/usr/bin")), "/usr/bin/doormutex-companion");
  assert.equal(findCompanion(env, both, () => false), "/home/u/.local/bin/doormutex-companion"); // the window then says why

  assert.equal(knowsWindow(fake(t, "process.stdin.resume();")), true);
  assert.equal(knowsWindow(fake(t, `console.error('doormutex-companion: unknown command "ui-backend"'); process.exit(1);`)), false);
  assert.equal(knowsWindow("/nonexistent/doormutex-companion"), false);
});

function fake(t, body) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "doormutex-ui-"));
  t.after(() => fs.rmSync(dir, { recursive: true }));
  const p = path.join(dir, "fake");
  fs.writeFileSync(p, `#!${process.execPath}\n${body}`, { mode: 0o755 });
  return p;
}

test("answers find their calls, whatever their order", async (t) => {
  const events = [];
  const b = new Backend(fake(t, `
    const calls = [];
    console.log(JSON.stringify({ event: "state", data: process.argv.slice(2) }));
    console.log("no json");
    require("node:readline").createInterface({ input: process.stdin }).on("line", (l) => {
      calls.push(JSON.parse(l));
      if (calls.length < 2) return;
      console.log(JSON.stringify({ id: calls[1].id, error: "bad " + calls[1].method }));
      console.log(JSON.stringify({ id: calls[0].id, result: calls[0].params }));
    });`), ["-config", "x"], (name, data) => events.push([name, data]));
  const first = b.call("one", { a: 1 });
  await assert.rejects(b.call("two"), /bad two/);
  assert.deepEqual(await first, { a: 1 });
  assert.deepEqual(events, [["state", ["ui-backend", "-config", "x"]]]);
  const waiting = b.call("three");
  b.close();
  await assert.rejects(waiting);
  await assert.rejects(b.call("four"));
  assert.equal(events[1][0], "stopped");
});

test("an old companion or none is reported, not waited for", async (t) => {
  for (const program of [fake(t, 'console.error("unknown command"); process.exit(1)'), "/nonexistent"]) {
    const why = await new Promise((resolve) => {
      const b = new Backend(program, [], (name, data) => name === "stopped" && resolve(data));
      b.call("info").catch(() => {});
    });
    assert.match(why, /unknown command|ENOENT/);
  }
});
