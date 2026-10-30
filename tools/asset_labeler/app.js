/* SML1 asset labeler - no dependencies, no build step. */
"use strict";

const ROLE_OPTIONS = [
  ["", "(no role)"],
  ["tile-ground", "Ground tile"],
  ["tile-brick", "Brick block"],
  ["tile-question", "Question block"],
  ["tile-used", "Used / empty block"],
  ["tile-pipe", "Pipe"],
  ["tile-other", "Other tile"],
  ["background", "Background"],
  ["player", "Player"],
  ["enemy", "Enemy"],
  ["item", "Item / power-up"],
  ["projectile", "Projectile"],
  ["effect", "Effect"],
  ["ui", "HUD / UI"],
  ["decor", "Decoration"],
  ["music", "Music"],
  ["jingle", "Jingle"],
  ["sfx", "Sound effect"],
  ["ignore", "Ignore in build"],
];

const state = {
  manifest: null,
  labels: null,
  questions: [],
  tab: "guided",
  spriteLimit: 120,
  soundFilter: "",
  dirty: false,
  saveTimer: null,
};

function $(sel, root = document) {
  return root.querySelector(sel);
}

function $$(sel, root = document) {
  return Array.from(root.querySelectorAll(sel));
}

function escapeHtml(s) {
  return String(s).replace(/[&<>"']/g, (c) => ({
    "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;",
  }[c]));
}

async function fetchJson(url, options) {
  const res = await fetch(url, options);
  if (!res.ok) throw new Error(`${url}: ${res.status}`);
  return res.json();
}

function normalizeLabels(raw) {
  const out = {
    version: 1,
    updated: null,
    answers: {},
    textures: {},
    sounds: {},
  };
  if (raw && typeof raw === "object") {
    if (raw.answers && typeof raw.answers === "object") out.answers = { ...raw.answers };
    if (raw.textures && typeof raw.textures === "object") out.textures = { ...raw.textures };
    if (raw.sounds && typeof raw.sounds === "object") out.sounds = { ...raw.sounds };
    if (typeof raw.version === "number") out.version = raw.version;
    if (typeof raw.updated === "string") out.updated = raw.updated;
  }
  return out;
}

function baseName(name) {
  return name
    .replace(/\.png$/i, "")
    .replace(/^spr_SMB_/i, "")
    .replace(/^spr_/i, "");
}

function categoryOf(name) {
  if (name.startsWith("bg_")) return "background";
  const n = baseName(name).toLowerCase();
  if (/^(ground|block|blockice|qblock|empty_block|pipes?|platform|oneway|pblock|musicblock|noteblock|ice_coinblock|frozenblock|castle_floor|puente|bridge|door|flagpole|axe|spring|checkpoint)/.test(n)) {
    return "tiles";
  }
  if (/^(mario|luigi|toad|toadette|link|player|verity)/.test(n)) return "player";
  if (/(goomba|koopa|boo|bobomb|bullet|cheep|lakitu|spiny|piranha|pplant|hammer|firebro|boomerang|wiggler|drybones|bowser|chainchomp|monty|pokey|podoboo|thwomp|buzzy|blooper|muncher|rock|spike|sledge|icebro|magikoopa|mechakoopa|chargin|floruga|bonybeetle|galoomba|cooligan|foo|claw|donut|bumper|torpedo|waddlewing|angrysun|happymoon|rocangrejo|hen)/.test(n)) {
    return "enemy";
  }
  if (/(coin|flower|star|mushroom|1up|superball|fireball|key|pow|pswitch|shard|snowball|bomb|wrench|piece|card|point|life)/.test(n)) {
    return "item";
  }
  if (/(hud|icon|numbers|points|lives|panel|button|arrow|guide|complements|cont_|carteles|menu|font|logo|title)/.test(n)) {
    return "ui";
  }
  return "other";
}

function previewUrl(tex) {
  if (tex.kind === "background") return `/pack/${encodeURIComponent(tex.name)}`;
  if (tex.frames > 1) {
    const cols = Math.min(8, tex.frames);
    return `/sheet/${encodeURIComponent(tex.name)}?cols=${cols}&scale=2&max=16`;
  }
  return `/pack/${encodeURIComponent(tex.name)}`;
}

