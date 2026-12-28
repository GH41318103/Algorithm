"use strict";

// 互動展示網頁的程式。由 tools/build_web.py 填入 index.html，不使用外部函式庫。
//
// 運作原理
//   DATA    build_web.py 產生的量測資料，寫在 app.js 之前；每個點為 [資料量, 平均, 最小, 最大]。
//   狀態    各區有一個物件（growth、sorting、selector...）記錄目前選擇的條件。
//   繪製    各區有一個 draw 函式，依狀態從 DATA 取出資料，重新產生圖表、表格與說明文字。
//
//   操作控制項時：更新狀態 -> 呼叫該區的 draw 函式。
//   切換語言時：由 render() 重建全部文字；狀態不變，因此選擇的條件會保留。
//
//   文字中的倍率都由 DATA 計算，重新量測後不必手動修改。

// ---- 語言：文字以 [中文, 英文] 成對撰寫；page.html 的英文寫在 data-en ----

let language = "zh";
const t = (chinese, english) => (language === "en" ? english : chinese);
const label = (pair) => t(...pair);
const labels = (options) => Object.fromEntries(Object.entries(options).map(([key, pair]) => [key, label(pair)]));

// ---- 名稱與顏色：顏色固定跟著結構，不隨篩選改變 ----

const COLORS = { blue: "#1f63a8", orange: "#d2622a", green: "#1b8f7a", violet: "#7b5ea7", grey: "#7a8593" };
// 每個結構的 [中文與英文名稱, 顏色, 標記形狀]。顏色與形狀並用，不靠顏色也能分辨。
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
  StdSort: [["std::sort", "std::sort"], "grey", "diamond"],
  StdStableSort: [["std::stable_sort", "std::stable_sort"], "violet", "diamond"],
};
const PIVOTS = {
  first: [["首元素", "First element"], "orange", "square"],
  median3: [["三數取中", "Median of three"], "green", "triangle"],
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

// 都以三位有效數字顯示；measured 會補上結尾的 0，例如 1.50。
const round = (value) => value.toLocaleString("en-US", { maximumSignificantDigits: 3 });
const measured = (value) => value.toLocaleString("en-US", { minimumSignificantDigits: 3, maximumSignificantDigits: 3 });
// 由大到小找出第一個不超過數值的單位，例如 1500 µs 會顯示為 1.50 ms。
const scaled = (value, units, digits = measured) => {
  const unit = units.find(([limit]) => value >= limit) || units[units.length - 1];
  return `${digits(value / unit[0])} ${unit[1]}`;
};
// 量測值固定三位有效數字；座標軸刻度傳入 round 以省略結尾的 0
const formatTime = (ms, digits) => scaled(ms, [[1000, t("秒", "s")], [1, "ms"], [1e-3, "µs"], [1e-6, "ns"]], digits);
const formatEnergy = (mj, digits) => scaled(mj, [[1000, "J"], [1, "mJ"], [1e-3, "µJ"], [1e-6, "nJ"]], digits);
const formatBytes = (n) => scaled(n, [[1e6, "MB"], [1e3, "KB"], [1, "B"]]);
const formatCount = (n) => t(n >= 10000 ? `${round(n / 10000)} 萬` : round(n),
  n >= 1e6 ? `${round(n / 1e6)} million` : round(n));
const formatTick = (n) => t(formatCount(n), n >= 1e6 ? `${round(n / 1e6)}M` : n >= 1000 ? `${round(n / 1000)}K` : round(n));
const withUnit = (n, chinese, english) => t(`${formatCount(n)}${n >= 10000 ? "" : " "}${chinese}`, `${formatCount(n)} ${english}`);
const formatItems = (n) => withUnit(n, "筆", "items");
const formatQueries = (n) => withUnit(n, "次", "queries");
// 兩端單位相同時只寫一次單位
const formatRange = (format, low, high) => {
  const [a, b] = [format(low), format(high)].map((text) => text.split(" "));
  return `${a[1] === b[1] ? a[0] : a.join(" ")}–${b.join(" ")}`;
};
const formatTimes = (ratio) => (ratio >= 100 ? Math.round(ratio).toLocaleString("en-US") : ratio.toFixed(1));

// ---- 成本模型：與 src/algorithm_selector.cpp、src/dynamic_workload.cpp 相同 ----

// 去除重複並由小到大排列。
const unique = (values) => [...new Set(values)].sort((a, b) => a - b);

// 找出包圍 value 的兩個相鄰刻度；超出範圍時回傳最靠近端點的一對。
function bracket(ticks, value) {
  let upper = ticks.findIndex((tick) => tick >= value);
  if (upper < 0) upper = ticks.length - 1;
  if (upper === 0) {
    if (ticks.length === 1) return [ticks[0], ticks[0]];
    upper = 1;
  }
  return [ticks[upper - 1], ticks[upper]];
}

// 線性內插：通過 (x0, y0) 與 (x1, y1) 的直線在 x 處的高度。
const interpolate = (x, x0, x1, y0, y1) => (x1 === x0 ? y0 : y0 + ((y1 - y0) * (x - x0)) / (x1 - x0));

// profile = { size, disorder, few }；成本為毫秒，或以能量為目標時的毫焦耳。
// 在「錯位比例 x 資料量」的格點上，以對數座標做雙線性內插。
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

// 兩種排序的估計成本。
function sortCosts(profile, energy) {
  return ["QuickSort", "MergeSort"].map((s) => [s, estimate(s, "sort", profile, energy)]);
}

// 索引的總成本 = 建立一次 + 查詢次數 x 單次查詢。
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

// 以下為產生網頁元素的小工具。element 產生 HTML，svg 產生圖形；
// 文字一律以文字節點加入，不會被當成 HTML 解讀。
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

// 一排按鈕，同時只有一個被選取。aria-pressed 讓螢幕閱讀器也能得知目前的選擇。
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

// 資料點的標記：圓形、方形、三角形或菱形，加上白邊以便在線上辨識。
function marker(shape, x, y, color, r = 4.5) {
  const paths = {
    square: `M${x - r + 0.5} ${y - r + 0.5}h${2 * r - 1}v${2 * r - 1}h${1 - 2 * r}z`,
    triangle: `M${x} ${y - r - 0.5}L${x + r + 0.5} ${y + r - 0.5}H${x - r - 0.5}z`,
    diamond: `M${x} ${y - r - 1}L${x + r + 1} ${y}L${x} ${y + r + 1}L${x - r - 1} ${y}z`,
  };
  const style = { fill: color, stroke: "#fff", "stroke-width": 1.5 };
  return shape === "circle" ? svg("circle", { cx: x, cy: y, r, ...style }) : svg("path", { d: paths[shape], ...style });
}

// 圖例與提示中的小圖示。
function swatch(shape, color) {
  const icon = svg("svg", { width: 16, height: 16, "aria-hidden": true });
  icon.append(marker(shape, 8, 8, color));
  return icon;
}

// 線性刻度：間距取 1、2、5 乘以 10 的次方，讓刻度為容易閱讀的整數。
function linearTicks(max) {
  const rough = max / 5;
  const power = 10 ** Math.floor(Math.log10(rough));
  const step = [1, 2, 5, 10].map((k) => k * power).find((k) => k >= rough);
  return Array.from({ length: Math.floor(max / step + 1e-9) + 1 }, (_, i) => i * step);
}

// 對數刻度：每個 10 的次方一格；超過 7 格時等距省略。
function logTicks(min, max) {
  const ticks = [];
  for (let e = Math.floor(Math.log10(min)); e <= Math.ceil(Math.log10(max)); e += 1) ticks.push(10 ** e);
  const every = Math.ceil(ticks.length / 7);
  return ticks.filter((_, i) => i % every === 0);
}

// 最快者易主的位置。兩側都須有領先超過兩成的量測點，才不會把誤差造成的來回交錯算進去。
function crossings(series) {
  // 由小到大檢查每個資料量，記錄領先者；領先者改變時，往回找出交叉發生的區間。
  const own = series.filter((s) => !s.key.startsWith("Std"));
  const xs = own[0].points.map((p) => p[0]);
  const found = [];
  let leader = null;
  xs.forEach((_, i) => {
    const [first, second] = [...own].sort((a, b) => a.points[i][1] - b.points[i][1]);
    if (second.points[i][1] / first.points[i][1] < 1.2) return;
    if (leader && leader !== first) {
      let k = i - 1;
      while (leader.points[k][1] > first.points[k][1]) k -= 1;
      found.push({ from: leader, to: first, k, low: xs[k], high: xs[k + 1] });
    }
    leader = first;
  });
  return found;
}

// 估計文字寬度（像素）：中文較寬，英文與數字較窄。用於排版，不需要精確。
const textWidth = (text) => [...text].reduce((n, c) => n + (c > "ÿ" ? 14.5 : 8), 0);

// 折線圖。options: series [{name, color, shape, points: [[x, y, low, high]]}]、format、log、xTicks、cursor、short（較矮）
function lineChart(container, options) {
  // 以下依序為：計算範圍與刻度、座標換算、交叉點、繪製圖形、標籤、互動提示。
  const width = Math.max(container.clientWidth, 280);
  const compact = width < 640;
  const height = present.on ? (options.smooth || options.short ? 270 : 370) : compact || options.short ? 320 : 430;
  const { series, format } = options;
  const all = series.flatMap((s) => s.points);
  const xs = unique(all.map((p) => p[0]));
  const low = Math.min(...all.map((p) => p[2] ?? p[1]));
  const high = Math.max(...all.map((p) => p[3] ?? p[1]));
  const yTicks = options.log ? logTicks(low, high) : linearTicks(high * 1.06);
  const y0 = options.log ? Math.log(Math.min(low * 0.8, yTicks.find((t) => t >= low) || low)) : 0;
  const y1 = options.log ? Math.log(high * 1.3) : high * 1.06;
  const longest = Math.max(...series.map((s) => textWidth(s.name)));
  const box = { left: 74, right: width - (compact ? 14 : longest + 22), top: 14, bottom: height - 48 };
  // 資料量換算為水平位置，橫軸固定為對數。
  const x = (v) => box.left + 8 + (box.right - box.left - 16) *
    (Math.log(v / xs[0]) / Math.log(xs[xs.length - 1] / xs[0]));
  // 交叉點的說明排在繪圖區上方，彼此重疊時換行
  const value = (v) => (options.log ? Math.log(v) : v);
  // 在兩個量測點之間，以差距的比例推算兩條線相交的位置。
  const marks = crossings(series).map(({ from, to, k, low: a, high: b }) => {
    const gap = (i) => value(from.points[i][1]) - value(to.points[i][1]);
    const part = gap(k) / (gap(k) - gap(k + 1));
    const level = value(from.points[k][1]) + part * (value(from.points[k + 1][1]) - value(from.points[k][1]));
    const at = x(a) + part * (x(b) - x(a));
    const where = options.smooth ? t(`約 ${formatItems(tidy(Math.sqrt(a * b)))}`, `About ${formatTick(tidy(Math.sqrt(a * b)))}`)
      : t(`${formatTick(a)}–${formatTick(b)}${b >= 10000 ? "" : " "}筆`, `${formatTick(a)}–${formatTick(b)}`);
    const text = t(`${where}：${spaced(to.name, "開始快過")}${from.name}`, `${where}: ${to.name} overtakes ${from.name.toLowerCase()}`);
    const half = textWidth(text) / 2;
    return { at, level, text, half, middle: Math.min(Math.max(at, half + 2), width - half - 2), row: 0 };
  });
  marks.forEach((m, i) => { while (marks.slice(0, i).some((o) => o.row === m.row && Math.abs(o.middle - m.middle) < o.half + m.half + 12)) m.row += 1; });
  box.top += marks.length ? 22 * (Math.max(...marks.map((m) => m.row)) + 1) : 0;
  // 數值換算為垂直位置。SVG 的 y 軸向下，因此由底部往上減。
  const y = (v) => box.bottom - (box.bottom - box.top) * (((options.log ? Math.log(v) : v) - y0) / (y1 - y0));

  // 以 SVG 繪製：先畫格線與刻度，再畫範圍、曲線與標記，後畫的會蓋住先畫的。
  const chart = svg("svg", { viewBox: `0 0 ${width} ${height}`, height, tabindex: 0, role: "img", "aria-label": options.label });
  for (const tick of yTicks) {
    const at = y(tick);
    if (at > box.bottom + 1 || at < box.top - 1) continue;
    chart.append(svg("line", { x1: box.left, x2: box.right, y1: at, y2: at, stroke: "#e3e8ed" }));
    chart.append(svg("text", { x: box.left - 10, y: at + 5, "text-anchor": "end" }, tick === 0 ? "0" : format(tick, round)));
  }
  for (const tick of options.xTicks) {
    chart.append(svg("text", { x: x(tick), y: box.bottom + 22, "text-anchor": "middle" }, formatTick(tick)));
  }
  chart.append(svg("text", { x: (box.left + box.right) / 2, y: height - 4, "text-anchor": "middle" }, t("資料量（筆，對數）", "Data size (items, log)")));

  if (options.cursor) {
    const at = x(options.cursor);
    chart.append(svg("line", { x1: at, x2: at, y1: box.top, y2: box.bottom, stroke: "#16202e", "stroke-dasharray": "4 4" }));
  }
  for (const s of series.filter((item) => item.points[0][2] !== undefined)) {  // 種子間的最小到最大值
    const edge = (points, k) => points.map((p) => `${x(p[0]).toFixed(1)} ${y(p[k]).toFixed(1)}`);
    const outline = [...edge(s.points, 3), ...edge([...s.points].reverse(), 2)];
    chart.append(svg("path", { d: `M${outline.join("L")}Z`, fill: s.color, "fill-opacity": 0.16 }));
  }
  const crosshair = svg("line", { y1: box.top, y2: box.bottom, stroke: "#8b96a3", visibility: "hidden" });
  chart.append(crosshair);
  for (const s of series) {
    const path = s.points.map((p, i) => `${i ? "L" : "M"}${x(p[0]).toFixed(1)} ${y(p[1]).toFixed(1)}`).join("");
    chart.append(svg("path", { d: path, fill: "none", stroke: s.color, "stroke-width": 2, "stroke-linejoin": "round" }));
    if (!options.smooth) s.points.forEach((p) => chart.append(marker(s.shape, x(p[0]), y(p[1]), s.color)));
  }

  for (const m of marks) {
    const at = box.bottom - (box.bottom - box.top) * ((m.level - y0) / (y1 - y0));
    const line = 14 + 22 * m.row;
    chart.append(svg("line", { x1: m.at, x2: m.at, y1: line + 6, y2: at - 9, stroke: "#5a6675" }));
    chart.append(svg("circle", { cx: m.at, cy: at, r: 9, fill: "none", stroke: "#16202e", "stroke-width": 1.5 }));
    chart.append(svg("text", { x: m.middle, y: line, "text-anchor": "middle", class: "cross" }, m.text));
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
  // 顯示第 i 個資料量的垂直線與提示框，各系列由大到小排列，與線條的上下順序一致。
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
        if (p[2] !== undefined) row.append(element("td", {}, element("small", {}, formatRange(format, p[2], p[3]))));
        table.append(row);
      });
    const tip = $("tip");
    tip.replaceChildren(element("b", {}, formatItems(xs[i])), table);
    tip.hidden = false;
    // 提示框放在游標右側；空間不足時改放左側，並限制在視窗之內。
    const left = clientX + 18 + tip.offsetWidth > innerWidth ? clientX - tip.offsetWidth - 18 : clientX + 18;
    tip.style.left = `${Math.max(8, left)}px`;
    tip.style.top = `${Math.max(8, Math.min(clientY - tip.offsetHeight / 2, innerHeight - tip.offsetHeight - 8))}px`;
  };
  const hide = () => { crosshair.setAttribute("visibility", "hidden"); $("tip").hidden = true; };
  // 由滑鼠位置找出最接近的資料量。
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

