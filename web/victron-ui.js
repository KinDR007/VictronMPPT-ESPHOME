// Web interface for VictronMPPT-ESPHOME, loaded by web_server js_include.
// Talks to the ESPHome web_server v3 backend: GET /events (SSE), POST /<domain>/<name>/<action>.
// The device family comes from `esphome: comment: "victron:<family>"` or is guessed from the entities.

const $ = (tag, cls, html) => {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (html != null) e.innerHTML = html;
  return e;
};
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => `&#${c.charCodeAt(0)};`);
const HIST = 180;

// Device illustrations, generic drawings
const box = (body, w = 220, h = 170) =>
  `<svg class="dev" viewBox="0 0 ${w} ${h}" xmlns="http://www.w3.org/2000/svg"><defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#2f7ad1"/><stop offset="1" stop-color="#1b4f93"/></linearGradient></defs>${body}</svg>`;
const fins = (x, y, n, w, gap) =>
  Array.from({ length: n }, (_, i) => `<rect x="${x + i * gap}" y="${y}" width="${w}" height="10" rx="2" fill="#174377"/>`).join("");
const SVG = {
  mppt: box(
    `<rect x="30" y="18" width="160" height="126" rx="12" fill="url(#g)"/>${fins(40, 10, 9, 10, 17)}<rect x="52" y="40" width="70" height="34" rx="5" fill="#0d2240"/><rect x="58" y="47" width="40" height="6" rx="3" fill="#3d8fe0"/><rect x="58" y="59" width="26" height="6" rx="3" fill="#3ec46d"/><circle cx="160" cy="57" r="9" fill="#0d2240"/><circle cx="160" cy="57" r="4" fill="#f5a623"/><rect x="44" y="118" width="132" height="16" rx="4" fill="#123a6b"/>${[60, 82, 138, 160].map((x) => `<circle cx="${x}" cy="126" r="4.5" fill="#c9d3df"/>`).join("")}<path d="M60 144v14M82 144v14" stroke="#f5a623" stroke-width="4"/><path d="M138 144v14M160 144v14" stroke="#3ec46d" stroke-width="4"/>`,
  ),
  bmv: box(
    `<rect x="18" y="70" width="184" height="26" rx="5" fill="#b87333"/><rect x="18" y="70" width="184" height="6" rx="3" fill="#d89058"/><circle cx="34" cy="83" r="7" fill="#7a4a1e"/><circle cx="186" cy="83" r="7" fill="#7a4a1e"/><rect x="64" y="36" width="92" height="96" rx="12" fill="url(#g)"/><rect x="78" y="52" width="64" height="30" rx="5" fill="#0d2240"/><rect x="84" y="60" width="34" height="6" rx="3" fill="#3ec46d"/><rect x="84" y="70" width="22" height="5" rx="2.5" fill="#3d8fe0"/><circle cx="110" cy="108" r="8" fill="#0d2240"/><circle cx="110" cy="108" r="3.5" fill="#3d8fe0"/>`,
  ),
  inverter: box(
    `<rect x="24" y="22" width="172" height="120" rx="12" fill="url(#g)"/>${fins(34, 14, 9, 10, 18)}<rect x="44" y="44" width="58" height="58" rx="10" fill="#0d2240"/><circle cx="73" cy="73" r="20" fill="#e6ecf3"/><circle cx="66" cy="73" r="3.5" fill="#0d2240"/><circle cx="80" cy="73" r="3.5" fill="#0d2240"/><rect x="118" y="46" width="56" height="10" rx="5" fill="#0d2240"/><circle cx="126" cy="51" r="3" fill="#3ec46d"/><circle cx="138" cy="51" r="3" fill="#a07cf0"/><path d="M118 80q7-10 14 0t14 0t14 0t14 0" stroke="#a07cf0" stroke-width="3" fill="none"/><path d="M60 142v16M86 142v16" stroke="#3ec46d" stroke-width="4"/>`,
  ),
  orion: box(
    `<rect x="44" y="26" width="132" height="112" rx="12" fill="url(#g)"/>${fins(54, 18, 7, 10, 17)}<rect x="62" y="46" width="96" height="26" rx="5" fill="#0d2240"/><path d="M72 59h28l-6-6M148 59h-28" stroke="#3d8fe0" stroke-width="3" fill="none"/><path d="M114 59l6 6" stroke="#3d8fe0" stroke-width="3"/><circle cx="76" cy="104" r="9" fill="#123a6b"/><circle cx="144" cy="104" r="9" fill="#123a6b"/><circle cx="76" cy="104" r="4" fill="#f5a623"/><circle cx="144" cy="104" r="4" fill="#3ec46d"/><path d="M76 138v18M144 138v18" stroke="#c9d3df" stroke-width="4"/><text x="76" y="128" font-size="10" fill="#c9d3df" text-anchor="middle">IN</text><text x="144" y="128" font-size="10" fill="#c9d3df" text-anchor="middle">OUT</text>`,
  ),
  charger: box(
    `<rect x="62" y="16" width="96" height="134" rx="14" fill="url(#g)"/><rect x="76" y="32" width="68" height="38" rx="6" fill="#0d2240"/>${[0, 1, 2, 3, 4].map((i) => `<circle cx="${110}" cy="${84 + i * 11}" r="3.5" fill="${i < 3 ? "#3ec46d" : "#123a6b"}"/>`).join("")}<rect x="84" y="42" width="34" height="6" rx="3" fill="#3ec46d"/><rect x="84" y="54" width="22" height="5" rx="2.5" fill="#3d8fe0"/><path d="M90 150v12M130 150v12" stroke="#c9d3df" stroke-width="4"/><path d="M62 104h-30q-10 0-10 12v40" stroke="#5d7088" stroke-width="4" fill="none"/>`,
  ),
};