function textureByName(name) {
  return state.manifest.textures.find((t) => t.name === name) || null;
}

function soundByName(name) {
  return state.manifest.sounds.find((s) => s.name === name) || null;
}

function pickSound(pattern, fallback = null) {
  const re = pattern instanceof RegExp ? pattern : new RegExp(pattern, "i");
  const found = state.manifest.sounds.find((s) => re.test(s.name));
  return found ? found.name : fallback;
}

/* ---------------------------------------------------------------- questions */

function qSprite(id, section, title, hint, options, suggested) {
  return { id, section, type: "sprite", title, hint, options, suggested };
}

function qSound(id, section, title, hint, options, suggested) {
  return { id, section, type: "sound", title, hint, options, suggested };
}

function buildQuestions() {
  const tex = state.manifest.textures;
  const snd = state.manifest.sounds;
  const has = (name) => Boolean(textureByName(name));
  const hasSound = (name) => Boolean(soundByName(name));

  const ground = tex
    .filter((t) => /^spr_SMB_ground.*_Strip95\.png$/i.test(t.name))
    .map((t) => t.name);
  const backgrounds = tex.filter((t) => t.name.startsWith("bg_SMB_")).map((t) => t.name);
  const music = snd.filter((s) => /music|bgm/i.test(s.name)).map((s) => s.name);

  const bricks = [
    "spr_SMB_block_Strip4.png",
    "spr_SMB_block_dark_Strip4.png",
    "spr_SMB_block_ice_Strip4.png",
    "spr_SMB_block_night_Strip4.png",
    "spr_SMB_block_rock_Strip6.png",
    "spr_SMB_block_snow_Strip4.png",
    "spr_SMB_blockice_Strip1.png",
  ].filter(has);

  const questionBlocks = tex
    .filter((t) => /qblock|coinblock/i.test(t.name))
    .map((t) => t.name);
  const usedBlocks = tex
    .filter((t) => /empty_block|block_hidden/i.test(t.name))
    .map((t) => t.name);
  const pipes = tex.filter((t) => /pipes/i.test(t.name)).map((t) => t.name);
  const flowers = tex
    .filter((t) => /superflower|fireflower/i.test(t.name))
    .map((t) => t.name);
  const balls = tex
    .filter((t) => /superball|fireball/i.test(t.name))
    .map((t) => t.name);

  const bg = (name) => (has(name) ? name : backgrounds[0] || null);
  const mus = (name) => (hasSound(name) ? name : music[0] || null);

  const q = [];
  q.push(qSprite(
    "ground",
    "Tiles",
    "Which ground set should SML1 use?",
    "These are the 95-frame ground autotile strips. Pick the one that looks like SML1 overworld ground. I will use its best solid frame on every ground tile.",
    ground,
    has("spr_SMB_ground_Strip95.png") ? "spr_SMB_ground_Strip95.png" : ground[0],
  ));
  q.push(qSprite(
    "brick",
    "Tiles",
    "Which block is the normal brick?",
    "The orange/brown block you break with a big or fire Mario.",
    bricks,
    has("spr_SMB_block_Strip4.png") ? "spr_SMB_block_Strip4.png" : bricks[0],
  ));
  q.push(qSprite(
    "question",
    "Tiles",
    "Which block is the ? block?",
    "The animated block that gives a coin or item.",
    questionBlocks,
    has("spr_SMB_qblock_Strip6.png") ? "spr_SMB_qblock_Strip6.png" : questionBlocks[0],
  ));
  q.push(qSprite(
    "used",
    "Tiles",
    "Which block is the used / empty block?",
    "What a ? block looks like after it has been hit.",
    usedBlocks,
    has("spr_SMB_empty_block_Strip5.png") ? "spr_SMB_empty_block_Strip5.png" : usedBlocks[0],
  ));
  q.push(qSprite(
    "pipe",
    "Tiles",
    "Which sprite set is the pipe?",
    "The green pipe top and body.",
    pipes,
    has("spr_SMB_pipes_Strip4.png") ? "spr_SMB_pipes_Strip4.png" : pipes[0],
  ));

  const bgDefaults = {
    bg_overworld: "bg_SMB_ground_Strip1.png",
    bg_underground: "bg_SMB_underground_Strip1.png",
    bg_castle: "bg_SMB_castle_Strip1.png",
    bg_underwater: "bg_SMB_underwater_Strip1.png",
    bg_ghost: "bg_SMB_ghost_house_night_Strip1.png",
    bg_airship: "bg_SMB_airship_Strip1.png",
    bg_snow: "bg_SMB_snow_Strip1.png",
    bg_athletic: "bg_SMB_mountain_Strip1.png",
  };
  const bgTitles = {
    bg_overworld: ["Overworld background", "Sky, hills and clouds behind a normal level."],
    bg_underground: ["Underground background", "The dark cave backdrop."],
    bg_castle: ["Castle background", "The Bowser castle backdrop."],
    bg_underwater: ["Underwater background", "The sea backdrop."],
    bg_ghost: ["Ghost House background", "The haunted house / night backdrop."],
    bg_airship: ["Airship background", "The sky / airship backdrop."],
    bg_snow: ["Snow background", "The snowy backdrop."],
    bg_athletic: ["Athletic background", "The mountain / sky backdrop for athletic levels."],
  };
  for (const [id, name] of Object.entries(bgDefaults)) {
    q.push(qSprite(
      id,
      "Backgrounds",
      bgTitles[id][0],
      bgTitles[id][1] + " Pick any background if I guessed wrong.",
      backgrounds,
      bg(name),
    ));
  }

  const musicDefaults = {
    music_overworld: "snd_music_mario_land.ogg",
    music_underground: "snd_SMB_music_underground.ogg",
    music_castle: "snd_SMB_music_castle.ogg",
    music_underwater: "snd_SMB_music_underwater.ogg",
    music_ghost: "snd_SMB_music_ghost.ogg",
    music_airship: "snd_SMB_music_airship.ogg",
    music_snow: "snd_SMB_music_snow.ogg",
    music_athletic: "snd_SMB_music_sky.ogg",
  };
  const musicTitles = {
    music_overworld: "Overworld music",
    music_underground: "Underground music",
    music_castle: "Castle music",
    music_underwater: "Underwater music",
    music_ghost: "Ghost House music",
    music_airship: "Airship music",
    music_snow: "Snow music",
    music_athletic: "Athletic music",
  };
  for (const [id, name] of Object.entries(musicDefaults)) {
    q.push(qSound(
      id,
      "Music",
      `Which track is the ${musicTitles[id]}?`,
      "Play a few seconds of each. The first SML1 track is the real Mario Land theme; the others are SMB arrangements.",
      music,
      mus(name),
    ));
  }
  q.push(qSound(
    "jingle_clear",
    "Music",
    "Which track is the level-complete jingle?",
    "Played when you touch the flagpole / finish the level.",
    music,
    hasSound("bgm_sm1clear.ogg") ? "bgm_sm1clear.ogg" : pickSound(/clear/i, music[0]),
  ));

  const sfx = (re) => snd.filter((s) => re.test(s.name)).map((s) => s.name);
  q.push(qSound(
    "sfx_jump_small",
    "Sound effects",
    "Which sound is the small Mario jump?",
    "A short jump sound.",
    snd.filter((s) => /jump/i.test(s.name)).map((s) => s.name),
    hasSound("snd_SMB_smalljump.ogg") ? "snd_SMB_smalljump.ogg" : pickSound(/jump/i),
  ));
  q.push(qSound(
    "sfx_jump_big",
    "Sound effects",
    "Which sound is the big / fire Mario jump?",
    "A heavier jump sound.",
    snd.filter((s) => /jump/i.test(s.name)).map((s) => s.name),
    hasSound("snd_SMB_jump_superflower.ogg") ? "snd_SMB_jump_superflower.ogg" : pickSound(/jump/i),
  ));
  q.push(qSound(
    "sfx_powerup",
    "Sound effects",
    "Which sound is the power-up pickup?",
    "Played when Mario grabs a mushroom or flower.",
    snd.filter((s) => /powerup|sprout|flower/i.test(s.name)).map((s) => s.name),
    hasSound("snd_SMB_powerup_superflower.ogg") ? "snd_SMB_powerup_superflower.ogg" : pickSound(/powerup/i),
  ));
  q.push(qSound(
    "sfx_death",
    "Sound effects",
    "Which sound is Mario dying?",
    "The death jingle / sound.",
    snd.filter((s) => /dead|die|death/i.test(s.name)).map((s) => s.name),
    hasSound("snd_SMB_dead.ogg") ? "snd_SMB_dead.ogg" : pickSound(/dead/i),
  ));
  q.push(qSound(
    "sfx_superball",
    "Sound effects",
    "Which sound is the Superball throw?",
    "The sound when the Superball Flower projectile is fired.",
    snd.filter((s) => /superball|fireball|throw/i.test(s.name)).map((s) => s.name),
    hasSound("snd_SMB_superball.ogg") ? "snd_SMB_superball.ogg" : pickSound(/superball/i),
  ));

  // Remove empty questions so the page never shows a card with nothing to pick.
  state.questions = q.filter((item) => item.options && item.options.length > 0);
}