// 平均值與最小到最大值；超過三個系列時上下排列，避免表格過寬
function dataTable(container, series, format) {
  const xs = unique(series.flatMap((s) => s.points.map((p) => p[0])));
  const stacked = series.length > 3;
  const table = element("table", { class: stacked ? "stacked" : "ranged" });
  table.append(element("tr", {}, element("th", { scope: "col" }, t("資料量", "Data size")),
    ...series.map((s) => element("th", { scope: "col", colspan: stacked ? 1 : 2 }, s.name))));
  for (const n of xs) {
    table.append(element("tr", {}, element("td", {}, formatCount(n)), ...series.flatMap((s) => {
      const p = s.points.find((q) => q[0] === n);
      const range = element("small", {}, p ? formatRange(format, p[2], p[3]) : "");
      const mean = p ? format(p[1]) : "–";
      return stacked ? [element("td", {}, mean, range)] : [element("td", {}, mean), element("td", {}, range)];
    })));
  }
  container.replaceChildren(table);
}

// 橫條比較。項目有 low、high 時畫出範圍線。options: max 為滿格的數值；best 為最佳者，並列出相對倍率
function bars(container, items, format, { max, best } = {}) {
  const full = max || Math.max(...items.map((item) => item.high ?? item.value));
  const base = best && items.find((item) => item.key === best).value;
  container.replaceChildren(...items.map((item) => {
    const fill = element("div", { class: "fill", style: `width:${(100 * item.value) / full}%;background:${item.color}` });
    const track = element("div", { class: "track" }, fill);
    if (item.high !== undefined) {
      track.append(element("div", { class: "range", style: `left:${(100 * item.low) / full}%;width:${(100 * (item.high - item.low)) / full}%` }));
    }
    const row = element("div", { class: `compare${item.key === best ? " best" : ""}` },
      element("span", {}, item.name), track,
      element("span", { class: "value" }, format(item.value)));
    if (best) row.append(element("span", { class: "times" }, t(`${formatTimes(item.value / base)} 倍`, `${formatTimes(item.value / base)}×`)));
    return row;
  }));
}

