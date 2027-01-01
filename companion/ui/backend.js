// Talks to "doormutex-companion ui-backend" over its stdin and stdout, one
// JSON object per line (see cmd/doormutex-companion/uibackend.go).
"use strict";

const { spawn, spawnSync } = require("node:child_process");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const readline = require("node:readline");

// A window started from the menu may not have ~/.local/bin in its PATH. With
// several companions installed, the first one that knows this window is taken:
// an old one put into ~/.local/bin by hand must not hide the package's.
function findCompanion(env = process.env, exists = isExecutable, suits = knowsWindow) {
  if (env.DOORMUTEX_COMPANION) return env.DOORMUTEX_COMPANION;
  const dirs = [path.join(env.HOME || os.homedir(), ".local", "bin"), ...(env.PATH || "").split(path.delimiter), "/usr/local/bin", "/usr/bin"];
  const found = [...new Set(dirs.filter(Boolean).map((d) => path.join(d, "doormutex-companion")))].filter(exists);
  if (found.length < 2) return found[0] || null;
  return found.find(suits) || found[0];
}

// The backend ends at once when its stdin is empty; a companion from before
// the window says that it does not know the command.
function knowsWindow(program) {
  const r = spawnSync(program, ["ui-backend"], { input: "", encoding: "utf8", timeout: 3000 });
  return !r.error && !/unknown command/.test(r.stderr);
}

function isExecutable(p) {
  try {
    fs.accessSync(p, fs.constants.X_OK);
    return true;
  } catch {
    return false;
  }
}

class Backend {
  // onEvent(name, data): "state" and "offline" from the companion, and
  // "stopped" with a reason when it has ended.
  constructor(program, args, onEvent, env = process.env) {
    this.pending = new Map();
    this.next = 1;
    this.onEvent = onEvent;
    this.stopped = null;
    this.errors = "";
    this.child = spawn(program, ["ui-backend", ...args], { stdio: ["pipe", "pipe", "pipe"], env });
    this.child.on("error", (err) => this.stop(err.message));
    this.child.on("close", () => this.stop(this.errors.trim().split("\n").pop() || "ended"));
    this.child.stdin.on("error", () => {}); // it ended: "close" says so
    this.child.stderr.on("data", (d) => { this.errors = (this.errors + d).slice(-2000); });
    readline.createInterface({ input: this.child.stdout }).on("line", (line) => this.line(line));
  }

  line(line) {
    let m;
    try {
      m = JSON.parse(line);
    } catch {
      return;
    }
    if (m.event) {
      this.onEvent(m.event, m.data);
      return;
    }
    const p = this.pending.get(m.id);
    if (!p) return;
    this.pending.delete(m.id);
    if (m.error) p.reject(new Error(m.error));
    else p.resolve(m.result ?? null);
  }

  call(method, params) {
    if (this.stopped) return Promise.reject(new Error(this.stopped));
    const id = this.next++;
    return new Promise((resolve, reject) => {
      this.pending.set(id, { resolve, reject });
      this.child.stdin.write(`${JSON.stringify({ id, method, params: params ?? {} })}\n`);
    });
  }

  stop(reason) {
    if (this.stopped) return;
    this.stopped = reason;
    for (const p of this.pending.values()) p.reject(new Error(reason));
    this.pending.clear();
    this.onEvent("stopped", reason);
  }

  // The backend ends when its stdin does.
  close() {
    this.child.stdin.end();
  }
}

module.exports = { Backend, findCompanion, knowsWindow };