const ico = (d) => `<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${d}</svg>`;
const ICON = {
  sun: ico('<circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"/>'),
  bat: ico('<rect x="3" y="7" width="16" height="11" rx="2"/><path d="M21 11v3M7 12.5h3M8.5 11v3M13 12.5h3"/>'),
  plug: ico('<path d="M9 3v5M15 3v5M7 8h10v3a5 5 0 0 1-10 0zM12 16v5"/>'),
  bolt: ico('<path d="M13 2 4 14h7l-1 8 9-12h-7z"/>'),
  ac: ico('<circle cx="12" cy="12" r="9"/><path d="M6.5 12c1.5-3.5 3-3.5 4.5 0s3 3.5 4.5 0"/>'),
  dev: ico('<rect x="5" y="4" width="14" height="16" rx="2"/><path d="M8 8h8M8 12h5"/>'),
};

// Entity roles, matched against sensor names (lower case)
const ROLE = {
  pv_power: /panel power|pv power|solar power/,
  pv_voltage: /panel voltage|pv voltage/,
  bat_v: /^battery voltage$|^output voltage$|^voltage$/,
  bat_i: /^battery current$|^output current$|^current$/,
  soc: /state of charge|^soc$/,
  ttg: /time to go/,
  power: /^power$|battery power|instantaneous power/,
  yield_today: /yield today/,
  ac_p: /ac out (apparent )?power/,
  ac_v: /ac out voltage/,
  ac_i: /ac out current/,
  in_v: /input voltage/,
  in_p: /input power/,
  temp: /temperature/,
};
// title, metric roles with colour, flow [from, to, role of the arrow value]
const FAMILY = {
  mppt: { title: "Solar charger", m: [["pv_power", "solar"], ["bat_v", "bat"], ["bat_i", "bat"], ["yield_today", "solar"]], flow: [["Solar", ICON.sun, "pv_power", "pv_voltage"], ["Battery", ICON.bat, "bat_v", "bat_i"], "solar"] },
  bmv: { title: "Battery monitor", gauge: "soc", m: [["bat_v", "bat"], ["bat_i", "bat"], ["power", "blue"], ["ttg", "blue"]] },
  inverter: { title: "Inverter", m: [["ac_p", "ac"], ["ac_v", "ac"], ["ac_i", "ac"], ["bat_v", "bat"]], flow: [["Battery", ICON.bat, "bat_v", null], ["AC loads", ICON.ac, "ac_p", "ac_v"], "ac"] },
  orion: { title: "DC-DC charger", m: [["in_p", "solar"], ["in_v", "solar"], ["bat_v", "bat"], ["bat_i", "bat"]], flow: [["Input", ICON.bolt, "in_p", "in_v"], ["Battery", ICON.bat, "bat_v", "bat_i"], "bat"] },
  charger: { title: "Battery charger", m: [["bat_v", "bat"], ["bat_i", "bat"], ["temp", "blue"]], flow: [["Mains", ICON.plug, null, null], ["Battery", ICON.bat, "bat_v", "bat_i"], "bat"] },
};

