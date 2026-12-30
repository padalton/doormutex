// Talks to "doormutex-companion ui-backend" over its stdin and stdout, one
// JSON object per line (see cmd/doormutex-companion/uibackend.go).
"use strict";

const { spawn } = require("node:child_process");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const readline = require("node:readline");

// A window started from the menu may not have ~/.local/bin in its PATH.
function findCompanion(env = process.env, exists = isExecutable) {
  if (env.DOORMUTEX_COMPANION) return env.DOORMUTEX_COMPANION;
  const dirs = [path.join(env.HOME || os.homedir(), ".local", "bin"), ...(env.PATH || "").split(path.delimiter), "/usr/local/bin", "/usr/bin"];
  return dirs.filter(Boolean).map((d) => path.join(d, "doormutex-companion")).find(exists) || null;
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

module.exports = { Backend, findCompanion };