/* ---------------------------------------------------------------- rendering */

function sectionOrder() {
  return ["Tiles", "Backgrounds", "Music", "Sound effects"];
}

function renderQuestions() {
  const root = $("#questions");
  root.innerHTML = "";
  const bySection = new Map();
  for (const q of state.questions) {
    if (!bySection.has(q.section)) bySection.set(q.section, []);
    bySection.get(q.section).push(q);
  }
  let number = 0;
  for (const section of sectionOrder()) {
    const items = bySection.get(section) || [];
    if (!items.length) continue;
    const details = document.createElement("details");
    details.className = "section";
    details.open = true;
    const summary = document.createElement("summary");
    summary.innerHTML = `<span>${escapeHtml(section)}</span><span class="muted">${items.length} question${items.length === 1 ? "" : "s"}</span>`;
    details.appendChild(summary);
    const wrap = document.createElement("div");
    wrap.className = "section-body";
    for (const q of items) {
      number += 1;
      wrap.appendChild(renderQuestion(q, number));
    }
    details.appendChild(wrap);
    root.appendChild(details);
  }
  updateProgress();
}

function renderQuestion(q, number) {
  const card = document.createElement("article");
  card.className = "question card";
  card.id = `q-${q.id}`;
  const chosen = state.labels.answers[q.id] || "";
  const suggested = q.suggested || "";
  card.innerHTML = `
    <header class="question-head">
      <span class="qnum">${number}</span>
      <div class="qtitle">
        <h3>${escapeHtml(q.title)}</h3>
        <p>${escapeHtml(q.hint || "")}</p>
      </div>
      <button class="ghost clear-q" type="button" title="Clear this answer">Clear</button>
    </header>
    <div class="option-grid ${q.type === "sound" ? "sound-grid" : ""}"></div>
    <footer class="question-foot"><span class="chosen"></span></footer>
  `;
  const grid = $(".option-grid", card);

  for (const value of q.options) {
    const opt = document.createElement("div");
    opt.className = "option";
    opt.dataset.value = value;
    opt.tabIndex = 0;
    opt.setAttribute("role", "button");
    opt.setAttribute("aria-pressed", "false");
    if (value === chosen) opt.classList.add("selected");
    if (value === suggested && value !== chosen) opt.classList.add("suggested");

    if (q.type === "sprite") {
      const t = textureByName(value);
      if (t) {
        const img = document.createElement("img");
        img.loading = "lazy";
        img.src = previewUrl(t);
        img.alt = value;
        img.style.imageRendering = "pixelated";
        opt.appendChild(img);
      }
    } else {
      const audio = document.createElement("audio");
      audio.controls = true;
      audio.preload = "none";
      audio.src = `/sounds/${encodeURIComponent(value)}`;
      opt.appendChild(audio);
    }

    const name = document.createElement("span");
    name.className = "opt-name";
    name.textContent = value;
    name.title = value;
    opt.appendChild(name);

    if (value === suggested) {
      const badge = document.createElement("span");
      badge.className = "badge";
      badge.textContent = "suggested";
      opt.appendChild(badge);
    }

    const choose = () => {
      state.labels.answers[q.id] = value;
      markDirty();
      updateQuestionCard(card, q);
      updateProgress();
      scheduleSave();
    };
    opt.addEventListener("click", (event) => {
      if (event.target.closest("audio")) return;
      choose();
    });
    opt.addEventListener("keydown", (event) => {
      if (event.key === "Enter" || event.key === " ") {
        event.preventDefault();
        choose();
      }
    });
    grid.appendChild(opt);
  }

  $(".clear-q", card).addEventListener("click", () => {
    delete state.labels.answers[q.id];
    markDirty();
    updateQuestionCard(card, q);
    updateProgress();
    scheduleSave();
  });

  updateQuestionCard(card, q);
  return card;
}

