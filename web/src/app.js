"use strict";

// ---- 名稱與顏色：顏色固定跟著結構，不隨篩選改變 ----

const COLORS = { blue: "#1f63a8", orange: "#d2622a", green: "#1b8f7a", violet: "#7b5ea7", grey: "#7a8593" };
const STRUCTURES = {
  Array: ["陣列", "blue", "circle"],
  LinkedList: ["鏈結串列", "orange", "square"],
  UnrolledLinkedList: ["分塊鏈結串列", "green", "triangle"],
  HashTable: ["雜湊表", "blue", "circle"],
  RedBlackTree: ["紅黑樹", "orange", "square"],
  BinarySearch: ["排序陣列", "green", "triangle"],
  SortedArray: ["排序陣列", "green", "triangle"],
  QuickSort: ["快速排序", "blue", "circle"],
  MergeSort: ["合併排序", "orange", "square"],
  StdUnorderedMap: ["std::unordered_map", "grey", "diamond"],
  StdMap: ["std::map", "violet", "diamond"],
};
const SEARCHES = {
  BinarySearch: ["原版", "blue", "circle"],
  BranchlessSearch: ["無分支", "orange", "square"],
  EytzingerSearch: ["Eytzinger", "green", "triangle"],
};
const GROWTH_OPERATIONS = {
  "Linear/traverse": "走訪",
  "Linear/search": "線性搜尋（32 次）",
  "Linear/build": "建立線性結構",
  "Search/build": "建立索引",
  "Search/search": "索引查詢（10 萬次）",
  "Sort/sort": "排序",
};
const DISTRIBUTIONS = { random: "隨機", nearly_sorted: "近乎已排序", highly_duplicate: "高重複" };
const WORKLOADS = {
  update_range: "50% 查詢、40% 更新、10% 範圍查詢",
  update_heavy: "50% 查詢、50% 更新",
  lookup_heavy: "90% 查詢、10% 更新",
};

// ---- 格式 ----

const round = (value) => value.toLocaleString("en-US", { maximumSignificantDigits: 3 });
const scaled = (value, units) => {
  const unit = units.find(([limit]) => value >= limit) || units[units.length - 1];
  return `${round(value / unit[0])} ${unit[1]}`;
};
const formatTime = (ms) => scaled(ms, [[1000, "秒"], [1, "ms"], [1e-3, "µs"], [1e-6, "ns"]]);
const formatEnergy = (mj) => scaled(mj, [[1000, "J"], [1, "mJ"], [1e-3, "µJ"], [1e-6, "nJ"]]);
const formatCount = (n) => (n >= 10000 ? `${round(n / 10000)} 萬` : round(n));
const formatTimes = (ratio) => (ratio >= 100 ? Math.round(ratio).toLocaleString("en-US") : ratio.toFixed(1));

// ---- 成本模型：與 src/algorithm_selector.cpp、src/dynamic_workload.cpp 相同 ----

const unique = (values) => [...new Set(values)].sort((a, b) => a - b);

function bracket(ticks, value) {
  let upper = ticks.findIndex((tick) => tick >= value);
  if (upper < 0) upper = ticks.length - 1;
  if (upper === 0) {
    if (ticks.length === 1) return [ticks[0], ticks[0]];
    upper = 1;
  }
  return [ticks[upper - 1], ticks[upper]];
}

const interpolate = (x, x0, x1, y0, y1) => (x1 === x0 ? y0 : y0 + ((y1 - y0) * (x - x0)) / (x1 - x0));

// profile = { size, disorder, few }；成本為毫秒，或以能量為目標時的毫焦耳。
function estimate(structure, operation, profile, energy) {
  const few = profile.few && (operation !== "sort" || profile.disorder > 0.5);
  const rows = DATA.calibration.filter((p) => p.s === structure && p.o === operation && p.f === few);
  const disorders = unique(rows.map((p) => p.d));
  const sizes = unique(rows.map((p) => p.n));
  const logCost = (d, n) => {
    const point = rows.find((p) => p.d === d && p.n === n);
    return Math.log(point.ms * (energy ? point.w : 1));
  };
  const disorder = Math.min(Math.max(profile.disorder, 1e-4, disorders[0]), disorders[disorders.length - 1]);
  const size = Math.max(profile.size, 1);
  const [d0, d1] = bracket(disorders, disorder);
  const [n0, n1] = bracket(sizes, size);
  const atSize = (d) => interpolate(Math.log(size), Math.log(n0), Math.log(n1), logCost(d, n0), logCost(d, n1));
  return Math.exp(interpolate(Math.log(disorder), Math.log(d0), Math.log(d1), atSize(d0), atSize(d1)));
}

