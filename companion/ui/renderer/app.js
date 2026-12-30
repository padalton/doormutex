"use strict";

const $ = (sel) => document.querySelector(sel);
const $$ = (sel) => [...document.querySelectorAll(sel)];
const PAGES = ["overview", "apps", "commands", "settings", "diagnosis"];
const STATUSES = ["dnd", "working", "free", "away", "default"];
const DOTS = { dnd: "bad", working: "warn", free: "good" };

let texts = {};
let lang = "en";
let info = {};
let config = null;
let service = null;
let page = "overview";
let online = false;

function t(key, args = {}) {
  return (texts[key] ?? key).replace(/\{(\w+)\}/g, (_, k) => args[k] ?? "");
}

async function call(method, params) {
  const r = await window.companion.call(method, params);
  if (!r.ok) throw new Error(r.error);
  return r.result;
}

let noticeTimer;
function notice(text, error = false) {
  const n = $("#notice");
  n.textContent = text;
  n.classList.toggle("error", error);
  n.hidden = false;
  clearTimeout(noticeTimer);
  if (!error) noticeTimer = setTimeout(() => { n.hidden = true; }, 6000);
}

// Runs what a button does: the button is off meanwhile, errors are shown.
async function act(button, fn) {
  if (button) button.disabled = true;
  try {
    return await fn();
  } catch (err) {
    notice(err.message, true);
    return undefined;
  } finally {
    if (button) button.disabled = false;
  }
}

function el(tag, props = {}, ...children) {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...children);
  return e;
}

/* Overview */

function showLight(light) {
  const lamps = { red: "", yellow: "", green: "" };
  switch (light) {
    case "red": lamps.red = "on"; break;
    case "yellow": lamps.yellow = "on"; break;
    case "green": lamps.green = "on"; break;
    case "green_blink": lamps.green = "on blink"; break;
    case "red_yellow": lamps.red = "on"; lamps.yellow = "on"; break;
    case "red_yellow_alternate": lamps.red = "on blink"; lamps.yellow = "on alt"; break;
    case "yellow_blink": lamps.yellow = "on blink"; break;
  }
  for (const [colour, cls] of Object.entries(lamps)) $(`#light .${colour}`).className = `lamp ${colour} ${cls}`;
}

function showState(st) {
  online = true;
  showHub();
  showLight(st.light);
  $("#light").setAttribute("aria-label", st.summary);
  $("#summary").textContent = st.summary;
  const [reason, ...rest] = st.text.split(" · ");
  $("#reason").textContent = reason;
  $("#until").textContent = rest.join(" · ");
}

function showOffline(why) {
  online = false;
  showHub();
  showLight("off");
  $("#light").setAttribute("aria-label", t("hub.offline"));
  $("#summary").textContent = t("hub.offline");
  $("#reason").textContent = "";
  $("#until").textContent = why ?? "";
}

function showHub() {
  $("#hub-dot").className = `dot ${online ? "good" : "bad"}`;
  $("#hub-text").textContent = t(online ? "hub.online" : "hub.offline");
}

function media(m, ignored = []) {
  const parts = [];
  if (m.active) parts.push(t("live.on", { apps: (m.apps ?? []).join(", ") }));
  if (ignored.length) parts.push(t("live.ignored", { apps: ignored.join(", ") }));
  return parts.join(" · ") || t("live.off");
}

async function showLive() {
  try {
    const l = await call("live");
    $("#live-mic").textContent = media(l.microphone, l.ignored ?? []);
    $("#live-cam").textContent = media(l.camera);
    $("#live-lock").textContent = t(l.locked ? "yes" : "no");
  } catch (err) {
    $("#live-mic").textContent = err.message;
  }
}

/* Microphone apps */

function showApps(list) {
  $("#app-empty").hidden = list.length > 0;
  $("#app-list").hidden = list.length === 0;
  $("#app-list").replaceChildren(...list.map((a) => {
    const box = el("input", { type: "checkbox", checked: !a.ignored });
    const when = a.last
      ? t("apps.last", { time: new Date(a.last).toLocaleString(lang, { dateStyle: "medium", timeStyle: "short" }) })
      : t("apps.never");
    box.addEventListener("change", () => act(box, async () => {
      try {
        showApps(await call("apps.set", { name: a.name, ignored: !box.checked }));
        notice(t(a.ignored ? "apps.now_red" : "apps.now_ignored", { app: a.name }));
      } catch (err) {
        box.checked = !a.ignored;
        throw err;
      }
    }));
    return el("li", {},
      el("div", { className: "grow" }, el("div", { textContent: a.name }), el("div", { className: "muted", textContent: when })),
      el("label", {}, box, t("apps.red")));
  }));
}

/* Commands */