function updateQuestionCard(card, q) {
  const chosen = state.labels.answers[q.id] || "";
  $$(".option", card).forEach((opt) => {
    const selected = opt.dataset.value === chosen;
    opt.classList.toggle("selected", selected);
    opt.setAttribute("aria-pressed", selected ? "true" : "false");
  });
  const foot = $(".chosen", card);
  if (chosen) {
    foot.textContent = `Selected: ${chosen}`;
    foot.classList.add("picked");
  } else if (q.suggested) {
    foot.textContent = `Suggested: ${q.suggested} - click it to confirm.`;
    foot.classList.remove("picked");
  } else {
    foot.textContent = "Not answered yet.";
    foot.classList.remove("picked");
  }
}

function updateProgress() {
  const total = state.questions.length;
  const done = state.questions.filter((q) => state.labels.answers[q.id]).length;
  $("#progressText").textContent = `${done} / ${total}`;
  $("#progressFill").style.width = total ? `${(done * 100) / total}%` : "0%";
}

/* ---------------------------------------------------------------- all sprites */

function filteredSprites() {
  const search = ($("#spriteSearch").value || "").trim().toLowerCase();
  const category = $("#spriteCategory").value;
  const onlyUnlabeled = $("#onlyUnlabeled").checked;
  return state.manifest.textures.filter((t) => {
    if (search && !t.name.toLowerCase().includes(search)) return false;
    if (category !== "all" && categoryOf(t.name) !== category) return false;
    if (onlyUnlabeled) {
      const row = state.labels.textures[t.name];
      if (row && (row.label || row.role)) return false;
    }
    return true;
  });
}