const ents = new Map();
let cfg = { title: document.title || "Victron" };
let built = false;
let rebuild = 0;
let family = null;

function guessFamily() {
  const m = /victron:(\w+)/.exec(cfg.comment || "");
  if (m && FAMILY[m[1]]) return m[1];
  const names = [...ents.values()].map((e) => e.name.toLowerCase()).join("|");
  if (/panel|pv |yield/.test(names)) return "mppt";
  if (/state of charge|time to go|consumed/.test(names)) return "bmv";
  if (/ac out/.test(names)) return "inverter";
  if (/input voltage|input power/.test(names)) return "orion";
  return "charger";
}

function byRole(role) {
  const re = ROLE[role];
  if (!re) return null;
  for (const e of ents.values()) if (e.domain === "sensor" && re.test(e.name.toLowerCase())) return e;
  return null;
}

function fmt(e) {
  if (e.domain === "sensor" || e.domain === "number") {
    const v = Number(e.value);
    if (e.value == null || Number.isNaN(v) || e.state === "NA") return null;
    if (e.uom === "min" && Math.abs(v) >= 60) {
      const m = Math.round(Math.abs(v));
      return [`${v < 0 ? "-" : ""}${Math.floor(m / 60)}h ${String(m % 60).padStart(2, "0")}`, "min"];
    }
    const num = e.state.replace(/[^\d.,-].*$/, "").trim() || String(v);
    return [num, e.uom || ""];
  }
  return e.state ? [e.state, ""] : null;
}

function spark(e, svg) {
  const h = e.hist;
  if (!svg || h.length < 2) return;
  let lo = Infinity;
  let hi = -Infinity;
  for (const v of h) {
    if (v < lo) lo = v;
    if (v > hi) hi = v;
  }
  if (hi - lo < 1e-9) {
    svg.innerHTML = "";
    return;
  }
  const n = h.length - 1;
  let d = "";
  h.forEach((v, i) => (d += `${i ? "L" : "M"}${((i / n) * 100).toFixed(1)} ${(30 - ((v - lo) / (hi - lo)) * 26).toFixed(1)}`));
  svg.innerHTML = `<path d="${d}L100 32L0 32Z" fill="var(--c,var(--blue))" opacity=".18"/><path d="${d}" fill="none" stroke="var(--c,var(--blue))" stroke-width="1.4" vector-effect="non-scaling-stroke"/>`;
}
const sparkSvg = (cls) => {
  const s = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  s.setAttribute("viewBox", "0 0 100 32");
  s.setAttribute("preserveAspectRatio", "none");
  if (cls) s.setAttribute("class", cls);
  return s;
};

function metric(e, color, label) {
  const m = $("div", `m c-${color}`);
  m.innerHTML = `<div class="l">${esc(label || e.name)}</div><div class="v"></div>`;
  const svg = sparkSvg();
  m.append(svg);
  e.ui.push({ v: m.children[1], svg });
  return m;
}