function sortCosts(profile, energy) {
  return ["QuickSort", "MergeSort"].map((s) => [s, estimate(s, "sort", profile, energy)]);
}

function indexCosts(profile, queries, energy) {
  return ["HashTable", "RedBlackTree", "BinarySearch"].map((s) =>
    [s, estimate(s, "build", profile, energy) + queries * estimate(s, "search", profile, energy)]);
}

// 每次操作的平均奈秒數。
function dynamicCosts(size, mix) {
  return ["HashTable", "RedBlackTree", "SortedArray"].map((structure) => {
    const cost = (operation) => {
      const row = DATA.dynamicCalibration
        .filter((p) => p.s === structure && p.o === operation).sort((a, b) => a.n - b.n);
      let upper = 1;
      while (upper + 1 < row.length && row[upper].n < size) upper += 1;
      const [a, b] = [row[upper - 1], row[upper]];
      return Math.exp(interpolate(Math.log(size), Math.log(a.n), Math.log(b.n), Math.log(a.ns), Math.log(b.ns)));
    };
    return [structure, mix.lookup * cost("lookup") + mix.update * cost("update") + mix.range * cost("range")];
  });
}

const cheapest = (costs) => costs.reduce((best, item) => (item[1] < best[1] ? item : best));

// ---- 介面元件 ----

const $ = (id) => document.getElementById(id);

function element(tag, attributes = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, value);
  node.append(...children);
  return node;
}

function svg(tag, attributes = {}, text) {
  const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, value);
  if (text !== undefined) node.textContent = text;
  return node;
}

function segments(container, options, value, onChange) {
  const buttons = Object.entries(options).map(([key, label]) => {
    const button = element("button", { type: "button", "aria-pressed": key === value }, label);
    button.addEventListener("click", () => {
      buttons.forEach((other) => other.setAttribute("aria-pressed", other === button));
      onChange(key);
    });
    return button;
  });
  container.replaceChildren(...buttons);
}

function marker(shape, x, y, color, r = 4.5) {
  const paths = {
    square: `M${x - r + 0.5} ${y - r + 0.5}h${2 * r - 1}v${2 * r - 1}h${1 - 2 * r}z`,
    triangle: `M${x} ${y - r - 0.5}L${x + r + 0.5} ${y + r - 0.5}H${x - r - 0.5}z`,
    diamond: `M${x} ${y - r - 1}L${x + r + 1} ${y}L${x} ${y + r + 1}L${x - r - 1} ${y}z`,
  };
  const style = { fill: color, stroke: "#fff", "stroke-width": 1.5 };
  return shape === "circle" ? svg("circle", { cx: x, cy: y, r, ...style }) : svg("path", { d: paths[shape], ...style });
}

function swatch(shape, color) {
  const icon = svg("svg", { width: 16, height: 16, "aria-hidden": true });
  icon.append(marker(shape, 8, 8, color));
  return icon;
}

function linearTicks(max) {
  const rough = max / 5;
  const power = 10 ** Math.floor(Math.log10(rough));
  const step = [1, 2, 5, 10].map((k) => k * power).find((k) => k >= rough);
  return Array.from({ length: Math.floor(max / step + 1e-9) + 1 }, (_, i) => i * step);
}

function logTicks(min, max) {
  const ticks = [];
  for (let e = Math.floor(Math.log10(min)); e <= Math.ceil(Math.log10(max)); e += 1) ticks.push(10 ** e);
  const every = Math.ceil(ticks.length / 7);
  return ticks.filter((_, i) => i % every === 0);
}