function renderSpriteGrid(resetLimit = true) {
  if (resetLimit) state.spriteLimit = 120;
  const list = filteredSprites();
  const shown = list.slice(0, state.spriteLimit);
  $("#spriteCount").textContent = `${list.length} file${list.length === 1 ? "" : "s"} - showing ${shown.length}`;
  $("#loadMore").style.display = shown.length < list.length ? "" : "none";

  const grid = $("#spriteGrid");
  grid.innerHTML = "";
  for (const t of shown) {
    grid.appendChild(renderAssetCard(t));
  }
}

function renderAssetCard(t) {
  const row = state.labels.textures[t.name] || {};
  const card = document.createElement("div");
  card.className = "asset";
  if (row.role === "ignore") card.classList.add("ignored");

  const preview = document.createElement("div");
  preview.className = "asset-preview";
  const img = document.createElement("img");
  img.loading = "lazy";
  img.src = previewUrl(t);
  img.alt = t.name;
  img.style.imageRendering = "pixelated";
  preview.appendChild(img);
  card.appendChild(preview);

  const body = document.createElement("div");
  body.className = "asset-body";

  const name = document.createElement("code");
  name.className = "fname";
  name.textContent = t.name;
  name.title = t.name;
  body.appendChild(name);

  const meta = document.createElement("span");
  meta.className = "muted small";
  meta.textContent = t.kind === "background"
    ? `${t.w}x${t.h} background`
    : `${t.frames} frame${t.frames === 1 ? "" : "s"} of ${t.fw}x${t.fh}`;
  body.appendChild(meta);

  const label = document.createElement("input");
  label.type = "text";
  label.placeholder = "What is it? e.g. brick block";
  label.value = row.label || "";
  label.addEventListener("input", () => {
    updateTexture(t.name, { label: label.value });
  });
  body.appendChild(label);

  const role = document.createElement("select");
  for (const [value, text] of ROLE_OPTIONS) {
    const opt = document.createElement("option");
    opt.value = value;
    opt.textContent = text;
    role.appendChild(opt);
  }
  role.value = row.role || "";
  role.addEventListener("change", () => {
    updateTexture(t.name, { role: role.value });
    card.classList.toggle("ignored", role.value === "ignore");
  });
  body.appendChild(role);

  card.appendChild(body);
  return card;
}

