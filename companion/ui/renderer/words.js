// A command line as a list of words and back: quotes keep spaces together,
// a backslash takes the next character as it is. Nothing is expanded.
"use strict";

(function (root) {
  function split(line) {
    const words = [];
    let word = null;
    let quote = "";
    for (let i = 0; i < line.length; i++) {
      const c = line[i];
      if (c === "\\" && quote !== "'" && i + 1 < line.length) {
        word = (word ?? "") + line[++i];
      } else if (quote) {
        if (c === quote) quote = "";
        else word += c;
      } else if (c === '"' || c === "'") {
        quote = c;
        word = word ?? "";
      } else if (/\s/.test(c)) {
        if (word !== null) words.push(word);
        word = null;
      } else {
        word = (word ?? "") + c;
      }
    }
    if (quote) throw new Error("quote");
    if (word !== null) words.push(word);
    return words;
  }

  function join(words) {
    return words.map((w) => (/^[^\s"'\\]+$/.test(w) ? w : `"${w.replace(/["\\]/g, "\\$&")}"`)).join(" ");
  }

  root.words = { split, join };
  if (typeof module !== "undefined") module.exports = root.words;
})(globalThis);