// 折線圖。options: series [{name, color, shape, points: [[x, y, low, high]]}]、format、log、xTicks、cursor
function lineChart(container, options) {
  const width = Math.max(container.clientWidth, 280);
  const compact = width < 640;
  const height = compact ? 320 : 430;
  const { series, format } = options;
  const all = series.flatMap((s) => s.points);
  const xs = unique(all.map((p) => p[0]));
  const low = Math.min(...all.map((p) => p[1]));
  const high = Math.max(...all.map((p) => p[1]));
  const yTicks = options.log ? logTicks(low, high) : linearTicks(high * 1.06);
  const y0 = options.log ? Math.log(Math.min(low * 0.8, yTicks.find((t) => t >= low) || low)) : 0;
  const y1 = options.log ? Math.log(high * 1.3) : high * 1.06;
  const longest = Math.max(...series.map((s) => [...s.name].reduce((n, c) => n + (c > "ÿ" ? 14.5 : 8), 0)));
  const box = { left: 74, right: width - (compact ? 14 : longest + 22), top: 14, bottom: height - 48 };
  const x = (v) => box.left + 8 + (box.right - box.left - 16) *
    (Math.log(v / xs[0]) / Math.log(xs[xs.length - 1] / xs[0]));
  const y = (v) => box.bottom - (box.bottom - box.top) * (((options.log ? Math.log(v) : v) - y0) / (y1 - y0));

  const chart = svg("svg", { viewBox: `0 0 ${width} ${height}`, height, tabindex: 0, role: "img", "aria-label": options.label });
  for (const tick of yTicks) {
    const at = y(tick);
    if (at > box.bottom + 1 || at < box.top - 1) continue;
    chart.append(svg("line", { x1: box.left, x2: box.right, y1: at, y2: at, stroke: "#e3e8ed" }));
    chart.append(svg("text", { x: box.left - 10, y: at + 5, "text-anchor": "end" }, tick === 0 ? "0" : format(tick)));
  }
  for (const tick of options.xTicks) {
    chart.append(svg("text", { x: x(tick), y: box.bottom + 22, "text-anchor": "middle" }, formatCount(tick)));
  }
  chart.append(svg("text", { x: (box.left + box.right) / 2, y: height - 4, "text-anchor": "middle" }, "資料量（筆，對數）"));

  if (options.cursor) {
    const at = x(options.cursor);
    chart.append(svg("line", { x1: at, x2: at, y1: box.top, y2: box.bottom, stroke: "#16202e", "stroke-dasharray": "4 4" }));
  }
  const crosshair = svg("line", { y1: box.top, y2: box.bottom, stroke: "#8b96a3", visibility: "hidden" });
  chart.append(crosshair);
  for (const s of series) {
    const path = s.points.map((p, i) => `${i ? "L" : "M"}${x(p[0]).toFixed(1)} ${y(p[1]).toFixed(1)}`).join("");
    chart.append(svg("path", { d: path, fill: "none", stroke: s.color, "stroke-width": 2, "stroke-linejoin": "round" }));
    if (!options.smooth) s.points.forEach((p) => chart.append(marker(s.shape, x(p[0]), y(p[1]), s.color)));
  }

  container.replaceChildren();
  if (compact) {
    const key = element("div", { class: "key" });
    series.forEach((s) => key.append(element("span", {}, swatch(s.shape, s.color), s.name)));
    container.append(key);
  } else {
    // 線尾標籤：由上往下排，太近就往下推，超出底部再整批上移
    const labels = series.map((s) => ({ s, at: y(s.points[s.points.length - 1][1]) })).sort((a, b) => a.at - b.at);
    labels.forEach((l, i) => { if (i) l.at = Math.max(l.at, labels[i - 1].at + 21); });
    const overflow = Math.max(0, labels[labels.length - 1].at - box.bottom);
    labels.forEach((l) => {
      chart.append(marker(l.s.shape, box.right + 9, l.at - overflow, l.s.color, 4));
      chart.append(svg("text", { x: box.right + 20, y: l.at - overflow + 5, class: "name" }, l.s.name));
    });
  }
  container.append(chart);

  // 滑鼠、觸控與方向鍵共用同一組提示
  let index = xs.length - 1;
  const show = (i, clientX, clientY) => {
    index = i;
    crosshair.setAttribute("x1", x(xs[i]));
    crosshair.setAttribute("x2", x(xs[i]));
    crosshair.setAttribute("visibility", "visible");
    const table = element("table");
    series.map((s) => [s, s.points.find((p) => p[0] === xs[i])]).filter(([, p]) => p)
      .sort((a, b) => b[1][1] - a[1][1])
      .forEach(([s, p]) => {
        const name = element("td", {}, swatch(s.shape, s.color), ` ${s.name}`);
        const row = element("tr", {}, name, element("td", {}, format(p[1])));
        if (p[2] !== undefined) row.append(element("td", {}, element("small", {}, `${format(p[2])} – ${format(p[3])}`)));
        table.append(row);
      });
    const tip = $("tip");
    tip.replaceChildren(element("b", {}, `${formatCount(xs[i])}筆`.replace(/(\d)筆/, "$1 筆")), table);
    tip.hidden = false;
    const left = clientX + 18 + tip.offsetWidth > innerWidth ? clientX - tip.offsetWidth - 18 : clientX + 18;
    tip.style.left = `${Math.max(8, left)}px`;
    tip.style.top = `${Math.max(8, Math.min(clientY - tip.offsetHeight / 2, innerHeight - tip.offsetHeight - 8))}px`;
  };
  const hide = () => { crosshair.setAttribute("visibility", "hidden"); $("tip").hidden = true; };
  const point = (event) => {
    const area = chart.getBoundingClientRect();
    const at = ((event.clientX - area.left) * width) / area.width;
    const nearest = xs.reduce((best, v, i) => (Math.abs(x(v) - at) < Math.abs(x(xs[best]) - at) ? i : best), 0);
    show(nearest, event.clientX, event.clientY);
  };
  const byKey = (i) => {
    const area = chart.getBoundingClientRect();
    show(i, area.left + (x(xs[i]) * area.width) / width, area.top + area.height / 2);
  };
  chart.addEventListener("pointermove", point);
  chart.addEventListener("pointerdown", point);
  chart.addEventListener("pointerleave", hide);
  chart.addEventListener("blur", hide);
  chart.addEventListener("keydown", (event) => {
    const step = { ArrowLeft: -1, ArrowRight: 1 }[event.key];
    if (event.key === "Escape") hide();
    if (!step) return;
    event.preventDefault();
    byKey(crosshair.getAttribute("visibility") === "hidden" ? index : Math.min(Math.max(index + step, 0), xs.length - 1));
  });
}