// 圖表標題與較淡的補充說明。
function caption(container, title, detail) {
  container.replaceChildren(title, element("small", {}, detail));
}

// 將 DATA 中的資料配上名稱、顏色與形狀，轉成 lineChart 需要的格式；沒有資料的結構會略過。
const makeSeries = (styles, source) => Object.keys(styles).filter((key) => source[key]).map((key) => {
  const [name, color, shape] = styles[key];
  return { key, name: label(name), color: COLORS[color], shape, points: source[key] };
});

const strong = (text) => element("strong", {}, text);

// 英文句子中的名稱：小寫，排序法以外加上 the
const inSentence = (name) => `${/sort$/i.test(name) ? "" : "the "}${name.toLowerCase()}`;
const startSentence = (text) => (text.startsWith("std::") ? text : text[0].toUpperCase() + text.slice(1));

// 總結時的用語：within 為不判定優劣的差距。
const SUMMARIES = {
  time: {
    within: 1.2, format: formatTime, near: ["兩成", "20%"], worst: ["最慢", "is the slowest, taking"], amount: "as long", verb: "takes",
    best: (value) => t(`最快，為 ${value}。`, ` is the fastest at ${value}. `),
  },
  energy: {
    within: 1.3, format: formatEnergy, near: ["三成", "30%"], worst: ["耗能最高", "uses the most,"], amount: "as much energy", verb: "uses",
    best: (value) => t(`能量最低，為 ${value}。`, ` uses the least energy, at ${value}. `),
  },
};
SUMMARIES.operation = {
  ...SUMMARIES.time, best: (value) => t(`最快，平均單次操作 ${value}。`, ` is the fastest, averaging ${value} per operation. `),
};

// 以最大資料量總結：最佳者與倍率；差距太小時不判定優劣。
function summarize(container, series, style = SUMMARIES.time) {
  const last = series.map((s) => [s.name, s.points[s.points.length - 1]]).sort((a, b) => a[1][1] - b[1][1]);
  const [first, second] = last;
  const slowest = last[last.length - 1];
  const times = (item) => formatTimes(item[1][1] / first[1][1]);
  const [one, two, slow] = [first, second, slowest].map((item) => t(item[0], inSentence(item[0])));
  const at = t(`${formatItems(first[1][0])}時，`, `At ${formatItems(first[1][0])}, `);
  if (second[1][1] / first[1][1] < style.within) {
    container.replaceChildren(at, strong(t(`${spaced(one, "與")}${/^\w/.test(two) ? " " : ""}${two}`, `${one} and ${two}`)),
      t(`相差在${style.near[0]}以內，不判定優劣。`, ` are within ${style.near[1]} of each other and are not ranked.`));
    if (last.length > 2) {
      container.append(t(`${slow}${style.worst[0]}，是${/^\w/.test(one) ? " " : ""}${spaced(one, "的")} ${times(slowest)} 倍。`,
        ` ${startSentence(slow)} ${style.worst[1]} ${times(slowest)} times ${style.amount} as ${one}.`));
    }
    return;
  }
  container.replaceChildren(at, strong(one), t(spaced(one, ""), one).slice(one.length), style.best(style.format(first[1][1])));
  container.append(t(`${spaced(two, "是")}它的 ${times(second)} 倍`, `${startSentence(two)} ${style.verb} ${times(second)} times ${style.amount}`));
  container.append(last.length > 2 ? t(`，${spaced(slow, "是")} ${times(slowest)} 倍。`, `, and ${slow} ${times(slowest)} times.`) : t("。", "."));
}

