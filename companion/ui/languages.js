// The window's languages: one file per language in locales/, nothing else to
// register. English fills in what a translation lacks.
"use strict";

const fs = require("node:fs");
const path = require("node:path");

const DIR = path.join(__dirname, "locales");

const codes = (dir = DIR) => fs.readdirSync(dir).filter((f) => f.endsWith(".json")).map((f) => f.slice(0, -5)).sort();

// pick returns the first wanted language there is: "pt-BR" itself, else "pt".
function pick(wanted, known = codes()) {
  for (const w of wanted.filter(Boolean)) {
    const tag = w.split(/[.@]/)[0].replaceAll("_", "-").toLowerCase();
    const found = known.find((c) => c.toLowerCase() === tag) ?? known.find((c) => c.toLowerCase() === tag.split("-")[0]);
    if (found) return found;
  }
  return "en";
}

function texts(lang, dir = DIR) {
  const read = (l) => JSON.parse(fs.readFileSync(path.join(dir, `${l}.json`), "utf8"));
  return { ...read("en"), ...read(lang) };
}

// Each language by its own name, e.g. [["de", "Deutsch"], ["en", "English"]].
const names = (dir = DIR) => codes(dir).map((c) => {
  const name = new Intl.DisplayNames([c], { type: "language" }).of(c);
  return [c, name[0].toLocaleUpperCase(c) + name.slice(1)];
});

module.exports = { codes, pick, texts, names };