function dataTable(container, series, format) {
  const xs = unique(series.flatMap((s) => s.points.map((p) => p[0])));
  const table = element("table");
  table.append(element("tr", {}, element("th", { scope: "col" }, "資料量"), ...series.map((s) => element("th", { scope: "col" }, s.name))));
  for (const n of xs) {
    table.append(element("tr", {}, element("td", {}, formatCount(n)), ...series.map((s) => {
      const p = s.points.find((q) => q[0] === n);
      return element("td", {}, p ? format(p[1]) : "–");
    })));
  }
  container.replaceChildren(table);
}

// 橫條比較。options: max 為滿格的數值；best 為最佳者，並列出相對倍率
function bars(container, items, format, { max, best } = {}) {
  const full = max || Math.max(...items.map((item) => item.value));
  const base = best && items.find((item) => item.key === best).value;
  container.replaceChildren(...items.map((item) => {
    const fill = element("div", { class: "fill", style: `width:${(100 * item.value) / full}%;background:${item.color}` });
    const row = element("div", { class: `compare${item.key === best ? " best" : ""}` },
      element("span", {}, item.name), element("div", { class: "track" }, fill),
      element("span", { class: "value" }, format(item.value)));
    if (best) row.append(element("span", { class: "times" }, `${formatTimes(item.value / base)} 倍`));
    return row;
  }));
}

function caption(container, title, detail) {
  container.replaceChildren(title, element("small", {}, detail));
}

const makeSeries = (styles, source) => Object.keys(styles).filter((key) => source[key]).map((key) => {
  const [name, color, shape] = styles[key];
  return { key, name, color: COLORS[color], shape, points: source[key] };
});

const strong = (text) => element("strong", {}, text);

// 以最大資料量總結：最快者與倍率；差距在兩成以內不判定。
function summarize(container, series, unit) {
  const last = series.map((s) => [s.name, s.points[s.points.length - 1]]).sort((a, b) => a[1][1] - b[1][1]);
  const [first, second] = last;
  const slowest = last[last.length - 1];
  const at = `${formatCount(first[1][0])}筆時，`;
  if (second[1][1] / first[1][1] < 1.2) {
    container.replaceChildren(at, strong(`${first[0]}與${second[0]}`), "相差在兩成以內，不判定優劣。");
    if (last.length > 2) container.append(`${slowest[0]}最慢，是${first[0]}的 ${formatTimes(slowest[1][1] / first[1][1])} 倍。`);
    return;
  }
  container.replaceChildren(at, strong(first[0]), `最快，${unit} ${formatTime(first[1][1])}。`);
  container.append(`${second[0]}是它的 ${formatTimes(second[1][1] / first[1][1])} 倍`);
  container.append(last.length > 2 ? `，${slowest[0]}是 ${formatTimes(slowest[1][1] / first[1][1])} 倍。` : "。");
}