// 英文名稱後接中文時加空格
const spaced = (name, next) => `${name}${/\w$/.test(name) ? " " : ""}${next}`;

// 補充最快者在哪個資料量區間易主。
function describeCrossings(container, series) {
  for (const { from, to, low, high } of crossings(series)) {
    container.append(t(`${spaced(to.name, "在")} ${formatCount(low)}至 ${formatItems(high)}之間開始快過${from.name}。`.replace(/(\d)至/, "$1 至"),
      ` ${startSentence(inSentence(to.name))} overtakes ${inSentence(from.name)} between ${formatCount(low)} and ${formatItems(high)}.`));
  }
}

// ---- 成長曲線 ----

const growth = { operation: "Linear/traverse", distribution: "random", scale: "linear" };

// 依目前的操作、分布與座標軸，重畫成長曲線、說明文字與數據表。
function drawGrowth() {
  const series = makeSeries(STRUCTURES, DATA.growth[growth.operation][growth.distribution]);
  summarize($("growth-insight"), series);
  describeCrossings($("growth-insight"), series);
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

// ---- 節點位置 ----

// 將結構的單一資料點轉成橫條圖的項目。
const barItems = (source) => Object.keys(STRUCTURES).filter((key) => source[key]).map((key) => {
  const [[, value, low, high]] = source[key];
  return { key, name: label(STRUCTURES[key][0]), color: COLORS[STRUCTURES[key][1]], value, low, high };
});

// 比較節點相鄰與散落。兩張圖共用相同的滿格數值，長度才能直接比較。
function drawLayout() {
  const { adjacent, scattered } = DATA.layout;
  const groups = [["layout-adjacent", barItems(adjacent)], ["layout-scattered", barItems(scattered)]];
  const max = Math.max(...groups.flatMap(([, items]) => items.map((item) => item.high)));
  for (const [id, items] of groups) bars($(id), items, formatTime, { max, best: "Array" });

  const time = (source, key) => source[key][0][1];
  const slowdown = (key) => formatTimes(time(scattered, key) / time(adjacent, key));
  const gap = (source) => formatTimes(time(source, "LinkedList") / time(source, "Array"));
  const last = (points) => points[points.length - 1][1];
  const curve = DATA.growth["Linear/traverse"].random;
  const curveGap = formatTimes(last(curve.LinkedList) / last(curve.Array));
  $("layout-adjacent-note").textContent = t(
    `讀取順序與記憶體順序一致，硬體仍能預取，是鏈結串列的理想情況。成長曲線採用這種配置，因此 500 萬筆時只差 ${curveGap} 倍。`,
    `Nodes are read in memory order, so the hardware can still prefetch them: the ideal case for a linked list. The growth curves use this layout, which is why the gap there is only ${curveGap} times at 5 million items.`);
  $("layout-insight").replaceChildren(
    t("節點散落後，鏈結串列慢了 ", "Scattering the nodes makes the linked list "), strong(t(`${slowdown("LinkedList")} 倍`, `${slowdown("LinkedList")} times`)),
    t(`，與陣列的差距由 ${gap(adjacent)} 倍擴大為 `, ` slower and widens its gap to the array from ${gap(adjacent)} to `), strong(t(`${gap(scattered)} 倍`, `${gap(scattered)} times`)),
    t(`。分塊鏈結串列每個節點存放 14 個元素，跳躍次數較少，只慢了 ${slowdown("UnrolledLinkedList")} 倍。`,
      `. The unrolled linked list stores 14 items per node, so it jumps less often and is only ${slowdown("UnrolledLinkedList")} times slower.`));
}

// ---- 排序比較 ----

const sorting = { distribution: "random" };

// 上方比較自製排序與標準函式庫，下方比較兩種 pivot 選擇遇到升序輸入的時間。
function drawSorting() {
  const items = barItems(DATA.sorting[sorting.distribution]);
  const best = items.reduce((a, b) => (b.value < a.value ? b : a)).key;
  caption($("sorting-title"), t("排序 100 萬筆的時間", "Time to sort 1 million items"),
    t(`${label(DISTRIBUTIONS[sorting.distribution])}資料`, `${label(DISTRIBUTIONS[sorting.distribution])} data`));
  bars($("sorting-bars"), items, formatTime, { best });
  summarize($("sorting-insight"), items.map((item) => ({ name: item.name, points: [[1e6, item.value]] })));

  const series = makeSeries(PIVOTS, DATA.pivot);
  lineChart($("pivot-chart"), {
    series, format: formatTime, log: true, short: true, xTicks: [20000, 40000, 80000],
    label: t("兩種 pivot 選擇的排序時間，數值見數據表", "Sorting time for two pivot choices; values are in the data table"),
  });
  dataTable($("pivot-table"), series, formatTime);
  const { first, median3 } = DATA.pivot;
  const end = first.length - 1;
  $("pivot-insight").textContent = t(
    `輸入完全升序時，${formatItems(first[end][0])}資料以首元素作為 pivot 比三數取中慢 ${formatTimes(first[end][1] / median3[end][1])} 倍。資料量加倍，前者約需 ${round(tidy(first[end][1] / first[end - 1][1]))} 倍時間，符合 O(N²)；後者約 ${round(tidy(median3[end][1] / median3[end - 1][1]))} 倍。`,
    `On fully ascending input of ${formatItems(first[end][0])}, a first-element pivot is ${formatTimes(first[end][1] / median3[end][1])} times slower than median of three. Doubling the data takes about ${round(tidy(first[end][1] / first[end - 1][1]))} times as long, consistent with O(N²), against about ${round(tidy(median3[end][1] / median3[end - 1][1]))} times for median of three.`);
}

// ---- 能量與記憶體 ----

const resource = { operation: "Sort/sort", distribution: "nearly_sorted" };

// 上方為 CPU 能量，下方為記憶體用量。
function drawResources() {
  const source = DATA.energy[resource.operation][resource.distribution];
  const items = Object.keys(STRUCTURES).filter((key) => source[key]).map((key) => {
    const [value, low, high] = source[key];
    return { key, name: label(STRUCTURES[key][0]), color: COLORS[STRUCTURES[key][1]], value, low, high };
  });
  const distribution = t(`${label(DISTRIBUTIONS[resource.distribution])}資料`, `${label(DISTRIBUTIONS[resource.distribution])} data`);
  caption($("energy-title"), t("CPU 能量", "CPU energy"), `${label(GROWTH_OPERATIONS[resource.operation])}${t("，", ", ")}${t(distribution, distribution.toLowerCase())}`);
  bars($("energy-bars"), items, formatEnergy, { best: items.reduce((a, b) => (b.value < a.value ? b : a)).key });
  summarize($("energy-insight"), items.map((item) => ({ name: item.name, points: [[1e6, item.value]] })), SUMMARIES.energy);

  const table = element("table");
  const row = (tag, cells) => element("tr", {}, ...cells.map((cell) => element(tag, tag === "th" ? { scope: "col" } : {}, cell)));
  table.append(row("th", [t("演算法", "Algorithm"), t("平均", "Mean"), t("最小", "Minimum"), t("最大", "Maximum")]),
    ...items.map((item) => row("td", [item.name, ...[item.value, item.low, item.high].map((v) => formatEnergy(v))])));
  $("energy-table").replaceChildren(table);

  const memory = DATA.memory[resource.distribution];
  caption($("memory-title"), t("記憶體用量", "Memory use"), distribution);
  bars($("memory-bars"), Object.keys(STRUCTURES).filter((key) => memory[key]).map((key) =>
    ({ key, name: label(STRUCTURES[key][0]), value: memory[key], color: COLORS.grey })), formatBytes);
  const [hash, tree] = [memory.HashTable, memory.RedBlackTree].map((v) => formatBytes(v));
  const ratio = memory.HashTable / memory.BinarySearch;
  $("memory-insight").textContent = ratio > 1
    ? t(`500 萬筆時，雜湊表需要 ${hash}，是排序陣列的 ${formatTimes(ratio)} 倍；紅黑樹需要 ${tree}。`,
      `At 5 million items, the hash table needs ${hash}, ${formatTimes(ratio)} times as much as the sorted array; the red-black tree needs ${tree}.`)
    : t(`500 萬筆時，雜湊表與紅黑樹將重複的鍵合併計數，只需 ${hash} 與 ${tree}。`,
      `At 5 million items, the hash table and red-black tree merge duplicate keys into counts and need only ${hash} and ${tree}.`);
}

// ---- 自動選擇 ----

// 目前的工作與條件。索引、排序與動態工作各自使用其中一部分。
const selector = {
  task: "index", size: 1e6, trait: "random", disorder: 0.01, queries: 1e5, goal: "time",
  dynamicSize: 1e5, update: 0.3, range: 0.01,
};
// 保留兩位有效數字，讓滑桿的數值容易閱讀。
const tidy = (value) => Number(value.toPrecision(2));

// 滑桿。對數滑桿將 0 到 200 格換算為 min 到 max，
// 每格的倍率相同，因此 1,000 到 1,000 萬之間都容易調整。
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

// 有標題的一組按鈕。
function choice(name, options, value, onChange) {
  const box = element("div", { class: "segments" });
  segments(box, options, value, onChange);
  return element("fieldset", {}, element("legend", {}, name), box);
}

const percent = (value) => `${round(value * 100)}%`;

// 依工作類型產生需要的控制項，例如只有近乎已排序的資料才需要設定錯位比例。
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

// 以目前的條件，計算各選項在指定資料量下的估計成本。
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

// 顯示建議的演算法、各選項的估計成本，以及成本隨資料量的變化。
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
  // 在對數座標上等距取 41 個資料量，各自估計成本後連成曲線。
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

// 切換工作類型，並重建對應的控制項。
function chooseTask(task) {
  selector.task = task;
  buildInputs();
  drawSelector();
}

// ---- 改良二分搜尋 ----

let vtuneSize = "5000000";

// 三種二分搜尋的查詢時間。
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

// 搜尋過程示意：步驟與 binary_search.cpp、branchless_search.cpp、eytzinger_search.cpp 相同。
// 鍵為 1 到 63，每條快取行 8 個元素；Eytzinger 的位置 0 不使用。
const WALK_SIZE = 63;
const PER_LINE = 8;
const walk = { target: 18, step: 6, timer: null };

const sortedCells = Array.from({ length: WALK_SIZE }, (_, i) => i + 1);
const eytzingerCells = [null];
(function fill(next, node) {  // 中序走訪，同 EytzingerArray::fill
  if (node > WALK_SIZE) return next;
  const middle = fill(next, 2 * node);
  eytzingerCells[node] = sortedCells[middle];
  return fill(middle + 1, 2 * node + 1);
}(0, 1));

// 各版本依序讀取的位置；prefetch 為該步驟預先讀取的快取行。
// 原版：檢查中間的元素，範圍縮小一半。
function walkOriginal(target) {
  const steps = [];
  let [low, high] = [0, WALK_SIZE];
  while (low < high) {
    const at = low + Math.floor((high - low) / 2);
    steps.push({ at });
    if (sortedCells[at] < target) low = at + 1; else high = at;
  }
  return steps;
}

// 無分支：固定減去一半的長度，比較結果只決定起點是否前進。
function walkBranchless(target) {
  const steps = [];
  let [base, length] = [0, WALK_SIZE];
  while (length > 1) {
    const half = Math.floor(length / 2);
    steps.push({ at: base + half - 1 });
    if (sortedCells[base + half - 1] < target) base += half;
    length -= half;
  }
  return steps;
}

// Eytzinger：由位置 1 開始，往左為 2k，往右為 2k+1；同時預取位置 8k 到 8k+7 這一條快取行。
function walkEytzinger(target) {
  const steps = [];
  let node = 1;
  while (node <= WALK_SIZE) {
    steps.push({ at: node, prefetch: node * PER_LINE <= WALK_SIZE ? node : undefined });
    node = 2 * node + (eytzingerCells[node] < target ? 1 : 0);
  }
  return steps;
}

// 走到第 count 步時各快取行的狀態：waited 為用到時才讀取，prefetched 為提前讀取。
function lineStates(steps, count) {
  const lines = new Map();
  for (const { at, prefetch } of steps.slice(0, count)) {
    const line = Math.floor(at / PER_LINE);
    if (!lines.has(line)) lines.set(line, "waited");
    if (prefetch !== undefined && !lines.has(prefetch)) lines.set(prefetch, "prefetched");
  }
  return lines;
}

// 畫出 8 條快取行，標示走過的位置與快取行的狀態，並以文字說明目前的步驟。
function walkGrid(title, cells, steps) {
  const lines = lineStates(steps, walk.step);
  const visited = steps.slice(0, walk.step).map(({ at }) => at);
  const current = visited[visited.length - 1];
  const grid = element("div", { class: "cells", "aria-hidden": true });
  for (let line = 0; line < 8; line += 1) {
    const state = lines.get(line);
    const row = element("div", { class: `line ${state || ""}` });
    for (let i = line * PER_LINE; i < (line + 1) * PER_LINE; i += 1) {
      row.append(element("span", { class: i === current ? "current" : visited.includes(i) ? "visited" : "" }, `${cells[i] ?? ""}`));
    }
    row.append(element("em", {}, state === "waited" ? t("等待", "waited") : state === "prefetched" ? t("已預取", "prefetched") : ""));
    grid.append(row);
  }
  const value = cells[current];
  const status = !visited.length ? t("尚未開始。", "Not started.")
    : `${t(`第 ${walk.step} 步：讀取 ${value}，`, `Step ${walk.step}: read ${value}, `)}${value < walk.target
      ? t(`小於 ${walk.target}，往右找。`, `less than ${walk.target}, go right.`)
      : value > walk.target ? t(`大於 ${walk.target}，往左找。`, `greater than ${walk.target}, go left.`)
        : t(`等於 ${walk.target}，繼續往左確認。`, `equal to ${walk.target}, keep going left.`)}`;
  const found = walk.step === steps.length
    ? t(`搜尋結束，第 ${visited.findIndex((at) => cells[at] === walk.target) + 1} 步讀到的 ${walk.target} 就是答案。`,
      ` Done: the ${walk.target} read in step ${visited.findIndex((at) => cells[at] === walk.target) + 1} is the answer.`) : "";
  return element("div", {}, element("h3", {}, title), grid, element("p", { class: "status" }, status + found));
}

// 更新示意圖、按鈕狀態與累計次數的表格。
function drawWalk() {
  const { target, step } = walk;
  const [original, branchless, eytzinger] = [walkOriginal, walkBranchless, walkEytzinger].map((run) => run(target));
  $("walk-target").value = target;
  $("walk-target").setAttribute("aria-valuetext", target);
  $("walk-key").textContent = target;
  $("walk-play").textContent = walk.timer ? t("暫停", "Pause") : t("播放", "Play");
  $("walk-back").disabled = step === 0;
  $("walk-next").disabled = step === original.length;
  $("walk-grids").replaceChildren(
    walkGrid(t("原版：依大小排列", "Original: sorted order"), sortedCells, original),
    walkGrid(t("Eytzinger：依搜尋樹層序排列", "Eytzinger: search tree level order"), eytzingerCells, eytzinger));
  const waits = (steps) => [...lineStates(steps, step).values()].filter((state) => state === "waited").length;
  const table = element("table");
  const row = (tag, cells) => element("tr", {}, ...cells.map((cell) => element(tag, tag === "th" ? { scope: "col" } : {}, `${cell}`)));
  table.append(
    row("th", [t(`前 ${step} 步累計`, `Total after step ${step}`), t("CPU 猜測方向", "Direction guesses"), t("等待記憶體", "Waits for memory")]),
    row("td", [label(SEARCHES.BinarySearch[0]), step, waits(original)]),
    row("td", [label(SEARCHES.BranchlessSearch[0]), 0, waits(branchless)]),
    row("td", ["Eytzinger", 0, waits(eytzinger)]));
  $("walk-table").replaceChildren(table);
}

// 停止自動播放。
function stopWalk() {
  clearInterval(walk.timer);
  walk.timer = null;
}

// 手動移到指定的步驟，範圍為 0 到 6。
function moveWalk(step) {
  stopWalk();
  walk.step = Math.min(Math.max(step, 0), 6);
  drawWalk();
}

// 自動播放：每 1.1 秒前進一步，走完後停止；播放中再按一次則暫停。
function playWalk() {
  if (walk.timer) { stopWalk(); drawWalk(); return; }
  if (walk.step === 6) walk.step = 0;
  walk.timer = setInterval(() => {
    walk.step += 1;
    if (walk.step === 6) stopWalk();
    drawWalk();
  }, 1100);
  drawWalk();
}

// 三種版本的管線損失比例，資料來自 VTune。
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

// 動態工作負載。勾選後另外顯示標準函式庫，但文字說明只比較自製的結構。
function drawDynamic() {
  const styles = Object.fromEntries(["HashTable", "RedBlackTree", "SortedArray", ...(dynamic.baseline ? ["StdUnorderedMap", "StdMap"] : [])]
    .map((key) => [key, STRUCTURES[key]]));
  const series = makeSeries(styles, DATA.dynamic[dynamic.workload]);
  summarize($("dynamic-insight"), series.filter((s) => !s.key.startsWith("Std")), SUMMARIES.operation);
  describeCrossings($("dynamic-insight"), series);
  caption($("dynamic-title"), t("平均單次操作時間", "Mean time per operation"), label(WORKLOADS[dynamic.workload]));
  lineChart($("dynamic-chart"), {
    series, format: formatTime, log: true, xTicks: [1000, 10000, 100000, 1e6],
    label: t("持續更新時平均每次操作的時間，數值見下方表格", "Mean time per operation under continuous updates; values are in the table below"),
  });
  dataTable($("dynamic-table"), series, formatTime);
}

// ---- 邊緣運算：論點與 report.md 第 10 節相同，數值由量測資料計算 ----

// 各項節能議題對應的證據，數值取自 100 萬筆的能量評測。
function drawEdge() {
  const { energy, power, evaluation } = DATA;
  const [slower, extra] = [DATA.cores.time, DATA.cores.energy].map((ratio) => `${Math.round(100 * (ratio - 1))}%`);
  const mean = (operation, distribution, key) => energy[operation][distribution][key][0];
  const [hash, tree] = ["HashTable", "RedBlackTree"].map((key) => mean("Search/search", "random", key));
  const [quick, merge] = ["QuickSort", "MergeSort"].map((key) => mean("Sort/sort", "nearly_sorted", key));
  const near = (operation, key) => mean(operation, "nearly_sorted", key);
  // 兩種索引總能量相等的查詢次數 = 建立能量的差距 / 單次查詢能量的差距。
  const breakEven = tidy(1e5 * (near("Search/build", "HashTable") - near("Search/build", "BinarySearch"))
    / (near("Search/search", "BinarySearch") - near("Search/search", "HashTable")));
  const watts = power.map((w) => Math.round(w)).join("–");
  fillAdvice($("edge-table"), [t("節能議題", "Energy-saving topic"), t("本專題的證據", "Evidence from this project")], [
    [t("跑得快通常也省電", "Faster usually means less energy"),
      t(`各項目的平均功率只在 ${watts} W 之間，差距遠小於執行時間，因此能量主要由時間決定`, `Mean power stays within ${watts} W, a far smaller spread than in execution time, so energy depends mainly on time`)],
    [t("不更換硬體也能節能", "Savings without new hardware"),
      t(`隨機資料查詢 10 萬次，雜湊表用 ${formatEnergy(hash)}，紅黑樹用 ${formatEnergy(tree)}，相差 ${formatTimes(tree / hash)} 倍`, `100,000 lookups on random data take ${formatEnergy(hash)} with the hash table and ${formatEnergy(tree)} with the red-black tree, ${formatTimes(tree / hash)} times as much`)],
    [t("換用省電核心不一定省電", "Lower-power cores do not always save energy"),
      t(`改用 E-Core，時間平均多 ${slower}，能量也多約 ${extra}`, `On an E-core, the work takes ${slower} longer on average and uses about ${extra} more energy`)],
    [t("依資料特性選擇", "Fit the algorithm to the data"),
      t(`近乎已排序的資料用合併排序，能量只有快速排序的 ${percent(tidy(merge / quick))}`, `On nearly sorted data, merge sort uses ${percent(tidy(merge / quick))} of quicksort's energy`)],
    [t("依整個工作週期選擇", "Choose for the whole duty cycle"),
      t(`近乎已排序的資料，每次建立後查詢約 ${formatQueries(breakEven)}以下時排序陣列較省電，超過則是雜湊表`, `On nearly sorted data, the sorted array uses less energy up to about ${formatQueries(breakEven)} per build, and the hash table beyond that`)],
    [t("自動選擇省電的演算法", "Automatic low-energy selection"),
      t(`${evaluation.energy.total} 個能量驗證工作中，${evaluation.energy.optimal} 個選中最省電者`, `Picked the lowest-energy option in ${evaluation.energy.optimal} of ${evaluation.energy.total} validation tasks`)],
  ]);
}

// 以文字為主的表格
function fillAdvice(container, heads, items) {
  const table = element("table");
  table.append(element("tr", {}, ...heads.map((head) => element("th", { scope: "col" }, head))),
    ...items.map((cells) => element("tr", {}, ...cells.map((cell) => element("td", {}, cell)))));
  container.replaceChildren(table);
}

// ---- 結論：建議與 report.md 第 8 節相同，倍率由量測資料計算 ----

// 依使用情況列出建議、實測倍率與注意事項。
function drawConclusion() {
  const last = (points) => points[points.length - 1][1];
  const ratio = (source, slow, fast) => formatTimes(last(source[slow]) / last(source[fast]));
  const faster = (source, slow, fast) => t(`比${label(STRUCTURES[slow][0])}快 ${ratio(source, slow, fast)} 倍`,
    `${ratio(source, slow, fast)}× faster than ${inSentence(label(STRUCTURES[slow][0]))}`);
  const { largest: g, dynamic: d, searches, memory } = DATA;
  const traverse = g["Linear/traverse"].random;
  const search = g["Search/search"].random;
  const hashMemory = formatTimes(memory.random.HashTable / memory.random.BinarySearch);
  const items = [
    [t("循序走訪", "Sequential traversal"), t("陣列", "Array"), faster(traverse, "LinkedList", "Array"),
      t("必須使用串列時，改用分塊鏈結串列", "If a list is required, use an unrolled linked list")],
    [t("大量查詢，記憶體充足", "Many lookups, ample memory"), t("雜湊表", "Hash table"), faster(search, "BinarySearch", "HashTable"),
      t(`記憶體用量為排序陣列的 ${hashMemory} 倍`, `Needs ${hashMemory} times the memory of the sorted array`)],
    [t("資料固定，記憶體有限", "Fixed data, limited memory"), t("排序陣列加改良版二分搜尋", "Sorted array with improved binary search"),
      t(`比原版二分搜尋快 ${ratio(searches, "BinarySearch", "EytzingerSearch")} 倍`, `${ratio(searches, "BinarySearch", "EytzingerSearch")}× faster than the original binary search`),
      t("10 萬筆以下用無分支版，50 萬筆以上用 Eytzinger 版", "Branchless up to 100,000 items, Eytzinger from 500,000")],
    [t("持續更新，只查單一鍵", "Updates with single-key lookups"), t("雜湊表", "Hash table"), faster(d.update_heavy, "RedBlackTree", "HashTable"),
      t("不適合範圍查詢", "Unsuited to range queries")],
    [t("持續更新，且需範圍查詢", "Updates with range queries"), t("紅黑樹", "Red-black tree"), faster(d.update_range, "SortedArray", "RedBlackTree"),
      t("約 1,000 筆時，排序陣列更快", "At about 1,000 items, the sorted array is faster")],
    [t("排序一般資料", "Sorting general data"), t("快速排序", "Quicksort"), faster(g["Sort/sort"].random, "MergeSort", "QuickSort"),
      t("不要固定以首元素作為 pivot", "Do not always use the first element as the pivot")],
    [t("排序近乎有序的資料", "Sorting nearly sorted data"), t("合併排序", "Merge sort"), faster(g["Sort/sort"].nearly_sorted, "QuickSort", "MergeSort"),
      t("需要等長的暫存空間", "Needs a buffer as large as the data")],
  ];
  const heads = [t("情況", "Situation"), t("建議", "Recommended"), t("實測依據", "Measured result"), t("注意事項", "Keep in mind")];
  fillAdvice($("advice"), heads, items.map(([situation, pick, ...rest]) => [situation, strong(pick), ...rest]));
}

// ---- 主要結果與導覽 ----

// 頁首的四個主要數字。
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

// 捲動時，在導覽列標示目前閱讀的章節。
function trackSection() {
  const links = [...document.querySelectorAll("nav a")];
  const update = () => {
    const passed = links.filter((link) => document.querySelector(link.hash).getBoundingClientRect().top < innerHeight * 0.4);
    links.forEach((link) => link.toggleAttribute("aria-current", link === passed[passed.length - 1]));
  };
  addEventListener("scroll", update, { passive: true });
  update();
}

// ---- 簡報模式 ----

// 每頁對應一個章節；name 只在章節拆成多頁時使用，對應 page.html 的 data-slide。
const SLIDES = [
  { section: "top", title: ["研究問題與主要結果", "Research questions and main results"] },
  { section: "growth", title: ["成長曲線", "Growth curves"] },
  { section: "layout", title: ["節點位置的影響", "Node placement"] },
  { section: "sorting", title: ["排序比較", "Sorting"] },
  { section: "resources", name: "energy", title: ["CPU 能量", "CPU energy"] },
  { section: "resources", name: "memory", title: ["記憶體用量", "Memory use"] },
  { section: "selector", title: ["自動選擇", "Automatic selection"] },
  { section: "binary", name: "lookup", title: ["二分搜尋：查詢時間", "Binary search: lookup time"] },
  { section: "binary", name: "walk", title: ["二分搜尋：搜尋過程", "Binary search: how it works"] },
  { section: "binary", name: "pipeline", title: ["二分搜尋：管線損失", "Binary search: pipeline losses"] },
  { section: "dynamic", title: ["動態工作負載", "Dynamic workloads"] },
  { section: "edge", title: ["與邊緣運算節能的關聯", "Relevance to edge computing"] },
  { section: "conclusion", title: ["結論與選用建議", "Conclusions and recommendations"] },
  { section: "notes", title: ["量測說明", "About the measurements"] },
];
const present = { on: false, index: 0 };
const PRESENT_WIDTH = 1080;  // 版面寬度下限；放大倍率不會使內容比這更窄

// 目前頁面的數據表；沒有時為 undefined。
const slideTable = () => [...$(SLIDES[present.index].section).querySelectorAll("details")].find((node) => !node.closest(".off"));

// 選出放得下的最大倍率。
function fitSlide() {
  if (!present.on) return;
  const page = $(SLIDES[present.index].section);
  const content = page.querySelector(".wrap");
  let zoom = Math.max(0.5, Math.min(2.4, page.clientWidth / PRESENT_WIDTH));
  content.style.zoom = zoom;
  while (zoom > 0.5 && page.scrollHeight > page.clientHeight) {
    zoom -= 0.03;
    content.style.zoom = zoom;
  }
  drawAll();
}

// 切換到第 index 頁：只顯示該頁的章節，並更新下方的頁碼與按鈕。
function showSlide(index) {
  const next = Math.min(Math.max(index, 0), SLIDES.length - 1);
  const { section, name, title } = SLIDES[next];
  if (name === "walk" && present.index !== next) walk.step = 0;  // 從頭開始講解
  stopWalk();
  present.index = next;
  $("tip").hidden = true;
  for (const id of new Set(SLIDES.map((slide) => slide.section))) $(id).classList.toggle("slide", id === section);
  for (const node of document.querySelectorAll("[data-slide]")) node.classList.toggle("off", Boolean(name) && node.dataset.slide !== name);
  $("present-title").textContent = `${next + 1} / ${SLIDES.length}　${label(title)}`;
  $("present-table-hint").hidden = !slideTable();
  $("present-back").disabled = next === 0;
  $("present-next").disabled = next === SLIDES.length - 1;
  fitSlide();
}

// 進入簡報模式，由指定的頁面開始。
function startPresenting(index) {
  present.on = true;
  document.body.classList.add("presenting");
  showSlide(index);
}

// 離開簡報模式，還原所有樣式，並捲動到剛才的章節。
function stopPresenting() {
  if (!present.on) return;
  const { section } = SLIDES[present.index];
  present.on = false;
  stopWalk();
  document.body.classList.remove("presenting");
  document.querySelectorAll(".slide").forEach((node) => node.classList.remove("slide"));
  document.querySelectorAll("[data-slide]").forEach((node) => node.classList.remove("off"));
  document.querySelectorAll(".wrap").forEach((node) => { node.style.zoom = ""; });
  $("tip").hidden = true;
  if (document.fullscreenElement) document.exitFullscreen();
  drawAll();
  $(section).scrollIntoView({ behavior: "instant" });
}

// 左右鍵一律換頁，即使焦點在滑桿或選單上；控制項改用上下鍵調整。
function presentKey(event) {
  if (!present.on || event.ctrlKey || event.altKey || event.metaKey) return;
  const target = { ArrowRight: present.index + 1, PageDown: present.index + 1, ArrowLeft: present.index - 1, PageUp: present.index - 1, Home: 0, End: SLIDES.length - 1 }[event.key]
    ?? (event.key === " " && !event.target.closest("button, input, select, summary") ? present.index + 1 : undefined);
  const table = event.key.toLowerCase() === "t" ? slideTable() : undefined;
  if (event.key === "Escape") stopPresenting();
  else if (table) table.open = !table.open;  // 由 toggle 事件重新縮放
  else if (target !== undefined) showSlide(target);
  else return;
  event.preventDefault();
  event.stopPropagation();
}

// 網址帶 ?handout 時，將每頁簡報依序複製成可列印的靜態頁面（tools/export_slides.py 使用）。
function buildHandout() {
  document.body.classList.add("handout");
  const sheets = element("div", { id: "sheets" });
  present.on = true;
  document.body.classList.add("presenting");
  SLIDES.forEach(({ section, name, title }, i) => {
    showSlide(i);
    if (name === "walk") { walk.step = 6; drawWalk(); }  // 紙本顯示走完的結果
    const footer = element("p", { class: "sheet-footer" }, element("span", {}, label(title)), element("span", {}, `${i + 1} / ${SLIDES.length}`));
    sheets.append(element("div", { class: "sheet" }, $(section).cloneNode(true), footer));
  });
  document.body.replaceChildren(sheets);
}

// 設定簡報的按鈕與快捷鍵，並處理網址參數 ?slide=N 與 ?handout。
function setUpPresenting() {
  $("present-start").addEventListener("click", () => {
    const reading = readingSection();
    startPresenting(reading ? SLIDES.findIndex((slide) => slide.section === reading.id) : 0);
    document.activeElement.blur();
    document.documentElement.requestFullscreen?.().catch(() => { /* 不允許全螢幕時仍可在視窗中簡報 */ });
  });
  $("present-back").addEventListener("click", () => showSlide(present.index - 1));
  $("present-next").addEventListener("click", () => showSlide(present.index + 1));
  $("present-exit").addEventListener("click", stopPresenting);
  document.addEventListener("keydown", presentKey, true);
  document.addEventListener("fullscreenchange", () => { if (!document.fullscreenElement) stopPresenting(); });
  // 改變條件可能使內容變高，放不下時重新縮放
  for (const type of ["input", "change", "click"]) {
    document.querySelector("main").addEventListener(type, () => {
      const page = $(SLIDES[present.index].section);
      if (present.on && page.scrollHeight > page.clientHeight) fitSlide();
    });
  }
  document.querySelector("main").addEventListener("toggle", fitSlide, true);
  const query = new URLSearchParams(location.search);
  if (query.has("handout")) { buildHandout(); return; }
  const slide = Number(query.get("slide"));
  if (slide >= 1) startPresenting(slide - 1);
}

// ---- 語言切換 ----

// 以目前的語言填入下拉選單。
function fillSelect(select, options, value) {
  select.replaceChildren(...Object.entries(labels(options)).map(([key, text]) => element("option", { value: key }, text)));
  select.value = value;
}

// 重畫所有圖表；視窗寬度改變時也會呼叫。
function drawAll() {
  drawGrowth();
  drawLayout();
  drawSorting();
  drawResources();
  drawSelector();
  drawBinary();
  drawWalk();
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
  drawEdge();
  drawConclusion();
  fillSelect($("growth-operation"), GROWTH_OPERATIONS, growth.operation);
  fillSelect($("resource-operation"), GROWTH_OPERATIONS, resource.operation);
  fillSelect($("dynamic-workload"), WORKLOADS, dynamic.workload);
  segments($("growth-distribution"), labels(DISTRIBUTION_BUTTONS), growth.distribution, (v) => { growth.distribution = v; drawGrowth(); });
  segments($("growth-scale"), { linear: t("線性", "Linear"), log: t("對數", "Log") }, growth.scale, (v) => { growth.scale = v; drawGrowth(); });
  segments($("sorting-distribution"), labels(DISTRIBUTION_BUTTONS), sorting.distribution, (v) => { sorting.distribution = v; drawSorting(); });
  segments($("resource-distribution"), labels(DISTRIBUTION_BUTTONS), resource.distribution, (v) => { resource.distribution = v; drawResources(); });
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

// 目前正在閱讀的章節；在頁首時為 undefined。
const readingSection = () => [...document.querySelectorAll("section")]
  .filter((s) => s.getBoundingClientRect().top < innerHeight * 0.4).pop();

// 切換語言並記住選擇。
function switchLanguage(next) {
  if (next === language) return;
  // 兩種語言的段落高度不同，切換後讓正在看的章節留在原位
  const reading = readingSection();
  const before = reading?.getBoundingClientRect().top;
  language = next;
  try { localStorage.setItem("language", next); } catch { /* 不影響切換 */ }
  render();
  if (present.on) { showSlide(present.index); return; }
  if (reading) scrollBy({ top: reading.getBoundingClientRect().top - before, behavior: "instant" });
}

// ---- 啟動 ----

// 程式的起點：決定語言、產生內容、綁定控制項。
function start() {
  language = preferredLanguage();
  render();
  for (const button of document.querySelectorAll("[data-language]")) {
    button.addEventListener("click", () => switchLanguage(button.dataset.language));
  }
  $("growth-operation").addEventListener("change", (event) => { growth.operation = event.target.value; drawGrowth(); });
  $("resource-operation").addEventListener("change", (event) => { resource.operation = event.target.value; drawResources(); });
  $("walk-target").addEventListener("input", (event) => { walk.target = Number(event.target.value); drawWalk(); });
  $("walk-back").addEventListener("click", () => moveWalk(walk.step - 1));
  $("walk-next").addEventListener("click", () => moveWalk(walk.step + 1));
  $("walk-play").addEventListener("click", playWalk);
  $("dynamic-workload").addEventListener("change", (event) => { dynamic.workload = event.target.value; drawDynamic(); });
  $("dynamic-baseline").addEventListener("change", (event) => { dynamic.baseline = event.target.checked; drawDynamic(); });
  trackSection();
  setUpPresenting();
  // 只有寬度改變才需要重畫；手機捲動時網址列收合只會改變高度。
  let lastWidth = innerWidth;
  addEventListener("resize", () => {
    if ($("sheets")) return;
    if (present.on) { lastWidth = innerWidth; fitSlide(); return; }
    if (innerWidth !== lastWidth) { lastWidth = innerWidth; drawAll(); }
  });
}

start();
