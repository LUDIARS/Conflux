// Normalization for parity outputs: makes two runs comparable by replacing values that are
// generated per run (uuid ids, current timestamps, hashes over ids, ports) with stable
// placeholders. One Normalizer instance is shared across exchanges, Cc requests and state of a
// run, so a placeholder means the same record everywhere.

// Optional lowercase prefix ("tide_"); no \b at the start so URL-encoded ids ("%3Avariant_...") match too.
const UUID = /(?:(?<![a-z])([a-z][a-z0-9]*)_)?(?<![0-9a-f-])([0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12})(?![0-9a-f])/g;
const ISO_TS = /\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d+)?Z/g;
const HEX64 = /\b[0-9a-f]{64}\b/g;

/**
 * Keys whose arrays the TS service sorts by generated id (adoption-evidence.ts / auto-decision.ts
 * / auto-evaluate.ts sort rating, artifact and playtest ids). With random uuids that order is
 * random, so these arrays are compared as sets (sorted after normalization).
 */
const ID_SORTED_KEYS = new Set(['ratingIds', 'artifactIds', 'playtestIds']);

export class Normalizer {
  /**
   * @param {{ from: number, to: number }} window epoch-ms range of the run; only timestamps
   *   inside it are "now" values. Fixed timestamps sent by the scenario stay as they are.
   * @param {Array<[string, string]>} replacements literal strings (host:port) to replace first.
   */
  constructor(window, replacements = []) {
    this.window = window;
    this.replacements = [...replacements].sort((a, b) => b[0].length - a[0].length);
    this.ids = new Map(); // uuid -> placeholder
    this.counters = new Map(); // prefix -> n
    this.hashes = new Map();
  }

  inWindow(ms) {
    return Number.isFinite(ms) && ms >= this.window.from && ms <= this.window.to;
  }

  idFor(prefix, uuid) {
    let placeholder = this.ids.get(uuid);
    if (!placeholder) {
      const key = prefix ?? 'uuid';
      const n = (this.counters.get(key) ?? 0) + 1;
      this.counters.set(key, n);
      placeholder = `${key}_#${n}`;
      this.ids.set(uuid, placeholder);
    }
    return placeholder;
  }

  string(text) {
    let s = text;
    for (const [from, to] of this.replacements) s = s.split(from).join(to);
    s = s.replace(UUID, (_m, prefix, uuid) => this.idFor(prefix, uuid));
    s = s.replace(ISO_TS, (m) => (this.inWindow(Date.parse(m)) ? '<ts>' : m));
    s = s.replace(HEX64, (m) => {
      let placeholder = this.hashes.get(m);
      if (!placeholder) {
        placeholder = `<hex64#${this.hashes.size + 1}>`;
        this.hashes.set(m, placeholder);
      }
      return placeholder;
    });
    return s;
  }

  value(v, key) {
    if (typeof v === 'string') return this.string(v);
    if (typeof v === 'number') return Number.isInteger(v) && v > 1e12 && this.inWindow(v) ? '<epoch-ms>' : v;
    if (Array.isArray(v)) {
      const out = v.map((x) => this.value(x));
      if (key !== undefined && ID_SORTED_KEYS.has(key) && out.every((x) => typeof x === 'string')) {
        out.sort((a, b) => a.localeCompare(b, 'en', { numeric: true }));
      }
      return out;
    }
    if (v && typeof v === 'object') {
      const out = {};
      for (const [k, x] of Object.entries(v)) out[this.string(k)] = this.value(x, k);
      return out;
    }
    return v;
  }
}

/**
 * Splits the Cc log into ordered requests and management-feed events. Management events are
 * sent by a 10 s background timer, so their position relative to other Cc calls (and to each
 * other across delivery passes) is timing-dependent; they are compared as a sorted set.
 */
export function splitCcRequests(entries, managementPath) {
  const requests = [];
  const managementEvents = [];
  for (const { seq: _seq, ...entry } of entries) {
    if (entry.method === 'POST' && entry.path === managementPath) managementEvents.push(entry);
    else requests.push(entry);
  }
  return { requests, managementEvents };
}

/** Normalizes one run's raw outputs, in a fixed order so placeholder numbering is stable. */
export function normalizeRun({ exchanges, ccRequests, state, window, replacements, managementPath }) {
  const n = new Normalizer(window, replacements);
  const normExchanges = exchanges.map((e) => n.value(e));
  const split = splitCcRequests(ccRequests, managementPath);
  const normRequests = split.requests.map((e) => n.value(e));
  const normEvents = split.managementEvents
    .map((e) => n.value(e))
    .sort((a, b) => JSON.stringify(a).localeCompare(JSON.stringify(b)));
  const normState = state === undefined ? null : n.value(state);
  return {
    exchanges: normExchanges,
    ccRequests: { requests: normRequests, managementEvents: normEvents },
    state: normState,
  };
}