// ---- 成長曲線 ----

const growth = { operation: "Linear/traverse", distribution: "random", scale: "linear" };

function drawGrowth() {
  const series = makeSeries(STRUCTURES, DATA.growth[growth.operation][growth.distribution]);
  summarize($("growth-insight"), series, "為");
  caption($("growth-title"), GROWTH_OPERATIONS[growth.operation], `${DISTRIBUTIONS[growth.distribution]}資料`);
  lineChart($("growth-chart"), {
    series, format: formatTime, log: growth.scale === "log",
    xTicks: $("growth-chart").clientWidth < 640 ? [20000, 200000, 1000000, 5000000] : [20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000],
    label: `${GROWTH_OPERATIONS[growth.operation]}時間隨資料量的變化，數值見下方表格`,
  });
  dataTable($("growth-table"), series, formatTime);
}

// ---- 自動選擇 ----

const selector = {
  task: "index", size: 1e6, trait: "random", disorder: 0.01, queries: 1e5, goal: "time",
  dynamicSize: 1e5, update: 0.3, range: 0.01,
};
const tidy = (value) => Number(value.toPrecision(2));

function slider(label, { min, max, value, log, step, format, onInput }) {
  const steps = 200;
  const input = element("input", log ? { type: "range", min: 0, max: steps, step: 1 } : { type: "range", min, max, step });
  input.value = log ? Math.round((steps * Math.log(value / min)) / Math.log(max / min)) : value;
  const output = element("output", {}, format(value));
  const field = element("label", { class: "field" }, element("span", { class: "row" }, label, output), input);
  input.setAttribute("aria-valuetext", format(value));
  input.addEventListener("input", () => {
    const next = log ? tidy(min * (max / min) ** (input.value / steps)) : Number(input.value);
    output.textContent = format(next);
    input.setAttribute("aria-valuetext", format(next));
    onInput(next);
    drawSelector();
  });
  return field;
}

function choice(label, options, value, onChange) {
  const box = element("div", { class: "segments" });
  segments(box, options, value, onChange);
  return element("fieldset", {}, element("legend", {}, label), box);
}

const percent = (value) => `${round(value * 100)}%`;

function buildInputs() {
  const form = $("selector-inputs");
  if (selector.task === "dynamic") {
    form.replaceChildren(
      slider("資料量", { min: 1000, max: 1e6, value: selector.dynamicSize, log: true, format: (v) => `${formatCount(v)}筆`.replace(/(\d)筆/, "$1 筆"), onInput: (v) => { selector.dynamicSize = v; } }),
      slider("更新比例", { min: 0, max: 0.8, step: 0.01, value: selector.update, format: percent, onInput: (v) => { selector.update = v; } }),
      slider("範圍查詢比例", { min: 0, max: 0.2, step: 0.001, value: selector.range, format: percent, onInput: (v) => { selector.range = v; } }),
      element("p", { class: "note", id: "selector-rest" }));
    return;
  }
  const fields = [
    slider("資料量", { min: 20000, max: 5e6, value: selector.size, log: true, format: (v) => `${formatCount(v)}筆`.replace(/(\d)筆/, "$1 筆"), onInput: (v) => { selector.size = v; } }),
    choice("資料分布", DISTRIBUTIONS, selector.trait, (v) => { selector.trait = v; buildInputs(); drawSelector(); }),
  ];
  if (selector.trait === "nearly_sorted") {
    fields.push(slider("錯位元素比例", { min: 0.003, max: 0.3, value: selector.disorder, log: true, format: percent, onInput: (v) => { selector.disorder = v; } }));
  }
  if (selector.task === "index") {
    fields.push(slider("建立後的查詢次數", { min: 1000, max: 1e7, value: selector.queries, log: true, format: (v) => `${formatCount(v)}次`.replace(/(\d)次/, "$1 次"), onInput: (v) => { selector.queries = v; } }));
  }
  fields.push(choice("最佳化目標", { time: "時間最短", energy: "能量最低" }, selector.goal, (v) => { selector.goal = v; drawSelector(); }));
  form.replaceChildren(...fields);
}