function showCommands() {
  $("#command-list").replaceChildren(...STATUSES.map((s) => {
    const input = el("input", { id: `cmd-${s}`, spellcheck: false, value: words.join(config.on_status?.[s] ?? []) });
    input.placeholder = t(s === "default" ? "commands.none" : "commands.use_default");
    const result = el("p", { className: "muted result" });
    const run = el("button", { type: "button", textContent: t("commands.try") });
    const refresh = () => {
      run.disabled = !input.value.trim();
      result.textContent = "";
      input.classList.remove("bad");
    };
    input.addEventListener("input", refresh);
    input.addEventListener("change", () => findProgram(input, result));
    run.addEventListener("click", async () => {
      run.disabled = true;
      result.textContent = t("commands.running");
      try {
        await call("command.run", { args: commandWords(input) });
        result.textContent = t("commands.ok");
      } catch (err) {
        result.textContent = t("commands.failed", { error: err.message });
      }
      run.disabled = false;
    });
    refresh();
    findProgram(input, result);
    return el("div", { className: "command" },
      el("label", { htmlFor: input.id }, el("span", { className: `dot ${DOTS[s] ?? ""}` }), t(`commands.${s}`)),
      el("div", { className: "row" }, input, run), result);
  }));
}

function commandWords(input) {
  try {
    return words.split(input.value);
  } catch {
    input.classList.add("bad");
    throw new Error(t("commands.quote"));
  }
}

async function findProgram(input, result) {
  if (!input.value.trim()) return;
  try {
    await call("command.find", { args: commandWords(input) });
  } catch (err) {
    input.classList.add("bad");
    result.textContent = t("commands.failed", { error: err.message });
  }
}

/* Settings */

function showSettings() {
  $("#welcome").hidden = config.exists;
  $("#hub").value = config.hub;
  $("#token").value = "";
  $("#token").disabled = config.token_fixed;
  $("#token").placeholder = config.token_set ? t("settings.token_set") : "";
  $("#token").required = !config.token_set;
  $("#notify").checked = config.notify;
  $("#ignore").value = words.join(config.ignore ?? []);
  $("#poll").value = config.poll;
  $("#interval").value = config.interval;
  $("#hub-open").hidden = !config.hub;
  if (config.hub) $("#hub-open").href = config.hub;
}

// showTexts puts a language into the page; what is typed already stays.
function showTexts(l) {
  ({ texts, lang } = l);
  document.documentElement.lang = lang;
  for (const e of $$("[data-t]")) e.textContent = t(e.dataset.t);
  $("#language").replaceChildren(
    el("option", { value: "", textContent: t("settings.language_system") }),
    ...l.languages.map(([code, name]) => el("option", { value: code, textContent: name, lang: code })));
  $("#language").value = l.choice;
  showHub();
}

async function showGoogle() {
  let accounts = [];
  try {
    accounts = (await call("google.accounts")) ?? [];
  } catch { /* no hub, or a token without a calendar: nothing to offer */ }
  $("#google").hidden = accounts.length === 0;
  $("#google-list").replaceChildren(...accounts.map((a) => {
    const good = a.connected && !a.login_expired;
    const button = el("button", { type: "button", textContent: t(good ? "google.again" : "google.sign_in") });
    button.addEventListener("click", () => act(button, async () => {
      notice(t("google.browser"));
      await call("google.login", { name: a.name });
      notice(t("google.done", { account: a.name }));
      await showGoogle();
    }));
    return el("li", {},
      el("span", { className: `dot ${good && !a.error ? "good" : good ? "warn" : "bad"}` }),
      el("div", { className: "grow", textContent: a.error ? `${a.name} – ${a.error}` : a.name }), button);
  }));
}

// save sends the whole config with the changes. The service reads its config
// at the start only.
async function save(changes) {
  config = await call("config.save", { ...config, ...changes });
  service = await call("service");
  if (service.managed && service.active) {
    await call("service", { action: "restart" });
    notice(t("saved.restarted"));
  } else {
    notice(t(service.managed ? "saved.not_running" : "saved.test"));
  }
}

/* Diagnosis */

async function showDiagnosis(action) {
  $("#version").textContent = info.version;
  $("#config-path").textContent = info.config;
  $("#problem-label").hidden = $("#problem").hidden = !config?.problem;
  $("#problem").textContent = config?.problem ?? "";
  service = await call("service", action ? { action } : {});
  const state = !service.installed ? "missing" : !service.active ? "stopped" : service.enabled ? "running" : "running_once";
  $("#service-text").textContent = t(`service.${state}`) + (service.managed ? "" : ` ${t("service.other")}`);
  $("#service-buttons").hidden = !service.installed || !service.managed;
  $("#service-restart").textContent = t(service.active ? "service.restart" : "service.start");
  $("#service-enable").hidden = service.enabled;
  $("#service-disable").hidden = !service.enabled;
  $("#log").textContent = (await call("log")).trim() || t("diagnosis.no_log");
  $("#log").scrollTop = $("#log").scrollHeight;
}