function gauge(e) {
  const g = $("div", "gauge");
  g.innerHTML = `<svg viewBox="0 0 120 120" width="150" height="150"><circle cx="60" cy="60" r="50" fill="none" stroke="#24364d" stroke-width="10"/><circle class="arc" cx="60" cy="60" r="50" fill="none" stroke="var(--bat)" stroke-width="10" stroke-linecap="round" stroke-dasharray="0 314" transform="rotate(-90 60 60)"/><text class="t" x="60" y="66" font-size="24" text-anchor="middle">–</text><text x="60" y="84" font-size="9" fill="#8da0b8" text-anchor="middle">${esc(e.name)}</text></svg>`;
  e.ui.push({ gauge: g });
  return g;
}

function post(e, action, q) {
  const path = e.nameId.split("/").map(encodeURIComponent).join("/");
  // A failed command shows the state of the device again instead of the new value
  const restore = () => paint(e);
  fetch(`/${path}/${action}${q ? `?${q}` : ""}`, { method: "POST", body: "" })
    .then((r) => {
      if (!r.ok) restore();
    })
    .catch(restore);
}

function control(e) {
  const box = $("div", "c");
  if (e.domain === "switch") {
    box.className = "tg";
    box.innerHTML = "<input type=\"checkbox\"><i></i>";
    const i = box.firstChild;
    i.setAttribute("aria-label", e.name);
    i.onchange = () => post(e, i.checked ? "turn_on" : "turn_off");
    e.ui.push({ check: i });
  } else if (e.domain === "select") {
    const s = $("select");
    s.setAttribute("aria-label", e.name);
    s.append(new Option("–", "", true, true));
    s.firstChild.disabled = true;
    for (const o of e.opts || []) s.append(new Option(o, o));
    s.onchange = () => post(e, "set", `option=${encodeURIComponent(s.value)}`);
    e.ui.push({ sel: s });
    return s;
  } else if (e.domain === "number") {
    box.className = "stp";
    const step = Number(e.step) || 1;
    const decimals = (String(e.step || "1").split(".")[1] || "").length;
    const inp = $("input");
    Object.assign(inp, { type: "number", min: e.min, max: e.max, step });
    inp.setAttribute("aria-label", e.name);
    // Only a valid number is written; an empty or rejected input shows the device value again
    const current = () => (inp.value === "" ? Number.NaN : Number(inp.value));
    const send = (v) => {
      if (!Number.isFinite(v)) {
        inp.value = fmt(e) ? Number(e.value) : "";
        return;
      }
      const c = Math.min(Number(e.max), Math.max(Number(e.min), v)).toFixed(decimals);
      inp.value = c;
      post(e, "set", `value=${c}`);
    };
    const minus = $("button", null, "−");
    const plus = $("button", null, "+");
    minus.setAttribute("aria-label", `Decrease ${e.name}`);
    plus.setAttribute("aria-label", `Increase ${e.name}`);
    minus.onclick = () => send(current() - step);
    plus.onclick = () => send(current() + step);
    inp.onchange = () => send(current());
    box.append(minus, inp, plus);
    if (e.uom) box.append($("span", "u", esc(e.uom)));
    e.ui.push({ num: inp });
  } else if (e.domain === "button") {
    const b = $("button", null, "Run");
    b.setAttribute("aria-label", e.name);
    b.onclick = () => post(e, "press");
    return b;
  }
  return box;
}

function row(e) {
  const r = $("div", "row");
  r.append($("div", "n", esc(e.name)));
  if (["switch", "select", "number", "button"].includes(e.domain)) {
    r.append(control(e));
  } else {
    if (e.domain === "sensor" && e.uom) {
      const svg = sparkSvg("spark");
      r.append(svg);
      e.ui.push({ svg });
    }
    const v = $("div", "val");
    r.append(v);
    e.ui.push({ v });
  }
  return r;
}

