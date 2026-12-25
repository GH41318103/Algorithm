"use strict";

// ---- 語言：文字以 [中文, 英文] 成對撰寫；page.html 的英文寫在 data-en ----

let language = "zh";
const t = (chinese, english) => (language === "en" ? english : chinese);
const label = (pair) => t(...pair);
const labels = (options) => Object.fromEntries(Object.entries(options).map(([key, pair]) => [key, label(pair)]));

// ---- 名稱與顏色：顏色固定跟著結構，不隨篩選改變 ----

const COLORS = { blue: "#1f63a8", orange: "#d2622a", green: "#1b8f7a", violet: "#7b5ea7", grey: "#7a8593" };
const STRUCTURES = {
  Array: [["陣列", "Array"], "blue", "circle"],
  LinkedList: [["鏈結串列", "Linked list"], "orange", "square"],
  UnrolledLinkedList: [["分塊鏈結串列", "Unrolled linked list"], "green", "triangle"],
  HashTable: [["雜湊表", "Hash table"], "blue", "circle"],
  RedBlackTree: [["紅黑樹", "Red-black tree"], "orange", "square"],
  BinarySearch: [["排序陣列", "Sorted array"], "green", "triangle"],
  SortedArray: [["排序陣列", "Sorted array"], "green", "triangle"],
  QuickSort: [["快速排序", "Quicksort"], "blue", "circle"],
  MergeSort: [["合併排序", "Merge sort"], "orange", "square"],
  StdUnorderedMap: [["std::unordered_map", "std::unordered_map"], "grey", "diamond"],
  StdMap: [["std::map", "std::map"], "violet", "diamond"],
};
const SEARCHES = {
  BinarySearch: [["原版", "Original"], "blue", "circle"],
  BranchlessSearch: [["無分支", "Branchless"], "orange", "square"],
  EytzingerSearch: [["Eytzinger", "Eytzinger"], "green", "triangle"],
};
const GROWTH_OPERATIONS = {
  "Linear/traverse": ["走訪", "Traversal"],
  "Linear/search": ["線性搜尋（32 次）", "Linear search (32 queries)"],
  "Linear/build": ["建立線性結構", "Building a linear structure"],
  "Search/build": ["建立索引", "Building an index"],
  "Search/search": ["索引查詢（10 萬次）", "Index lookup (100,000 queries)"],
  "Sort/sort": ["排序", "Sorting"],
};
const DISTRIBUTIONS = {
  random: ["隨機", "Random"], nearly_sorted: ["近乎已排序", "Nearly sorted"], highly_duplicate: ["高重複", "Highly duplicate"],
};
const DISTRIBUTION_BUTTONS = { ...DISTRIBUTIONS, highly_duplicate: ["高重複", "Duplicates"] };  // 英文全名放不進按鈕
const WORKLOADS = {
  update_range: ["50% 查詢、40% 更新、10% 範圍查詢", "50% lookup, 40% update, 10% range"],
  update_heavy: ["50% 查詢、50% 更新", "50% lookup, 50% update"],
  lookup_heavy: ["90% 查詢、10% 更新", "90% lookup, 10% update"],
};

// ---- 格式 ----

const round = (value) => value.toLocaleString("en-US", { maximumSignificantDigits: 3 });
const scaled = (value, units) => {
  const unit = units.find(([limit]) => value >= limit) || units[units.length - 1];
  return `${round(value / unit[0])} ${unit[1]}`;
};
const formatTime = (ms) => scaled(ms, [[1000, t("秒", "s")], [1, "ms"], [1e-3, "µs"], [1e-6, "ns"]]);
const formatEnergy = (mj) => scaled(mj, [[1000, "J"], [1, "mJ"], [1e-3, "µJ"], [1e-6, "nJ"]]);
const formatCount = (n) => t(n >= 10000 ? `${round(n / 10000)} 萬` : round(n),
  n >= 1e6 ? `${round(n / 1e6)} million` : round(n));