function selectorCosts(size) {
  if (selector.task === "dynamic") {
    const mix = { lookup: 1 - selector.update - selector.range, update: selector.update, range: selector.range };
    return dynamicCosts(size, mix).map(([s, ns]) => [s, ns / 1e6]);
  }
  const profile = {
    size, few: selector.trait === "highly_duplicate",
    disorder: selector.trait === "nearly_sorted" ? selector.disorder : 1,
  };
  const energy = selector.goal === "energy";
  return selector.task === "sort" ? sortCosts(profile, energy) : indexCosts(profile, selector.queries, energy);
}

function drawSelector() {
  const dynamic = selector.task === "dynamic";
  const size = dynamic ? selector.dynamicSize : selector.size;
  const energy = !dynamic && selector.goal === "energy";
  const format = energy ? formatEnergy : formatTime;
  const costs = selectorCosts(size);
  const [best, bestCost] = cheapest(costs);
  const [runner, runnerCost] = cheapest(costs.filter(([s]) => s !== best));
  const ratio = runnerCost / bestCost;
  $("selector-pick").textContent = STRUCTURES[best][0];
  $("selector-reason").textContent = ratio < 1.2
    ? `與${STRUCTURES[runner][0]}的預估差距在兩成以內，兩者皆可。`
    : `次佳選項為${STRUCTURES[runner][0]}，預估${energy ? "能量" : "時間"}為 ${formatTimes(ratio)} 倍。`;
  bars($("selector-bars"), costs.map(([s, value]) =>
    ({ key: s, name: STRUCTURES[s][0], value, color: COLORS[STRUCTURES[s][1]] })), format, { best });
  if (dynamic) $("selector-rest").textContent = `其餘 ${percent(1 - selector.update - selector.range)} 為單鍵查詢。範圍查詢每次約涵蓋 100 個鍵。`;

  const [from, to] = dynamic ? [1000, 1e6] : [20000, 5e6];
  const sizes = Array.from({ length: 41 }, (_, i) => (i === 40 ? to : tidy(from * (to / from) ** (i / 40))));
  const source = {};
  for (const n of unique(sizes)) {
    for (const [s, value] of selectorCosts(n)) (source[s] ||= []).push([n, value]);
  }
  caption($("selector-chart-title"), `預估${energy ? "能量" : dynamic ? "單次操作時間" : "時間"}與資料量的關係`, "其他條件不變，虛線為目前的資料量");
  const narrow = $("selector-chart").clientWidth < 640;
  lineChart($("selector-chart"), {
    series: makeSeries(STRUCTURES, source), format, log: true, smooth: true, cursor: size,
    xTicks: dynamic ? [1000, 10000, 100000, 1e6] : narrow ? [20000, 200000, 1e6, 5e6] : [20000, 50000, 100000, 200000, 500000, 1e6, 2e6, 5e6],
    label: "各選項的預估成本隨資料量的變化",
  });
  const e = DATA.evaluation[dynamic ? "dynamic" : energy ? "energy" : "time"];
  $("selector-evidence").textContent = `實測驗證（未用於校準的資料）：${e.total} 個工作中，${e.optimal} 個選中${energy ? "能量最低" : "最快"}者。`;
}

function chooseTask(task) {
  selector.task = task;
  buildInputs();
  drawSelector();
}

// ---- 改良二分搜尋 ----

let vtuneSize = "5000000";

function drawBinary() {
  const series = makeSeries(SEARCHES, DATA.searches);
  const at = (key) => DATA.searches[key][DATA.searches[key].length - 1][1];
  $("binary-insight").replaceChildren("500 萬筆時，查詢時間由 ", strong(formatTime(at("BinarySearch"))), " 降為 ",
    strong(formatTime(at("EytzingerSearch"))), `，加速 ${formatTimes(at("BinarySearch") / at("EytzingerSearch"))} 倍。`,
    "10 萬筆以下則以無分支版本最快。");
  lineChart($("binary-chart"), {
    series, format: formatTime, log: false,
    xTicks: $("binary-chart").clientWidth < 640 ? [20000, 200000, 1e6, 5e6] : [20000, 50000, 100000, 200000, 500000, 1e6, 2e6, 5e6],
    label: "三種二分搜尋的查詢時間，數值見下方表格",
  });
  dataTable($("binary-table"), series, formatTime);
}

