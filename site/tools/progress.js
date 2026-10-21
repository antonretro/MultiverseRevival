// Prints the project's progress: the site's weighted Road-to-1.0 numbers and the docs/ROADMAP.md checklist counts.
// Run from the project root: node site/tools/progress.js
const fs = require("fs");
const path = require("path");
global.window = {};
require(path.resolve("site/data/project.js"));
const D = window.MVR;
// "part" (0..1, optional) = how far a partial row is, e.g. 17 / 60 enemies; without it partial counts half.
const val = (i) => (i.status === "done" ? 1 : i.status === "partial" ? (typeof i.part === "number" ? i.part : 0.5) : 0);
const weight = (l) => l.reduce((n, i) => n + i.size, 0);
const score = (l) => l.reduce((n, i) => n + i.size * val(i), 0);
const all = D.roadmap.flatMap((p) => p.items);
console.log(`Overall: ${Math.round((score(all) / weight(all)) * 100)}%  (site updated ${D.updated})`);
for (const p of D.roadmap) console.log(`  ${p.phase.padEnd(26)} ${String(Math.round((score(p.items) / weight(p.items)) * 100)).padStart(3)}%`);
console.log(`Now:  ${D.now}`);
if (D.next) console.log(`Next: ${D.next.join(" | ")}`);
const md = fs.existsSync("docs/ROADMAP.md") ? fs.readFileSync("docs/ROADMAP.md", "utf8") : "";
const c = (re) => (md.match(re) || []).length;
const done = c(/- \[x\]/g), part = c(/- \[~\]/g), todo = c(/- \[ \]/g);
if (md) console.log(`ROADMAP.md: ${done} done, ${part} started, ${todo} to do (${Math.round(((done + part / 2) / (done + part + todo)) * 100)}%)`);