const formatTick = (n) => t(formatCount(n), n >= 1e6 ? `${round(n / 1e6)}M` : n >= 1000 ? `${round(n / 1000)}K` : round(n));
const withUnit = (n, chinese, english) => t(`${formatCount(n)}${n >= 10000 ? "" : " "}${chinese}`, `${formatCount(n)} ${english}`);
const formatItems = (n) => withUnit(n, "筆", "items");
const formatQueries = (n) => withUnit(n, "次", "queries");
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
    chart.append(svg("text", { x: x(tick), y: box.bottom + 22, "text-anchor": "middle" }, formatTick(tick)));
  }
  chart.append(svg("text", { x: (box.left + box.right) / 2, y: height - 4, "text-anchor": "middle" }, t("資料量（筆，對數）", "Data size (items, log)")));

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
    tip.replaceChildren(element("b", {}, formatItems(xs[i])), table);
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
  table.append(element("tr", {}, element("th", { scope: "col" }, t("資料量", "Data size")), ...series.map((s) => element("th", { scope: "col" }, s.name))));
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
    if (best) row.append(element("span", { class: "times" }, t(`${formatTimes(item.value / base)} 倍`, `${formatTimes(item.value / base)}×`)));
    return row;
  }));
}

function caption(container, title, detail) {
  container.replaceChildren(title, element("small", {}, detail));
}

const makeSeries = (styles, source) => Object.keys(styles).filter((key) => source[key]).map((key) => {
  const [name, color, shape] = styles[key];
  return { key, name: label(name), color: COLORS[color], shape, points: source[key] };
});

const strong = (text) => element("strong", {}, text);

// 英文句子中的名稱：小寫，排序法以外加上 the
const inSentence = (name) => `${/sort$/i.test(name) ? "" : "the "}${name.toLowerCase()}`;
const startSentence = (text) => text[0].toUpperCase() + text.slice(1);

// 以最大資料量總結：最快者與倍率；差距在兩成以內不判定。perOperation 表示數值為單次操作的平均。
function summarize(container, series, perOperation) {
  const last = series.map((s) => [s.name, s.points[s.points.length - 1]]).sort((a, b) => a[1][1] - b[1][1]);
  const [first, second] = last;
  const slowest = last[last.length - 1];
  const times = (item) => formatTimes(item[1][1] / first[1][1]);
  const time = formatTime(first[1][1]);
  const [one, two, slow] = [first, second, slowest].map((item) => t(item[0], inSentence(item[0])));
  const at = t(`${formatItems(first[1][0])}時，`, `At ${formatItems(first[1][0])}, `);
  if (second[1][1] / first[1][1] < 1.2) {
    container.replaceChildren(at, strong(t(`${one}與${two}`, `${one} and ${two}`)),
      t("相差在兩成以內，不判定優劣。", " are within 20% of each other and are not ranked."));
    if (last.length > 2) {
      container.append(t(`${slow}最慢，是${one}的 ${times(slowest)} 倍。`,
        ` ${startSentence(slow)} is the slowest, taking ${times(slowest)} times as long as ${one}.`));
    }
    return;
  }
  container.replaceChildren(at, strong(one), perOperation
    ? t(`最快，平均單次操作 ${time}。`, ` is the fastest, averaging ${time} per operation. `)
    : t(`最快，為 ${time}。`, ` is the fastest at ${time}. `));
  container.append(t(`${two}是它的 ${times(second)} 倍`, `${startSentence(two)} takes ${times(second)} times as long`));
  container.append(last.length > 2 ? t(`，${slow}是 ${times(slowest)} 倍。`, `, and ${slow} ${times(slowest)} times.`) : t("。", "."));
}

// ---- 成長曲線 ----

const growth = { operation: "Linear/traverse", distribution: "random", scale: "linear" };

function drawGrowth() {
  const series = makeSeries(STRUCTURES, DATA.growth[growth.operation][growth.distribution]);
  summarize($("growth-insight"), series);
  caption($("growth-title"), label(GROWTH_OPERATIONS[growth.operation]),
    t(`${label(DISTRIBUTIONS[growth.distribution])}資料`, `${label(DISTRIBUTIONS[growth.distribution])} data`));
  lineChart($("growth-chart"), {
    series, format: formatTime, log: growth.scale === "log",
    xTicks: $("growth-chart").clientWidth < 640 ? [20000, 200000, 1000000, 5000000] : [20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000],
    label: t(`${label(GROWTH_OPERATIONS[growth.operation])}時間隨資料量的變化，數值見下方表格`,
      `${label(GROWTH_OPERATIONS[growth.operation])}: time against data size; values are in the table below`),
  });
  dataTable($("growth-table"), series, formatTime);
}

// ---- 自動選擇 ----

const selector = {
  task: "index", size: 1e6, trait: "random", disorder: 0.01, queries: 1e5, goal: "time",
  dynamicSize: 1e5, update: 0.3, range: 0.01,
};
const tidy = (value) => Number(value.toPrecision(2));

