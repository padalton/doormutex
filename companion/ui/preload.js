"use strict";

const { contextBridge, ipcRenderer } = require("electron");

contextBridge.exposeInMainWorld("companion", {
  texts: () => ipcRenderer.invoke("texts"),
  setLanguage: (lang) => ipcRenderer.invoke("language", lang),
  call: (method, params) => ipcRenderer.invoke("call", method, params),
  onEvent: (fn) => ipcRenderer.on("event", (_e, name, data) => fn(name, data)),
});