function drawVtune() {
  const panels = [["mispredict", "分支預測錯誤"], ["memory", "等待記憶體"]];
  $("vtune-bars").replaceChildren(...panels.map(([field, title]) => {
    const list = element("div");
    // 兩張圖共用 0–100% 的刻度，才能互相比較
    bars(list, Object.entries(SEARCHES).map(([key, [name, color]]) =>
      ({ key, name, value: DATA.vtune[vtuneSize][key][field], color: COLORS[color] })), (v) => `${v.toFixed(1)}%`, { max: 100 });
    return element("div", {}, element("h3", {}, title), list);
  }));
}

// ---- 動態工作負載 ----

const dynamic = { workload: "update_range", baseline: false };

function drawDynamic() {
  const styles = Object.fromEntries(["HashTable", "RedBlackTree", "SortedArray", ...(dynamic.baseline ? ["StdUnorderedMap", "StdMap"] : [])]
    .map((key) => [key, STRUCTURES[key]]));
  const series = makeSeries(styles, DATA.dynamic[dynamic.workload]);
  summarize($("dynamic-insight"), series.filter((s) => !s.key.startsWith("Std")), "平均單次操作");
  caption($("dynamic-title"), "平均單次操作時間", WORKLOADS[dynamic.workload]);
  lineChart($("dynamic-chart"), {
    series, format: formatTime, log: true, xTicks: [1000, 10000, 100000, 1e6],
    label: "持續更新時平均每次操作的時間，數值見下方表格",
  });
  dataTable($("dynamic-table"), series, formatTime);
}

// ---- 主要結果與導覽 ----

function showResults() {
  const last = (points) => points[points.length - 1][1];
  const { BinarySearch, EytzingerSearch } = DATA.searches;
  const { HashTable, RedBlackTree } = DATA.dynamic.update_range;
  const { optimal, total } = DATA.evaluation.time;
  const times = (ratio) => `${ratio >= 100 ? (Math.round(ratio / 10) * 10).toLocaleString("en-US") : ratio.toFixed(1)} 倍`;
  $("result-layout").textContent = times(DATA.hero);
  $("result-search").textContent = times(last(BinarySearch) / last(EytzingerSearch));
  $("result-dynamic").textContent = times(last(HashTable) / last(RedBlackTree));
  $("result-selector").textContent = `${((100 * optimal) / total).toFixed(0)}%`;
  $("result-selector-text").textContent = `自動選擇模型選中最快者的比例（${total} 個工作中的 ${optimal} 個）`;
}

function trackSection() {
  const links = [...document.querySelectorAll("nav a")];
  const update = () => {
    const passed = links.filter((link) => document.querySelector(link.hash).getBoundingClientRect().top < innerHeight * 0.4);
    links.forEach((link) => link.toggleAttribute("aria-current", link === passed[passed.length - 1]));
  };
  addEventListener("scroll", update, { passive: true });
  update();
}

// ---- 啟動 ----

function start() {
  showResults();
  for (const [key, label] of Object.entries(GROWTH_OPERATIONS)) $("growth-operation").append(element("option", { value: key }, label));
  for (const [key, label] of Object.entries(WORKLOADS)) $("dynamic-workload").append(element("option", { value: key }, label));
  $("growth-operation").addEventListener("change", (event) => { growth.operation = event.target.value; drawGrowth(); });
  segments($("growth-distribution"), DISTRIBUTIONS, growth.distribution, (v) => { growth.distribution = v; drawGrowth(); });
  segments($("growth-scale"), { linear: "線性", log: "對數" }, growth.scale, (v) => { growth.scale = v; drawGrowth(); });
  segments($("selector-task"), { sort: "排序", index: "建立後查詢", dynamic: "動態更新" }, selector.task, chooseTask);
  segments($("vtune-size"), { 100000: "10 萬筆", 1000000: "100 萬筆", 5000000: "500 萬筆" }, vtuneSize, (v) => { vtuneSize = v; drawVtune(); });
  $("dynamic-workload").addEventListener("change", (event) => { dynamic.workload = event.target.value; drawDynamic(); });
  $("dynamic-baseline").addEventListener("change", (event) => { dynamic.baseline = event.target.checked; drawDynamic(); });
  buildInputs();
  const drawAll = () => { drawGrowth(); drawSelector(); drawBinary(); drawVtune(); drawDynamic(); };
  drawAll();
  trackSection();
  let lastWidth = innerWidth;
  addEventListener("resize", () => {
    if (innerWidth !== lastWidth) { lastWidth = innerWidth; drawAll(); }
  });
}

start();