function card(title, rows, cls) {
  const c = $("section", `card ${cls || ""}`);
  c.append($("h2", null, esc(title)));
  for (const r of rows) c.append(r);
  return c;
}

function build() {
  built = true;
  family = guessFamily();
  const fam = FAMILY[family];
  for (const e of ents.values()) e.ui = [];
  const used = new Set();
  const main = $("main");

  // Hero: picture, state, main values
  const hero = $("section", "card wide hero");
  hero.innerHTML = SVG[family];
  const right = $("div");
  const stateEnt = [...ents.values()].find((e) => e.domain === "text_sensor" && /state|mode/.test(e.name.toLowerCase()));
  if (stateEnt) {
    const chip = $("div", "state");
    stateEnt.ui.push({ v: chip, chip: true });
    right.append(chip);
    used.add(stateEnt);
  }
  const metrics = $("div", "metrics");
  if (fam.gauge) {
    const g = byRole(fam.gauge);
    if (g) {
      metrics.append(gauge(g));
      used.add(g);
    }
  }
  for (const [role, color] of fam.m) {
    const e = byRole(role);
    if (e && !used.has(e)) {
      metrics.append(metric(e, color));
      used.add(e);
    }
  }
  right.append(metrics);
  hero.append(right);
  main.append(hero);

  // Energy flow: source -> device -> destination
  if (fam.flow) {
    const [src, dst, color] = fam.flow;
    const f = $("div", `flow c-${color}`);
    const node = ([label, icon, r1, r2], cls) => {
      const nd = $("div", `node ${cls || ""}`, `<i>${icon}</i><b>–</b><span class="s2"></span><span>${esc(label)}</span>`);
      const e1 = byRole(r1);
      const e2 = byRole(r2);
      if (e1) e1.ui.push({ v: nd.children[1] });
      else nd.children[1].textContent = "";
      if (e2) e2.ui.push({ v: nd.children[2] });
      return nd;
    };
    const a1 = $("div", "arrow");
    const a2 = $("div", "arrow");
    const driver = byRole(src[2]) || byRole(dst[3]);
    if (driver) driver.ui.push({ arrow: a1 }, { arrow: a2 });
    const mid = node([fam.title, ICON.dev, null, null], "mid");
    if (stateEnt) stateEnt.ui.push({ v: mid.children[2], plain: true });
    f.append(node(src), a1, mid, a2, node(dst));
    main.append(card("Energy flow", [f], "wide"));
  }

  const rest = [...ents.values()].filter((e) => !used.has(e));
  const isCtrl = (e) => ["switch", "select", "number", "button"].includes(e.domain);
  const live = rest.filter((e) => !isCtrl(e) && e.cat !== 2);
  const ctrl = rest.filter((e) => isCtrl(e) && e.cat !== 2);
  const diag = rest.filter((e) => e.cat === 2);
  if (live.length) main.append(card("Measurements", live.map(row)));
  if (ctrl.length) main.append(card("Settings", ctrl.map(row)));
  if (diag.length) main.append(card("Diagnostics", diag.map(row)));

  const logCard = $("section", "card wide");
  logCard.innerHTML = '<details><summary>Log</summary><div id="log"></div></details>';
  // A rebuild keeps the log and whether it is open
  const oldLog = document.getElementById("log");
  if (oldLog) {
    logCard.querySelector("#log").replaceWith(oldLog);
    logCard.firstChild.open = oldLog.parentElement.open;
  }
  if (cfg.log !== false) main.append(logCard);

  const header = $("header");
  header.innerHTML = `<span class="dot"></span><h1>${esc(cfg.title)}</h1><span class="sub">${esc(fam.title)}</span>`;
  const footer = $("footer", null, "VictronMPPT-ESPHOME");
  document.body.replaceChildren(header, main, footer);
  document.title = cfg.title;
  for (const e of ents.values()) paint(e);
  setConn(connected);
}

