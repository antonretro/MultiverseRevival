// Level browser. Plain JS, no libraries, no tracking: it only talks to this server's own /api. All text from the server is put in
// with textContent, never as HTML.
(function () {
  "use strict";
  var PAGE = 24;
  var sort = "new", offset = 0, loading = false, source = "packs", openPack = 0;
  var packHead = document.getElementById("packhead");
  var grid = document.getElementById("grid");
  var statusEl = document.getElementById("status");
  var moreBtn = document.getElementById("more");
  var qEl = document.getElementById("q");
  var styleEl = document.getElementById("style");
  var countEl = document.getElementById("count");
  var srcNote = document.getElementById("srcnote");
  var STYLE_COLORS = { SMB: "#e4472c", SMBLL: "#e4472c", SMAS: "#e4472c", SMB2: "#3e7be8", SMBS: "#3e7be8", SMB3: "#f2a81d", SMW: "#e8b020",
    YOSHIISLAND: "#58b848", SML1: "#8bac0f", SML2: "#8bac0f", SML2COLOR: "#8bac0f", NSMB: "#e25a1c", NSMBWII: "#2d9cdb", NSMBW: "#2d9cdb",
    NSMBU: "#2d9cdb", SM64: "#f0c419", WARIOLAND: "#c88a1a", MARIOARCADE: "#d23ca8" };

  function el(tag, cls, text) {
    var e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  }

  function say(text, bad) {
    statusEl.textContent = text;
    statusEl.className = "note" + (bad ? " bad" : "");
  }

  function api(path, opts) {
    return fetch(path, opts).then(function (r) {
      return r.text().then(function (t) {
        var j = null;
        try { j = JSON.parse(t); } catch (e) { /* plain text reply */ }
        if (!r.ok) throw new Error((j && j.error) || "The server said no (" + r.status + ").");
        return j === null ? t : j;
      });
    });
  }

  function copy(text, button, done) {
    var label = button.textContent;
    function ok() { button.textContent = done || "Copied!"; setTimeout(function () { button.textContent = label; }, 1500); }
    if (navigator.clipboard && window.isSecureContext) {
      navigator.clipboard.writeText(text).then(ok, fallback);
    } else {
      fallback();
    }
    function fallback() {
      var t = document.createElement("textarea");
      t.value = text;
      t.setAttribute("readonly", "");
      t.style.position = "fixed";
      t.style.opacity = "0";
      document.body.appendChild(t);
      t.select();
      try { document.execCommand("copy"); ok(); } catch (e) { say("Could not copy. Select the code and copy it by hand.", true); }
      document.body.removeChild(t);
    }
  }

  function dateText(unix) {
    if (!unix) return "-";
    var d = new Date(unix * 1000);
    return isNaN(d) ? "-" : d.toLocaleDateString(undefined, { year: "numeric", month: "short", day: "numeric" });
  }

  function card(l) {
    var c = el("article", "card");
    var disc = source === "discord";
    c.style.setProperty("--card-accent", disc ? "#5865c8" : (STYLE_COLORS[String(l.game_theme || "").toUpperCase()] || "#e60012"));
    var wrap = el("div", "pic-wrap");
    var img = el("img", "pic");
    img.alt = "Preview of " + l.title;
    img.loading = "lazy";
    img.width = 416;
    img.height = 240;
    img.src = l.has_thumb ? (disc ? "/api/discord/stages/" + l.id + "/thumb" : "/api/levels/" + l.id + "/thumb.png") : "/static/placeholder.svg";
    img.addEventListener("error", function () { img.src = "/static/placeholder.svg"; }, { once: true });
    wrap.appendChild(img);
    var badgeText = disc ? "Discord" : (l.game_theme || "");
    if (badgeText) wrap.appendChild(el("span", "badge", badgeText));
    c.appendChild(wrap);

    var b = el("div", "body-c");
    b.appendChild(el("h3", "", l.title));
    var by = el("div", "by");
    if (!disc && l.has_creator_icon) {  // the uploader's 16x16 profile icon, drawn big and crisp
      var face = el("img", "face");
      face.alt = "";
      face.width = 32;
      face.height = 32;
      face.src = "/api/levels/" + l.id + "/creator.png";
      face.addEventListener("error", function () { face.remove(); }, { once: true });
      by.appendChild(face);
    }
    by.appendChild(el("span", "", "by " + (l.creator || "unknown")));
    b.appendChild(by);
    if (disc) return discordCard(c, b, l);
    var tags = [l.game_theme, l.theme].filter(Boolean).join(" / ");
    if (tags) b.appendChild(el("div", "tags", tags));
    if (l.description) b.appendChild(el("div", "desc", l.description));
    var stats = el("div", "stats");
    stats.appendChild(el("span", "stat-heart", "♥ " + l.likes));
    stats.appendChild(el("span", "stat-coin", l.downloads + " plays"));
    stats.appendChild(el("span", "", dateText(l.created)));
    if (l.version > 1) stats.appendChild(el("span", "", "v" + l.version));
    b.appendChild(stats);

    var code = el("div", "code");
    code.appendChild(el("b", "", l.code));
    var cb = el("button", "btn small", "Copy");
    cb.type = "button";
    cb.setAttribute("aria-label", "Copy short code " + l.code);
    cb.addEventListener("click", function () { copy(l.code, cb); });
    code.appendChild(cb);
    b.appendChild(code);

    var actions = el("div", "actions");
    var full = el("button", "btn small accent", "Copy full level code");
    full.type = "button";
    full.addEventListener("click", function () {
      full.disabled = true;
      api("/api/levels/" + l.id + "/code").then(function (t) { copy(String(t).trim(), full); }, function (e) { say(e.message, true); })
        .then(function () { full.disabled = false; });
    });
    actions.appendChild(full);
    var rep = el("button", "btn small", "Report");
    rep.type = "button";
    actions.appendChild(rep);
    b.appendChild(actions);

    var menu = el("div", "report");
    menu.hidden = true;
    [["impossible", "Can't be beaten"], ["inappropriate", "Not appropriate"], ["other", "Something else"]].forEach(function (k) {
      var kb = el("button", "btn small", k[1]);
      kb.type = "button";
      kb.addEventListener("click", function () {
        api("/api/levels/" + l.id + "/report", {
          method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ kind: k[0], reason: "Reported from the web page" })
        }).then(function () { menu.hidden = true; rep.textContent = "Reported, thanks"; rep.disabled = true; },
                function (e) { say(e.message, true); });
      });
      menu.appendChild(kb);
    });
    rep.addEventListener("click", function () { menu.hidden = !menu.hidden; });
    b.appendChild(menu);
    c.appendChild(b);
    return c;
  }

  // A level from neoarc's Discord list: credit, jumps, and a file download (the game opens it from LEVELS > ONLINE > Level codes and files).
  function discordCard(c, b, l) {
    var stats = el("div", "stats");
    stats.appendChild(el("span", "stat-heart", "♥ " + l.likes));
    stats.appendChild(el("span", "", dateText(l.created)));
    b.appendChild(stats);
    b.appendChild(el("div", "tags", "Shared on the Multiverse Discord"));
    var actions = el("div", "actions");
    var a = el("a", "btn small accent", "Download level file");
    a.href = "/api/discord/stages/" + l.id + "/level";
    a.setAttribute("download", "");
    actions.appendChild(a);
    b.appendChild(actions);
    c.appendChild(b);
    return c;
  }

  // A level pack: one card for the whole pack. Opening it lists its levels in play order (1..N).
  function packCard(p) {
    var c = el("article", "card pack");
    c.style.setProperty("--card-accent", STYLE_COLORS[String(p.styles && p.styles[0] || "").toUpperCase()] || "#2e9e3e");
    var wrap = el("div", "pic-wrap");
    var img = el("img", "pic");
    img.alt = "Preview of " + p.name;
    img.loading = "lazy";
    img.width = 416;
    img.height = 240;
    img.src = p.thumb_level ? "/api/levels/" + p.thumb_level + "/thumb.png" : "/static/placeholder.svg";
    img.addEventListener("error", function () { img.src = "/static/placeholder.svg"; }, { once: true });
    wrap.appendChild(img);
    wrap.appendChild(el("span", "badge", p.levels + " levels"));
    c.appendChild(wrap);
    var b = el("div", "body-c");
    b.appendChild(el("h3", "", p.name));
    b.appendChild(el("div", "by", "by " + (p.creator || "unknown")));
    if (p.styles && p.styles.length) b.appendChild(el("div", "tags", p.styles.join(" / ")));
    if (p.description) b.appendChild(el("div", "desc", p.description));
    var stats = el("div", "stats");
    if (p.official) stats.appendChild(el("span", "", "From the original game"));
    stats.appendChild(el("span", "stat-coin", p.downloads + " installs"));
    stats.appendChild(el("span", "", dateText(p.created)));
    b.appendChild(stats);
    var actions = el("div", "actions");
    var open = el("button", "btn small accent", "Open pack");
    open.type = "button";
    open.addEventListener("click", function () { showPack(p.id); });
    actions.appendChild(open);
    b.appendChild(actions);
    c.appendChild(b);
    return c;
  }

  function showPack(id) {
    openPack = id;
    if (location.hash !== "#pack=" + id) history.pushState(null, "", "#pack=" + id);
    window.scrollTo(0, 0);
    load(true);
  }

  function loadPack() {
    var asked = openPack;
    api("/api/stagepacks/" + openPack).then(function (p) {
      if (asked !== openPack) return;
      document.getElementById("packname").textContent = p.name;
      document.getElementById("packinfo").textContent = "by " + (p.creator || "unknown") + " · " + p.levels +
        " levels, play them in order from 1 to " + p.levels + ". Install the whole pack in the game from LEVELS > ONLINE > Packs.";
      packHead.hidden = false;
      countEl.textContent = p.levels + " levels";
      (p.stages || []).forEach(function (l, i) {
        var c = card(l);
        var h = c.querySelector("h3");
        if (h) h.textContent = (i + 1) + ". " + l.title;
        grid.appendChild(c);
      });
      say(grid.children.length ? "" : "This pack has no levels yet.");
    }).catch(function (e) { say("Could not load this pack: " + e.message, true); })
      .then(function () { loading = false; });
  }

  function load(reset) {
    if (loading) return;
    loading = true;
    if (reset) { offset = 0; grid.textContent = ""; moreBtn.hidden = true; say("Loading levels..."); }
    packHead.hidden = true;
    document.querySelector(".controls").hidden = source === "packs" && !!openPack;
    if (source === "packs" && openPack) { loadPack(); return; }
    if (source === "packs") {
      var purl = "/api/stagepacks?sort=" + sort + "&limit=" + PAGE + "&offset=" + offset + "&q=" + encodeURIComponent(qEl.value.trim());
      api(purl).then(function (j) {
        if (source !== "packs" || openPack) return;
        var packs = j.stagepacks || [];
        packs.forEach(function (p) { grid.appendChild(packCard(p)); });
        offset += packs.length;
        moreBtn.hidden = packs.length < PAGE;
        countEl.textContent = grid.children.length + (moreBtn.hidden ? "" : "+") + " packs";
        say(grid.children.length ? "" : (qEl.value ? "No packs match your search." : "No level packs yet."));
      }).catch(function (e) { say("Could not load packs: " + e.message, true); })
        .then(function () { loading = false; });
      return;
    }
    var url = source === "discord"
      ? "/api/discord/stages?sort=" + sort + "&limit=" + PAGE + "&offset=" + offset + "&q=" + encodeURIComponent(qEl.value.trim())
      : "/api/levels?sort=" + sort + "&limit=" + PAGE + "&offset=" + offset +
        "&q=" + encodeURIComponent(qEl.value.trim()) + "&style=" + encodeURIComponent(styleEl.value);
    var asked = source;
    api(url).then(function (j) {
      if (asked !== source) return;
      if (j.total !== undefined) countEl.textContent = j.total + " levels";
      if (source === "discord" && j.available === false) { say("The Discord level list is not reachable right now. Try again in a few minutes.", true); return; }
      var list = j.levels || [];
      var full = list.length >= PAGE;
      offset += list.length;
      // Levels that belong to a pack show under Level packs, as one entry for the whole pack.
      if (source === "ours") list = list.filter(function (l) { return !l.collection; });
      list.forEach(function (l) { grid.appendChild(card(l)); });
      if (source === "ours") countEl.textContent = grid.children.length + (full ? "+" : "") + " single levels";
      moreBtn.hidden = !full;
      if (full && source === "ours" && grid.children.length < PAGE) { loading = false; load(false); return; }  // page was all pack levels
      if (!grid.children.length) say(qEl.value || styleEl.value ? "No levels match your search." : "No levels yet. Upload one from the game!");
      else say("");
    }).catch(function (e) {
      say("Could not load levels: " + e.message, true);
    }).then(function () { loading = false; });
  }

  function loadStyles() {
    api("/api/styles").then(function (j) {
      (j.styles || []).forEach(function (s) {
        var o = el("option", "", s.style + " (" + s.count + ")");
        o.value = s.style;
        styleEl.appendChild(o);
      });
    }).catch(function () { /* the filter just stays on "All styles" */ });
  }

  Array.prototype.forEach.call(document.querySelectorAll(".tab"), function (t) {
    t.addEventListener("click", function () {
      Array.prototype.forEach.call(document.querySelectorAll(".tab"), function (x) { x.classList.toggle("on", x === t); });
      sort = t.getAttribute("data-sort");
      load(true);
    });
  });
  document.getElementById("search").addEventListener("submit", function (e) { e.preventDefault(); load(true); });
  styleEl.addEventListener("change", function () { load(true); });
  moreBtn.addEventListener("click", function () { load(false); });

  function pickSource(t, pack) {
      source = t.getAttribute("data-src");
      Array.prototype.forEach.call(document.querySelectorAll(".src"), function (x) { x.classList.toggle("on", x === t); });
      document.body.className = "s-" + source;
      srcNote.hidden = source !== "discord";
      styleEl.hidden = source !== "ours";
      countEl.textContent = "";
      openPack = pack || 0;
      loading = false;
      load(true);
  }
  Array.prototype.forEach.call(document.querySelectorAll(".src"), function (t) {
    t.addEventListener("click", function () {
      var want = { packs: "#packs", ours: "#levels", discord: "#discord" }[t.getAttribute("data-src")];
      if (location.hash !== want) history.pushState(null, "", want);
      pickSource(t);
    });
  });
  document.getElementById("packback").addEventListener("click", function () {
    history.pushState(null, "", "#packs");
    openPack = 0;
    load(true);
  });

  // #pack=<id> opens one pack (shareable); #levels and #discord pick the other lists; anything else shows the packs.
  function fromHash() {
    var m = /^#pack=(\d+)$/.exec(location.hash);
    var src = location.hash === "#discord" ? "discord" : (location.hash === "#levels" ? "ours" : "packs");
    pickSource(document.getElementById("src-" + src), m ? +m[1] : 0);
  }
  window.addEventListener("popstate", fromHash);

  loadStyles();
  fromHash();
})();