/* Pages */

async function open(name) {
  page = name;
  $("#notice").hidden = true;
  for (const p of PAGES) $(`#${p}`).hidden = p !== name;
  for (const b of $$("nav button")) {
    if (b.dataset.page === name) b.setAttribute("aria-current", "page");
    else b.removeAttribute("aria-current");
  }
  $("main").scrollTop = 0;
  if (name === "overview") await showLive();
  if (name === "apps") showApps(await call("apps"));
  if (name === "commands") showCommands();
  if (name === "settings") {
    showSettings();
    await showGoogle();
  }
  if (name === "diagnosis") await showDiagnosis();
}

function broken(why) {
  const missing = why === "companion-missing";
  for (const p of PAGES) $(`#${p}`).hidden = true;
  $("aside").inert = true;
  $("#broken").hidden = false;
  $("#broken-text").textContent = t(missing ? "broken.missing" : "broken.stopped");
  $("#broken-detail").textContent = missing ? "" : why;
}

async function start() {
  $("#broken").hidden = true;
  $("aside").inert = false;
  showOffline();
  try {
    await call("connect");
    info = await call("info");
  } catch (err) {
    broken(err.message);
    return;
  }
  try {
    config = await call("config");
  } catch (err) { // the file can't be read as YAML: show why, change nothing
    config = { exists: true, problem: err.message };
    for (const p of ["commands", "settings"]) $(`nav [data-page=${p}]`).disabled = true;
    await act(null, () => open("diagnosis"));
    return;
  }
  for (const b of $$("nav button")) b.disabled = false;
  await act(null, () => open(config.exists && config.token_set ? page : "settings"));
}

function wire() {
  for (const b of $$("nav button")) b.addEventListener("click", () => act(null, () => open(b.dataset.page)));
  for (const b of $$("[data-light]")) {
    b.addEventListener("click", () => act(b, async () => {
      const args = [b.dataset.light];
      if (args[0] !== "auto") args.push($("#set-until").value);
      showState(await call("set", { args }));
    }));
  }
  for (const b of $$("[data-pomodoro]")) {
    b.addEventListener("click", () => act(b, async () => showState(await call("pomodoro", { args: [b.dataset.pomodoro] }))));
  }
  for (const b of $$("[data-action]")) b.addEventListener("click", () => act(b, () => showDiagnosis(b.dataset.action)));
  $("#log-reload").addEventListener("click", (e) => act(e.target, () => showDiagnosis()));
  $("#retry").addEventListener("click", start);
  $("#language").addEventListener("change", (e) => act(e.target, async () => {
    showTexts(await window.companion.setLanguage(e.target.value));
    $("#token").placeholder = config.token_set ? t("settings.token_set") : "";
    await call("connect"); // the light's texts come from the companion
    await showGoogle();
  }));
  $("#hub-test").addEventListener("click", (e) => act(e.target, async () => {
    const st = await call("hub.test", { hub: $("#hub").value, token: $("#token").value });
    notice(t("settings.test_ok", { state: st.summary }));
  }));
  $("#settings-form").addEventListener("submit", (e) => {
    e.preventDefault();
    act(e.submitter, async () => {
      let ignore;
      try {
        ignore = words.split($("#ignore").value);
      } catch {
        throw new Error(t("commands.quote"));
      }
      await save({
        hub: $("#hub").value, token: $("#token").value, notify: $("#notify").checked, ignore,
        poll: Number($("#poll").value), interval: Number($("#interval").value),
      });
      showSettings();
      await showGoogle();
    });
  });
  $("#command-form").addEventListener("submit", (e) => {
    e.preventDefault();
    act(e.submitter, async () => {
      const on = {};
      for (const s of STATUSES) {
        const w = commandWords($(`#cmd-${s}`));
        if (w.length) on[s] = w;
      }
      await save({ on_status: on });
      showCommands();
    });
  });
  window.companion.onEvent((name, data) => {
    if (name === "state") showState(data);
    if (name === "offline") showOffline(data);
    if (name === "stopped") broken(data);
  });
  setInterval(() => {
    if (document.hidden || !$("#broken").hidden) return;
    if (page === "overview") showLive();
    if (page === "apps" && !$("#app-list").contains(document.activeElement)) call("apps").then(showApps, () => {});
  }, 2000);
}

(async () => {
  showTexts(await window.companion.texts());
  wire();
  await start();
})();
