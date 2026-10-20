---
name: multiverse-tracker
description: Update the Multiverse Revival progress page data (site/data/project.js) - roadmap rows, milestones, now/next. Use after finishing any feature.
---

# Tracker (site/data/project.js, plain JS `window.MVR = {...}`)

- `updated: "YYYY-MM-DD"` - today.
- `now:` one line, what's being worked on. `next: [...]` 2-4 short items.
- `roadmap: [{ phase, blurb, items: [{ name, status: "done"|"partial"|"todo", size: 1..5 }] }]` - flip the status of the row
  you finished (partial counts half in the overall %). Add a row only for real new work; keep names short.
- `milestones: [{ date, title, text }]` - newest FIRST; one per user-visible step. Title plain ("Sharper UI"), text 1-3
  sentences: what changed and what's confirmed vs inferred.
- `systems`, `findings`, `builds`, `run` - touch only when that fact changed.

Edit with the Edit tool (exact strings). Check it still parses:
`node -e "global.window={};require('./site/data/project.js');console.log(Object.keys(window.MVR))"`.
View: preview server `mvr-site` (.claude/launch.json, http://127.0.0.1:8091/site/). Commit with the feature.