function updateTexture(name, patch) {
  const row = { ...(state.labels.textures[name] || {}), ...patch };
  if (!row.label && !row.role) delete state.labels.textures[name];
  else state.labels.textures[name] = row;
  markDirty();
  scheduleSave();
}

/* ---------------------------------------------------------------- all sounds */

function renderSounds() {
  const search = ($("#soundSearch").value || "").trim().toLowerCase();
  const list = state.manifest.sounds.filter((s) => !search || s.name.toLowerCase().includes(search));
  $("#soundCount").textContent = `${list.length} sound${list.length === 1 ? "" : "s"}`;
  const root = $("#soundList");
  root.innerHTML = "";
  for (const s of list) {
    const row = state.labels.sounds[s.name] || {};
    const card = document.createElement("div");
    card.className = "sound card";
    card.innerHTML = `
      <div class="sound-head">
        <code class="fname"></code>
        <audio controls preload="none"></audio>
      </div>
      <div class="sound-fields">
        <input type="text" class="s-label" placeholder="What is it? e.g. Overworld music">
        <select class="s-role"></select>
        <input type="text" class="s-engine" placeholder="Write to style as, e.g. Overworld.ogg">
      </div>
    `;
    $(".fname", card).textContent = s.name;
    $("audio", card).src = `/sounds/${encodeURIComponent(s.name)}`;

    const label = $(".s-label", card);
    label.value = row.label || "";
    label.addEventListener("input", () => updateSound(s.name, { label: label.value }));

    const role = $(".s-role", card);
    for (const [value, text] of ROLE_OPTIONS) {
      const opt = document.createElement("option");
      opt.value = value;
      opt.textContent = text;
      role.appendChild(opt);
    }
    role.value = row.role || "";
    role.addEventListener("change", () => updateSound(s.name, { role: role.value }));

    const engine = $(".s-engine", card);
    engine.value = row.engine || "";
    engine.addEventListener("input", () => updateSound(s.name, { engine: engine.value }));

    root.appendChild(card);
  }
}

function updateSound(name, patch) {
  const row = { ...(state.labels.sounds[name] || {}), ...patch };
  if (!row.label && !row.role && !row.engine) delete state.labels.sounds[name];
  else state.labels.sounds[name] = row;
  markDirty();
  scheduleSave();
}

/* ---------------------------------------------------------------- json + save */

function exportText() {
  const copy = normalizeLabels(state.labels);
  copy.updated = new Date().toISOString();
  return JSON.stringify(copy, null, 2);
}

function renderJson() {
  $("#jsonPreview").textContent = exportText();
}

function markDirty() {
  state.dirty = true;
  if (state.tab === "export") renderJson();
}

function scheduleSave() {
  clearTimeout(state.saveTimer);
  state.saveTimer = setTimeout(() => save(false), 700);
}

async function save(showToast = true) {
  clearTimeout(state.saveTimer);
  state.saveTimer = null;
  const payload = normalizeLabels(state.labels);
  payload.updated = new Date().toISOString();
  try {
    const res = await fetch("/api/labels", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload),
    });
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    state.labels = payload;
    state.dirty = false;
    if (showToast) toast("Saved to labels.json");
    if (state.tab === "export") renderJson();
  } catch (err) {
    toast(`Save failed: ${err.message}`, true);
  }
}

let toastTimer = null;
function toast(message, isError = false) {
  const el = $("#toast");
  el.textContent = message;
  el.classList.toggle("error", isError);
  el.classList.add("show");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => el.classList.remove("show"), 2600);
}

/* ---------------------------------------------------------------- tabs */

