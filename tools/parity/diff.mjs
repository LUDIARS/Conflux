#!/usr/bin/env node
// Compares two parity runs' normalized outputs.
//
//   node tools/parity/diff.mjs <labelA> <labelB> [--max-lines N]
//
// Prints a per-exchange diff (status, content-type, location, body: JSON structurally,
// HTML/text as a line diff), then Cc request and final state diffs. Exit 1 on any difference.
import { existsSync, readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const args = process.argv.slice(2);
const maxIdx = args.indexOf('--max-lines');
const MAX_LINES = maxIdx >= 0 ? Number(args[maxIdx + 1]) : 60;
const labels = args.filter((a, i) => !a.startsWith('--') && (maxIdx < 0 || i !== maxIdx + 1));
if (labels.length !== 2) {
  process.stderr.write('usage: node tools/parity/diff.mjs <labelA> <labelB> [--max-lines N]\n');
  process.exit(2);
}
const [A, B] = labels;

function load(label, file) {
  const path = join(HERE, 'out', label, 'normalized', file);
  if (!existsSync(path)) {
    process.stderr.write(`missing ${path} (run tools/parity/run.mjs ${label} -- ... first)\n`);
    process.exit(2);
  }
  return JSON.parse(readFileSync(path, 'utf8'));
}

const show = (v) => {
  if (v === undefined) return '(absent)';
  const text = JSON.stringify(v);
  return text.length > 300 ? `${text.slice(0, 300)}... (${text.length} chars)` : text;
};

/** Structural JSON diff: list of "path: a -> b" lines. */
function jsonDiff(a, b, path = '$', out = []) {
  if (Object.is(a, b)) return out;
  const ta = Array.isArray(a) ? 'array' : a === null ? 'null' : typeof a;
  const tb = Array.isArray(b) ? 'array' : b === null ? 'null' : typeof b;
  if (ta !== tb || (ta !== 'object' && ta !== 'array')) {
    out.push(`${path}: ${show(a)} -> ${show(b)}`);
    return out;
  }
  if (ta === 'array') {
    if (a.length !== b.length) out.push(`${path}: length ${a.length} -> ${b.length}`);
    for (let i = 0; i < Math.max(a.length, b.length); i++) {
      if (i >= a.length) out.push(`${path}[${i}]: (absent) -> ${show(b[i])}`);
      else if (i >= b.length) out.push(`${path}[${i}]: ${show(a[i])} -> (absent)`);
      else jsonDiff(a[i], b[i], `${path}[${i}]`, out);
    }
    return out;
  }
  const keysA = Object.keys(a);
  const keysB = Object.keys(b);
  for (const k of new Set([...keysA, ...keysB])) {
    const p = /^[A-Za-z_$][\w$]*$/.test(k) ? `${path}.${k}` : `${path}[${JSON.stringify(k)}]`;
    if (!(k in b)) out.push(`${p}: ${show(a[k])} -> (absent)`);
    else if (!(k in a)) out.push(`${p}: (absent) -> ${show(b[k])}`);
    else jsonDiff(a[k], b[k], p, out);
  }
  // Key order is part of the serialized body; report it when the sets match but order differs.
  if (keysA.length === keysB.length && keysA.every((k) => k in b) && keysA.join('\u0000') !== keysB.join('\u0000')) {
    out.push(`${path}: key order ${JSON.stringify(keysA)} -> ${JSON.stringify(keysB)}`);
  }
  return out;
}

/** HTML is mostly one long line; break after each tag so the diff is readable. */
function toLines(text) {
  return String(text).replace(/>/g, '>\n').split('\n');
}

/** Unified-ish line diff (LCS on the differing middle; falls back to block replace if huge). */
function lineDiff(a, b) {
  const x = toLines(a);
  const y = toLines(b);
  let pre = 0;
  while (pre < x.length && pre < y.length && x[pre] === y[pre]) pre++;
  let suf = 0;
  while (suf < x.length - pre && suf < y.length - pre && x[x.length - 1 - suf] === y[y.length - 1 - suf]) suf++;
  const xm = x.slice(pre, x.length - suf);
  const ym = y.slice(pre, y.length - suf);
  const out = [`@@ line ${pre + 1} (-${xm.length} +${ym.length}) @@`];
  for (let i = Math.max(0, pre - 2); i < pre; i++) out.push(`  ${x[i]}`);
  if (xm.length * ym.length > 4_000_000) {
    for (const l of xm) out.push(`- ${l}`);
    for (const l of ym) out.push(`+ ${l}`);
  } else {
    const n = xm.length;
    const m = ym.length;
    const dp = Array.from({ length: n + 1 }, () => new Uint32Array(m + 1));
    for (let i = n - 1; i >= 0; i--) for (let j = m - 1; j >= 0; j--) dp[i][j] = xm[i] === ym[j] ? dp[i + 1][j + 1] + 1 : Math.max(dp[i + 1][j], dp[i][j + 1]);
    let i = 0;
    let j = 0;
    while (i < n || j < m) {
      if (i < n && j < m && xm[i] === ym[j]) { out.push(`  ${xm[i]}`); i++; j++; }
      else if (j < m && (i >= n || dp[i][j + 1] > dp[i + 1][j])) { out.push(`+ ${ym[j]}`); j++; }
      else { out.push(`- ${xm[i]}`); i++; }
    }
  }
  for (let i = x.length - suf; i < Math.min(x.length, x.length - suf + 2); i++) out.push(`  ${x[i]}`);
  return out;
}

function clip(lines) {
  return lines.length > MAX_LINES ? [...lines.slice(0, MAX_LINES), `... (${lines.length - MAX_LINES} more lines)`] : lines;
}

function bodyDiff(a, b) {
  if (typeof a === 'string' && typeof b === 'string') return a === b ? [] : lineDiff(a, b);
  return jsonDiff(a, b);
}


let differences = 0;
const print = (s = '') => process.stdout.write(`${s}\n`);

// ---------------------------------------------------------------- run settings
const metaOf = (label) => {
  const path = join(HERE, 'out', label, 'meta.json');
  return existsSync(path) ? JSON.parse(readFileSync(path, 'utf8')) : {};
};
if (Boolean(metaOf(A).withUi) !== Boolean(metaOf(B).withUi)) {
  print(`warning: ${A} withUi=${Boolean(metaOf(A).withUi)} but ${B} withUi=${Boolean(metaOf(B).withUi)}; the scenarios differ`);
}

// ---------------------------------------------------------------- exchanges
const exA = load(A, 'exchanges.json');
const exB = load(B, 'exchanges.json');
print(`== exchanges: ${A} (${exA.length}) vs ${B} (${exB.length})`);
for (let k = 0; k < Math.max(exA.length, exB.length); k++) {
  const ea = exA[k];
  const eb = exB[k];
  if (!ea || !eb) {
    differences++;
    print(`#${k + 1} ${(ea ?? eb).name}: only in ${ea ? A : B}`);
    continue;
  }
  const problems = [];
  if (ea.name !== eb.name) problems.push(`scenario step differs: ${show(ea.name)} vs ${show(eb.name)}`);
  const req = jsonDiff(ea.request, eb.request, 'request');
  if (req.length) problems.push(...req);
  if (ea.response.status !== eb.response.status) problems.push(`status: ${ea.response.status} -> ${eb.response.status}`);
  if (ea.response.contentType !== eb.response.contentType) problems.push(`content-type: ${show(ea.response.contentType)} -> ${show(eb.response.contentType)}`);
  if (ea.response.location !== eb.response.location) problems.push(`location: ${show(ea.response.location)} -> ${show(eb.response.location)}`);
  const body = bodyDiff(ea.response.body, eb.response.body);
  if (body.length) problems.push('body:', ...body.map((l) => `  ${l}`));
  if (problems.length) {
    differences++;
    print(`\n#${ea.i} ${ea.name}  [${ea.request.method} ${ea.request.path}]`);
    for (const l of clip(problems)) print(`  ${l}`);
  }
}

// ---------------------------------------------------------------- Cc requests
const ccA = load(A, 'cc-requests.json');
const ccB = load(B, 'cc-requests.json');
print(`\n== Cc requests: ${A} (${ccA.requests.length} + ${ccA.managementEvents.length} management) vs ${B} (${ccB.requests.length} + ${ccB.managementEvents.length} management)`);
for (const part of ['requests', 'managementEvents']) {
  const xa = ccA[part];
  const xb = ccB[part];
  for (let k = 0; k < Math.max(xa.length, xb.length); k++) {
    const d = jsonDiff(xa[k], xb[k], `${part}[${k}]`);
    if (d.length) {
      differences++;
      const ref = xa[k] ?? xb[k];
      print(`\n${part}[${k}] ${ref.method} ${ref.path}`);
      for (const l of clip(d)) print(`  ${l}`);
    }
  }
}

// ---------------------------------------------------------------- final state
const stA = load(A, 'state.json');
const stB = load(B, 'state.json');
const stateDiff = jsonDiff(stA, stB, 'state');
print(`\n== final state (conflux-state.json): ${stateDiff.length} difference(s)`);
if (stateDiff.length) {
  differences += stateDiff.length;
  for (const l of clip(stateDiff)) print(`  ${l}`);
}

print(`\n${differences === 0 ? 'OK: no differences' : `DIFFERENT: ${differences} difference(s)`}`);
process.exit(differences === 0 ? 0 : 1);
