// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The language: ?lang=ko or ?lang=en in the address, then the last choice, then the browser's language.
const root = document.documentElement;
const saved = () => { try { return localStorage.getItem("lang"); } catch { return null; } };
const asked = new URLSearchParams(location.search).get("lang");

function show(lang) {
  root.lang = lang;
  document.title = lang === "ko" ? "FumeTower 펌웨어 설치" : "Install the FumeTower firmware";
}

show([asked, saved(), navigator.language.slice(0, 2)].find((lang) => lang === "ko" || lang === "en") ?? "en");
document.getElementById("lang").addEventListener("click", () => {
  show(root.lang === "ko" ? "en" : "ko");
  try { localStorage.setItem("lang", root.lang); } catch { /* no storage: the choice lasts for this visit */ }
});