function slider(name, { min, max, value, log, step, format, onInput }) {
  const steps = 200;
  const input = element("input", log ? { type: "range", min: 0, max: steps, step: 1 } : { type: "range", min, max, step });
  input.value = log ? Math.round((steps * Math.log(value / min)) / Math.log(max / min)) : value;
  const output = element("output", {}, format(value));
  const field = element("label", { class: "field" }, element("span", { class: "row" }, name, output), input);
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

function choice(name, options, value, onChange) {
  const box = element("div", { class: "segments" });
  segments(box, options, value, onChange);
  return element("fieldset", {}, element("legend", {}, name), box);
}

const percent = (value) => `${round(value * 100)}%`;

function buildInputs() {
  const form = $("selector-inputs");
  if (selector.task === "dynamic") {
    form.replaceChildren(
      slider(t("資料量", "Data size"), { min: 1000, max: 1e6, value: selector.dynamicSize, log: true, format: formatItems, onInput: (v) => { selector.dynamicSize = v; } }),
      slider(t("更新比例", "Updates"), { min: 0, max: 0.8, step: 0.01, value: selector.update, format: percent, onInput: (v) => { selector.update = v; } }),
      slider(t("範圍查詢比例", "Range queries"), { min: 0, max: 0.2, step: 0.001, value: selector.range, format: percent, onInput: (v) => { selector.range = v; } }),
      element("p", { class: "note", id: "selector-rest" }));
    return;
  }
  const fields = [
    slider(t("資料量", "Data size"), { min: 20000, max: 5e6, value: selector.size, log: true, format: formatItems, onInput: (v) => { selector.size = v; } }),
    choice(t("資料分布", "Data distribution"), labels(DISTRIBUTION_BUTTONS), selector.trait, (v) => { selector.trait = v; buildInputs(); drawSelector(); }),
  ];
  if (selector.trait === "nearly_sorted") {
    fields.push(slider(t("錯位元素比例", "Misplaced elements"), { min: 0.003, max: 0.3, value: selector.disorder, log: true, format: percent, onInput: (v) => { selector.disorder = v; } }));
  }
  if (selector.task === "index") {
    fields.push(slider(t("建立後的查詢次數", "Queries per build"), { min: 1000, max: 1e7, value: selector.queries, log: true, format: formatQueries, onInput: (v) => { selector.queries = v; } }));
  }
  fields.push(choice(t("最佳化目標", "Objective"), { time: t("時間最短", "Least time"), energy: t("能量最低", "Least energy") }, selector.goal, (v) => { selector.goal = v; drawSelector(); }));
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
  const name = (key) => label(STRUCTURES[key][0]);
  $("selector-pick").textContent = name(best);
  $("selector-reason").textContent = ratio < 1.2
    ? t(`與${name(runner)}的預估差距在兩成以內，兩者皆可。`, `Estimated to be within 20% of ${inSentence(name(runner))}; either will do.`)
    : t(`次佳選項為${name(runner)}，預估${energy ? "能量" : "時間"}為 ${formatTimes(ratio)} 倍。`,
      `Next best: ${inSentence(name(runner))}, estimated to ${energy ? "use" : "take"} ${formatTimes(ratio)} times as ${energy ? "much energy" : "long"}.`);
  bars($("selector-bars"), costs.map(([s, value]) =>
    ({ key: s, name: name(s), value, color: COLORS[STRUCTURES[s][1]] })), format, { best });
  if (dynamic) {
    const rest = percent(1 - selector.update - selector.range);
    $("selector-rest").textContent = t(`其餘 ${rest} 為單鍵查詢。範圍查詢每次約涵蓋 100 個鍵。`,
      `The remaining ${rest} are single-key lookups. Each range query covers about 100 keys.`);
  }

  const [from, to] = dynamic ? [1000, 1e6] : [20000, 5e6];
  const sizes = Array.from({ length: 41 }, (_, i) => (i === 40 ? to : tidy(from * (to / from) ** (i / 40))));
  const source = {};
  for (const n of unique(sizes)) {
    for (const [s, value] of selectorCosts(n)) (source[s] ||= []).push([n, value]);
  }
  caption($("selector-chart-title"), t(`預估${energy ? "能量" : dynamic ? "單次操作時間" : "時間"}與資料量的關係`,
    `Estimated ${energy ? "energy" : dynamic ? "time per operation" : "time"} by data size`),
    t("其他條件不變，虛線為目前的資料量", "Other settings unchanged; the dashed line marks the current size"));
  const narrow = $("selector-chart").clientWidth < 640;
  lineChart($("selector-chart"), {
    series: makeSeries(STRUCTURES, source), format, log: true, smooth: true, cursor: size,
    xTicks: dynamic ? [1000, 10000, 100000, 1e6] : narrow ? [20000, 200000, 1e6, 5e6] : [20000, 50000, 100000, 200000, 500000, 1e6, 2e6, 5e6],
    label: t("各選項的預估成本隨資料量的變化", "Estimated cost of each option against data size"),
  });
  const e = DATA.evaluation[dynamic ? "dynamic" : energy ? "energy" : "time"];
  $("selector-evidence").textContent = t(
    `實測驗證（未用於校準的資料）：${e.total} 個工作中，${e.optimal} 個選中${energy ? "能量最低" : "最快"}者。`,
    `Validated by measurement on data not used in calibration: picked the ${energy ? "lowest-energy" : "fastest"} option in ${e.optimal} of ${e.total} tasks.`);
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
  const speedup = formatTimes(at("BinarySearch") / at("EytzingerSearch"));
  $("binary-insight").replaceChildren(
    t("500 萬筆時，查詢時間由 ", "At 5 million items, lookup time falls from "), strong(formatTime(at("BinarySearch"))),
    t(" 降為 ", " to "), strong(formatTime(at("EytzingerSearch"))),
    t(`，加速 ${speedup} 倍。10 萬筆以下則以無分支版本最快。`,
      `, ${speedup} times faster. At 100,000 items and below, the branchless version is the fastest.`));
  lineChart($("binary-chart"), {
    series, format: formatTime, log: false,
    xTicks: $("binary-chart").clientWidth < 640 ? [20000, 200000, 1e6, 5e6] : [20000, 50000, 100000, 200000, 500000, 1e6, 2e6, 5e6],
    label: t("三種二分搜尋的查詢時間，數值見下方表格", "Lookup time of the three binary searches; values are in the table below"),
  });
  dataTable($("binary-table"), series, formatTime);
}

function drawVtune() {
  const panels = [["mispredict", t("分支預測錯誤", "Branch mispredictions")], ["memory", t("等待記憶體", "Waiting for memory")]];
  $("vtune-bars").replaceChildren(...panels.map(([field, title]) => {
    const list = element("div");
    // 兩張圖共用 0–100% 的刻度，才能互相比較
    bars(list, Object.entries(SEARCHES).map(([key, [name, color]]) =>
      ({ key, name: label(name), value: DATA.vtune[vtuneSize][key][field], color: COLORS[color] })), (v) => `${v.toFixed(1)}%`, { max: 100 });
    return element("div", {}, element("h3", {}, title), list);
  }));
}

// ---- 動態工作負載 ----

const dynamic = { workload: "update_range", baseline: false };

function drawDynamic() {
  const styles = Object.fromEntries(["HashTable", "RedBlackTree", "SortedArray", ...(dynamic.baseline ? ["StdUnorderedMap", "StdMap"] : [])]
    .map((key) => [key, STRUCTURES[key]]));
  const series = makeSeries(styles, DATA.dynamic[dynamic.workload]);
  summarize($("dynamic-insight"), series.filter((s) => !s.key.startsWith("Std")), true);
  caption($("dynamic-title"), t("平均單次操作時間", "Mean time per operation"), label(WORKLOADS[dynamic.workload]));
  lineChart($("dynamic-chart"), {
    series, format: formatTime, log: true, xTicks: [1000, 10000, 100000, 1e6],
    label: t("持續更新時平均每次操作的時間，數值見下方表格", "Mean time per operation under continuous updates; values are in the table below"),
  });
  dataTable($("dynamic-table"), series, formatTime);
}

// ---- 主要結果與導覽 ----

function showResults() {
  const last = (points) => points[points.length - 1][1];
  const { BinarySearch, EytzingerSearch } = DATA.searches;
  const { HashTable, RedBlackTree } = DATA.dynamic.update_range;
  const { optimal, total } = DATA.evaluation.time;
  const times = (ratio) => {
    const value = ratio >= 100 ? (Math.round(ratio / 10) * 10).toLocaleString("en-US") : ratio.toFixed(1);
    return t(`${value} 倍`, `${value}×`);
  };
  $("result-layout").textContent = times(DATA.hero);
  $("result-search").textContent = times(last(BinarySearch) / last(EytzingerSearch));
  $("result-dynamic").textContent = times(last(HashTable) / last(RedBlackTree));
  $("result-selector").textContent = `${((100 * optimal) / total).toFixed(0)}%`;
  $("result-selector-text").textContent = t(
    `自動選擇模型選中最快者的比例（${total} 個工作中的 ${optimal} 個）`,
    `Share of tasks where the automatic selection model picked the fastest option (${optimal} of ${total})`);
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

// ---- 語言切換 ----

function fillSelect(select, options, value) {
  select.replaceChildren(...Object.entries(labels(options)).map(([key, text]) => element("option", { value: key }, text)));
  select.value = value;
}

function drawAll() {
  drawGrowth();
  drawSelector();
  drawBinary();
  drawVtune();
  drawDynamic();
}

// 以目前的語言重建所有文字；已選的條件存在各區的狀態中，不受影響。
function render() {
  document.documentElement.lang = t("zh-Hant", "en");
  for (const node of document.querySelectorAll("[data-en]")) {
    node.dataset.zh ??= node.textContent;
    node.textContent = node.dataset[language];
  }
  for (const node of document.querySelectorAll("[data-en-label]")) {
    node.dataset.zhLabel ??= node.getAttribute("aria-label");
    node.setAttribute("aria-label", t(node.dataset.zhLabel, node.dataset.enLabel));
  }
  for (const button of document.querySelectorAll("[data-language]")) {
    button.setAttribute("aria-pressed", button.dataset.language === language);
  }
  showResults();
  fillSelect($("growth-operation"), GROWTH_OPERATIONS, growth.operation);
  fillSelect($("dynamic-workload"), WORKLOADS, dynamic.workload);
  segments($("growth-distribution"), labels(DISTRIBUTION_BUTTONS), growth.distribution, (v) => { growth.distribution = v; drawGrowth(); });
  segments($("growth-scale"), { linear: t("線性", "Linear"), log: t("對數", "Log") }, growth.scale, (v) => { growth.scale = v; drawGrowth(); });
  segments($("selector-task"), { sort: t("排序", "Sort"), index: t("建立後查詢", "Build, then query"), dynamic: t("動態更新", "Updates") }, selector.task, chooseTask);
  segments($("vtune-size"), { 100000: t("10 萬筆", "100,000"), 1000000: t("100 萬筆", "1 million"), 5000000: t("500 萬筆", "5 million") }, vtuneSize, (v) => { vtuneSize = v; drawVtune(); });
  buildInputs();
  drawAll();
}

// 網址的 ?lang=en 優先，其次是上次的選擇；瀏覽器禁止儲存時仍可切換，只是不會記住。
function preferredLanguage() {
  let saved = null;
  try { saved = localStorage.getItem("language"); } catch { /* 無法讀取時使用預設值 */ }
  return (new URLSearchParams(location.search).get("lang") || saved) === "en" ? "en" : "zh";
}

function switchLanguage(next) {
  if (next === language) return;
  // 兩種語言的段落高度不同，切換後讓正在看的章節留在原位
  const reading = [...document.querySelectorAll("section")].filter((s) => s.getBoundingClientRect().top < innerHeight * 0.4).pop();
  const before = reading?.getBoundingClientRect().top;
  language = next;
  try { localStorage.setItem("language", next); } catch { /* 不影響切換 */ }
  render();
  if (reading) scrollBy({ top: reading.getBoundingClientRect().top - before, behavior: "instant" });
}

// ---- 啟動 ----

function start() {
  language = preferredLanguage();
  render();
  for (const button of document.querySelectorAll("[data-language]")) {
    button.addEventListener("click", () => switchLanguage(button.dataset.language));
  }
  $("growth-operation").addEventListener("change", (event) => { growth.operation = event.target.value; drawGrowth(); });
  $("dynamic-workload").addEventListener("change", (event) => { dynamic.workload = event.target.value; drawDynamic(); });
  $("dynamic-baseline").addEventListener("change", (event) => { dynamic.baseline = event.target.checked; drawDynamic(); });
  trackSection();
  let lastWidth = innerWidth;
  addEventListener("resize", () => {
    if (innerWidth !== lastWidth) { lastWidth = innerWidth; drawAll(); }
  });
}

start();