function paint(e) {
  const f = fmt(e);
  for (const u of e.ui || []) {
    if (u.v) {
      if (u.chip || u.plain) {
        u.v.textContent = f ? f[0] : u.plain ? "" : "Unknown";
      } else if (u.v.tagName === "B" || u.v.className === "s2") {
        u.v.textContent = f ? `${f[0]} ${f[1]}` : "–";
      } else if (e.domain === "binary_sensor") {
        u.v.textContent = e.value ? "On" : "Off";
      } else {
        u.v.innerHTML = f ? `${esc(f[0])}<small>${esc(f[1])}</small>` : '<span class="na">–</span>';
      }
    }
    if (u.svg) spark(e, u.svg);
    if (u.check) u.check.checked = !!e.value;
    if (u.sel) {
      u.sel.value = e.state || "";
      if (u.sel.selectedIndex < 0) u.sel.selectedIndex = 0;
    }
    if (u.num && document.activeElement !== u.num) u.num.value = f ? Number(e.value) : "";
    if (u.arrow) u.arrow.classList.toggle("off", !(Math.abs(Number(e.value)) > 0.05));
    if (u.gauge) {
      const v = Math.max(0, Math.min(100, Number(e.value) || 0));
      u.gauge.querySelector(".arc").setAttribute("stroke-dasharray", `${(v / 100) * 314} 314`);
      u.gauge.querySelector(".t").textContent = f ? `${f[0]}%` : "–";
    }
  }
}

let connected = false;
function setConn(on) {
  connected = on;
  const d = document.querySelector(".dot");
  if (d) d.classList.toggle("on", on);
}

function onState(ev) {
  const d = JSON.parse(ev.data);
  const key = d.name_id || d.id;
  let e = ents.get(key);
  if (!e) {
    if (!d.domain) return;
    e = { nameId: key, domain: d.domain, name: d.name, hist: [], ui: [] };
    ents.set(key, e);
    if (built) {
      clearTimeout(rebuild);
      rebuild = setTimeout(build, 300);
    }
  }
  // After a reconnect the backend sends every entity again with its details
  const resent = d.domain && e.hist.length > 0;
  if (d.domain) {
    Object.assign(e, { uom: d.uom, cat: d.entity_category, opts: d.option, min: d.min_value, max: d.max_value, step: d.step });
  }
  e.value = d.value;
  e.state = d.state;
  const v = Number(d.value);
  if (e.domain === "sensor" && !resent && !Number.isNaN(v) && d.value !== null) {
    e.hist.push(v);
    if (e.hist.length > HIST) e.hist.shift();
  }
  if (built) paint(e);
}

function onLog(ev) {
  const box = document.getElementById("log");
  if (!box) return;
  // biome-ignore lint: strip ANSI colours
  const t = ev.data.replace(/\x1b\[[\d;]*m/g, "");
  const line = $("div", /\[E\]/.test(t) ? "e" : /\[W\]/.test(t) ? "w" : "", esc(t));
  // Follow new lines only while the view is at the end
  const atEnd = box.scrollHeight - box.scrollTop - box.clientHeight < 24;
  box.append(line);
  while (box.childElementCount > 200) box.firstChild.remove();
  if (atEnd) box.scrollTop = box.scrollHeight;
}

function connect() {
  const es = new EventSource("/events");
  es.addEventListener("ping", (ev) => {
    if (ev.data) Object.assign(cfg, JSON.parse(ev.data));
    setConn(true);
  });
  es.addEventListener("state", onState);
  es.addEventListener("log", onLog);
  es.onopen = () => setConn(true);
  es.onerror = () => {
    setConn(false);
    // EventSource gives up after an HTTP error (e.g. no free socket): try again later
    if (es.readyState === EventSource.CLOSED) setTimeout(connect, 5000);
  };
}

connect();
// The backend sends every entity once with its details right after connecting
setTimeout(() => {
  if (!built) build();
}, 700);