function switchTab(tab) {
  state.tab = tab;
  $$(".tab").forEach((b) => b.classList.toggle("active", b.dataset.tab === tab));
  $$(".page").forEach((p) => p.classList.toggle("active", p.id === tab));
  if (tab === "sprites") renderSpriteGrid(true);
  if (tab === "sounds") renderSounds();
  if (tab === "export") renderJson();
  window.scrollTo({ top: 0, behavior: "smooth" });
}

/* ---------------------------------------------------------------- boot */

async function boot() {
  try {
    const [manifest, labels, config] = await Promise.all([
      fetchJson("/api/manifest"),
      fetchJson("/api/labels"),
      fetchJson("/api/config"),
    ]);

    if (!manifest.textures || !manifest.textures.length) {
      throw new Error("No PNG files found. Pass --textures with the pack texture folder.");
    }

    state.manifest = manifest;
    state.labels = normalizeLabels(labels);
    buildQuestions();
    renderQuestions();

    $("#subtitle").textContent = `${manifest.textures.length} sprites, ${manifest.sounds.length} sounds - ${config.texturesDir}`;

    $("#saveBtn").addEventListener("click", () => save(true));
    $("#reloadBtn").addEventListener("click", async () => {
      if (!confirm("Discard unsaved changes and reload labels.json?")) return;
      const fresh = await fetchJson("/api/labels");
      state.labels = normalizeLabels(fresh);
      renderQuestions();
      renderSpriteGrid(true);
      renderSounds();
      renderJson();
      toast("Reloaded labels.json");
    });
    $("#downloadBtn").addEventListener("click", () => {
      const blob = new Blob([exportText()], { type: "application/json" });
      const url = URL.createObjectURL(blob);
      const a = document.createElement("a");
      a.href = url;
      a.download = "labels.json";
      a.click();
      URL.revokeObjectURL(url);
    });
    $("#copyBtn").addEventListener("click", async () => {
      try {
        await navigator.clipboard.writeText(exportText());
        toast("JSON copied");
      } catch {
        toast("Copy failed - select the text instead", true);
      }
    });

    $$(".tab").forEach((b) => b.addEventListener("click", () => switchTab(b.dataset.tab)));

    $("#spriteSearch").addEventListener("input", () => renderSpriteGrid(true));
    $("#spriteCategory").addEventListener("change", () => renderSpriteGrid(true));
    $("#onlyUnlabeled").addEventListener("change", () => renderSpriteGrid(true));
    $("#loadMore").addEventListener("click", () => {
      state.spriteLimit += 160;
      renderSpriteGrid(false);
    });
    $("#soundSearch").addEventListener("input", renderSounds);

    // "Confirm all suggestions" / "Clear all" are injected here so the HTML stays simple.
    const intro = document.querySelector("#guided .intro");
    const actions = document.createElement("div");
    actions.className = "intro-actions";
    actions.innerHTML = `
      <button id="confirmSuggestions" class="primary" type="button">Confirm all suggestions</button>
      <button id="clearAnswers" class="ghost" type="button">Clear all answers</button>
    `;
    intro.appendChild(actions);

    $("#confirmSuggestions").addEventListener("click", () => {
      for (const q of state.questions) {
        if (q.suggested) state.labels.answers[q.id] = q.suggested;
      }
      markDirty();
      renderQuestions();
      scheduleSave();
      toast("Suggestions applied - change anything that is wrong");
    });
    $("#clearAnswers").addEventListener("click", () => {
      if (!confirm("Clear every guided answer?")) return;
      state.labels.answers = {};
      markDirty();
      renderQuestions();
      scheduleSave();
    });

    renderJson();
    if (!manifest.hasPillow) {
      toast("Pillow is missing; contact sheets may not render", true);
    }
  } catch (err) {
    $("#subtitle").textContent = "Could not load the pack.";
    $("#questions").innerHTML = `<div class="card error-card"><h2>Could not start</h2><p>${escapeHtml(err.message)}</p><p class="muted">Check the server console for the exact path, then reload.</p></div>`;
  }
}

window.addEventListener("beforeunload", (event) => {
  if (!state.dirty) return;
  event.preventDefault();
  event.returnValue = "";
});

boot();
