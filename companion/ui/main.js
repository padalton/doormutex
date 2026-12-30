// The DoorMutex window: shows what the companion knows and changes its
// settings. All the work is done by the companion itself, see backend.js.
"use strict";

const { app, BrowserWindow, Menu, ipcMain, shell } = require("electron");
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
const { Backend, findCompanion } = require("./backend");

const PAGE = path.join(__dirname, "renderer", "index.html");
let win = null;
let backend = null;

function texts(lang) {
  const read = (l) => JSON.parse(fs.readFileSync(path.join(__dirname, "locales", `${l}.json`), "utf8"));
  const code = lang.toLowerCase().split(/[-_]/)[0];
  const known = fs.existsSync(path.join(__dirname, "locales", `${code}.json`)) ? code : "en";
  return { lang: known, texts: { ...read("en"), ...read(known) } };
}

// -config FILE is handed to the companion.
function companionArgs(argv) {
  const i = argv.findIndex((a) => a === "--config" || a === "-config");
  return i >= 0 && argv[i + 1] ? ["-config", path.resolve(argv[i + 1])] : [];
}

function send(event, data) {
  if (win && !win.isDestroyed()) win.webContents.send("event", event, data);
}

function connect() {
  backend?.close();
  const program = findCompanion();
  if (!program) {
    backend = null;
    return;
  }
  const b = new Backend(program, companionArgs(process.argv), (event, data) => {
    if (backend === b) send(event, data);
  });
  backend = b;
}

function createWindow() {
  win = new BrowserWindow({
    width: 1000,
    height: 720,
    minWidth: 640,
    minHeight: 480,
    show: false,
    title: "DoorMutex",
    icon: path.join(__dirname, "icon.png"),
    webPreferences: { preload: path.join(__dirname, "preload.js"), contextIsolation: true, sandbox: true, nodeIntegration: false },
  });
  win.once("ready-to-show", () => win.show());
  // The window shows its own page and nothing else; links open in the browser.
  win.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:\/\//.test(url)) shell.openExternal(url);
    return { action: "deny" };
  });
  win.webContents.on("will-navigate", (e) => e.preventDefault());
  win.webContents.session.setPermissionRequestHandler((_wc, _permission, allow) => allow(false));
  win.on("closed", () => { win = null; });
  win.loadFile(PAGE);
}

const ownPage = (e) => e.senderFrame?.url.split("#")[0] === pathToFileURL(PAGE).href;

ipcMain.handle("texts", (e) => (ownPage(e) ? texts(process.env.DOORMUTEX_LANG || app.getLocale()) : null));
// Answers as {ok, result|error}: an error thrown here would reach the page
// with Electron's own words in front.
ipcMain.handle("call", async (e, method, params) => {
  if (!ownPage(e)) return { ok: false, error: "not allowed" };
  if (method === "connect") {
    connect();
    return { ok: true, result: null };
  }
  if (!backend) return { ok: false, error: "companion-missing" };
  try {
    return { ok: true, result: await backend.call(method, params) };
  } catch (err) {
    return { ok: false, error: err.message };
  }
});

if (!app.requestSingleInstanceLock()) {
  app.quit();
} else {
  app.on("second-instance", () => {
    if (!win) return;
    if (win.isMinimized()) win.restore();
    win.focus();
  });
  app.whenReady().then(() => {
    Menu.setApplicationMenu(null);
    createWindow();
  });
  app.on("window-all-closed", () => app.quit());
  app.on("quit", () => backend?.close());
}
