import {
  BoxRenderable,
  InputRenderable,
  InputRenderableEvents,
  SelectRenderable,
  SelectRenderableEvents,
  TextRenderable,
  createCliRenderer,
} from "@opentui/core";
import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(__dirname, "..");
const siftExe = path.join(root, process.platform === "win32" ? "sift.exe" : "sift");

const PRESETS = [
  { label: "Cat or dog (alternation)", pattern: "(cat|dog)+", sample: "cat dog catdog fox" },
  { label: "Word starting with capital", pattern: "^[A-Z][a-z]+", sample: "Hello world" },
  { label: "Numbers", pattern: "[0-9]+", sample: "room 42 level 7" },
  { label: "Word characters", pattern: "[A-Za-z_][A-Za-z0-9_]*", sample: "user_name_42 = value" },
  { label: "Optional letter (color/colour)", pattern: "colou?r", sample: "color colour colors" },
  { label: "Line starts with error:", pattern: "^error:", sample: "error: file missing" },
  { label: "Literal dot", pattern: "foo\\.bar", sample: "foo.bar fooXbar" },
  { label: "One or more a's then b", pattern: "a+b", sample: "b ab aaab" },
];

const DEFAULT_SAMPLE = "cat dog 123 FOO_bar color colour";

function runSift(args, inputText) {
  if (!existsSync(siftExe)) {
    return { ok: false, stdout: "", stderr: `sift executable not found at ${siftExe}\nRun .\\build.bat first.`, status: 2, error: null };
  }
  const res = spawnSync(siftExe, args, { cwd: root, encoding: "utf8", input: inputText ?? undefined });
  return { ok: res.status === 0, stdout: res.stdout || "", stderr: res.stderr || "", status: res.status ?? 1, error: res.error || null };
}

function splitTopLevel(str, delim) {
  const out = [];
  let cur = "";
  let depth = 0;
  let inClass = false;
  let esc = false;
  for (let i = 0; i < str.length; i++) {
    const ch = str[i];
    if (esc) { cur += ch; esc = false; continue; }
    if (ch === "\\") { cur += ch; esc = true; continue; }
    if (inClass) { cur += ch; if (ch === "]") inClass = false; continue; }
    if (ch === "[") { inClass = true; cur += ch; continue; }
    if (ch === "(") depth++;
    if (ch === ")") depth = Math.max(0, depth - 1);
    if (ch === delim && depth === 0) { out.push(cur); cur = ""; }
    else { cur += ch; }
  }
  out.push(cur);
  return out;
}

function readTokens(pattern) {
  const tokens = [];
  let i = 0;
  while (i < pattern.length) {
    const ch = pattern[i];
    if (ch === "\\") { tokens.push(pattern.slice(i, Math.min(i + 2, pattern.length))); i += 2; continue; }
    if (ch === "[") {
      let j = i + 1;
      if (j < pattern.length && pattern[j] === "^") j++;
      if (j < pattern.length && pattern[j] === "]") j++;
      while (j < pattern.length && pattern[j] !== "]") j++;
      tokens.push(pattern.slice(i, Math.min(j + 1, pattern.length)));
      i = Math.min(j + 1, pattern.length);
      continue;
    }
    if (ch === "(") {
      let depth = 0; let j = i; let inClass = false; let esc = false;
      for (; j < pattern.length; j++) {
        const c = pattern[j];
        if (esc) { esc = false; continue; }
        if (c === "\\") { esc = true; continue; }
        if (inClass) { if (c === "]") inClass = false; continue; }
        if (c === "[") { inClass = true; continue; }
        if (c === "(") depth++;
        if (c === ")") { depth--; if (depth === 0) { j++; break; } }
      }
      tokens.push(pattern.slice(i, j));
      i = j;
      continue;
    }
    tokens.push(ch);
    i++;
  }
  return tokens;
}

function isQuant(t) { return t === "*" || t === "+" || t === "?"; }

function describeAtom(token) {
  if (token === ".") return "any single character";
  if (token === "^") return "the start of the line";
  if (token === "$") return "the end of the line";
  if (token.startsWith("(") && token.endsWith(")")) {
    const inner = token.slice(1, -1);
    const alts = splitTopLevel(inner, "|");
    if (alts.length > 1) return "a group: (" + alts.map((p) => describeSequence(p)).join(" OR ") + ")";
    return "a group: (" + describeSequence(inner) + ")";
  }
  if (token.startsWith("[") && token.endsWith("]")) return describeClass(token);
  if (token.startsWith("\\")) return describeEscape(token);
  if (/^[A-Za-z0-9 _]$/.test(token)) return `the text "${token}"`;
  return `the character "${token}"`;
}

function describeClass(token) {
  const inner = token.slice(1, -1);
  const neg = inner.startsWith("^");
  const body = neg ? inner.slice(1) : inner;
  const parts = [];
  for (let i = 0; i < body.length; i++) {
    if (body[i] === "\\" && i + 1 < body.length) { parts.push(describeEscape(body.slice(i, i + 2))); i++; continue; }
    if (i + 2 < body.length && body[i + 1] === "-" && body[i + 2] !== undefined) { parts.push(`${body[i]} to ${body[i + 2]}`); i += 2; continue; }
    parts.push(`"${body[i]}"`);
  }
  const label = parts.length ? parts.join(", ") : "nothing";
  return (neg ? "any character except: " : "any one of: ") + label;
}

function describeEscape(token) {
  const c = token[1];
  const map = { d: "a digit (0-9)", D: "a non-digit", w: "a word character (letter, digit, or _)", W: "a non-word character", s: "a whitespace character", S: "a non-whitespace character", n: "a newline", t: "a tab", ".": "a literal dot", "\\": "a literal backslash", "(": "a literal (", ")": "a literal )", "[": "a literal [", "]": "a literal ]", "*": "a literal *", "+": "a literal +", "?": "a literal ?", "|": "a literal |", "^": "a literal ^", "$": "a literal $" };
  return map[c] || `the character "${c ?? "\\"}"`;
}

function applyQuant(base, q) {
  if (q === "*") return "zero or more times: " + base;
  if (q === "+") return "one or more times: " + base;
  if (q === "?") return "optional (0 or 1 time): " + base;
  return base;
}

function describeSequence(pattern) {
  const tokens = readTokens(pattern);
  if (tokens.length === 0) return "an empty pattern";
  const pieces = [];
  for (let i = 0; i < tokens.length; i++) {
    const t = tokens[i];
    const next = tokens[i + 1];
    if (next && isQuant(next)) { pieces.push(applyQuant(describeAtom(t), next)); i++; }
    else { pieces.push(describeAtom(t)); }
  }
  return pieces.join(", then ");
}

function explainPattern(pattern) {
  if (pattern === "") return "Type a regex pattern and I will explain it in plain English.";
  const parts = splitTopLevel(pattern, "|");
  if (parts.length > 1) return "This pattern matches EITHER:\n- " + parts.map((p) => describeSequence(p)).join("\n- OR ");
  return "This pattern means:\n- " + describeSequence(pattern);
}

function stepByStep(pattern) {
  if (pattern === "") return ["1. Waiting for a pattern..."];
  const tokens = readTokens(pattern);
  if (tokens.length === 0) return ["1. Empty pattern (matches an empty position)."];
  const steps = [];
  let n = 1;
  for (let i = 0; i < tokens.length; i++) {
    const t = tokens[i];
    const next = tokens[i + 1];
    const q = (next && isQuant(next)) ? next : "";
    const atom = describeAtom(t);
    if (q) {
      const qText = q === "*" ? "zero or more times" : q === "+" ? "one or more times" : "zero or one time (optional)";
      steps.push(`${n}. "${t}${q}"  -> ${atom}, repeated ${qText}.`);
      i++;
    } else if (t === "^") {
      steps.push(`${n}. "^"  -> start at the beginning of the line.`);
    } else if (t === "$") {
      steps.push(`${n}. "$"  -> must end at the end of the line.`);
    } else if (t === "|") {
      steps.push(`${n}. "|"  -> OR (match the left side or the right side).`);
    } else {
      steps.push(`${n}. "${t}"  -> ${atom}.`);
    }
    n++;
  }
  return steps;
}

function friendlyError(raw) {
  const msg = (raw || "").trim();
  const m = msg.match(/at offset\s+(\d+)/i);
  const off = m ? ` (near position ${m[1]})` : "";
  const lower = msg.toLowerCase();
  if (lower.includes("missing ')'") || lower.includes("missing )")) return `A group is not closed${off}. You wrote "(" but there is no matching ")".`;
  if (lower.includes("unclosed character class")) return `A character class is not closed${off}. You wrote "[" but there is no matching "]".`;
  if (lower.includes("quantifier") && lower.includes("no atom")) return `A repeat symbol (*, +, or ?) has nothing before it${off}. Put a character or group before it.`;
  if (lower.includes("bad escape") || lower.includes("trailing backslash")) return `The backslash escape is incomplete${off}. A "\\" must be followed by a character.`;
  if (lower.includes("empty")) return `The pattern is empty${off}.`;
  return `This pattern could not be parsed${off}. ${msg}`.trim();
}

function parseRegex(pattern) {
  if (pattern === "") return { title: "AST (parser structure)", body: "Type a regex pattern to see its AST.", status: "Ready", valid: null, rawError: "" };
  const res = runSift(["--ast", pattern]);
  if (res.error) return { title: "AST (error)", body: String(res.error.message || res.error), status: "Error", valid: false, rawError: String(res.error.message || res.error) };
  if (res.status === 0) return { title: "AST (built by sift parser)", body: res.stdout.trimEnd() || "(empty output)", status: "Valid pattern", valid: true, rawError: "" };
  const rawError = (res.stderr || res.stdout || "Invalid pattern").trimEnd();
  return { title: "AST (parse error)", body: rawError, status: "Invalid pattern", valid: false, rawError };
}

function whyItMatches(pattern, sample) {
  if (!pattern) return "Type a pattern to see why it matches (or doesn't).";
  const ast = runSift(["--ast", pattern]);
  if (ast.status !== 0) return "The pattern is invalid, so sift cannot match it yet.";
  const text = (sample ?? "").length ? sample : "";
  if (!text) return "Type some sample text to test this pattern live.";
  const res = runSift(["-o", pattern], text + "\n");
  if (res.error) return String(res.error.message || res.error);
  if (res.status !== 0) {
    const reason = noMatchReason(pattern);
    return `No match in the sample text.\nWhy: ${reason}`;
  }
  const matches = res.stdout.replace(/\r/g, "").split("\n").filter((l) => l.length > 0);
  const uniq = [...new Set(matches)].slice(0, 8);
  const reason = matchReason(pattern, uniq[0] || "");
  return `Matched: ${uniq.map((m) => `"${m}"`).join(", ")}\nWhy: ${reason}`;
}

function matchReason(pattern, match) {
  const parts = [];
  if (pattern.startsWith("^")) parts.push("it starts at the beginning of the line (^)");
  if (pattern.endsWith("$")) parts.push("it ends at the end of the line ($)");
  if (pattern.includes("|")) parts.push("one of the alternatives matched");
  if (pattern.includes("+")) parts.push("one-or-more (+) found at least one repetition");
  if (pattern.includes("*")) parts.push("zero-or-more (*) allowed repetition");
  if (pattern.includes("?")) parts.push("optional part (?) was allowed");
  if (pattern.includes("[")) parts.push("the character class matched the allowed characters");
  if (pattern.includes("\\d")) parts.push("\\d matched digits");
  if (pattern.includes("\\w")) parts.push("\\w matched word characters");
  if (pattern.includes("\\s")) parts.push("\\s matched whitespace");
  if (pattern.includes(".")) parts.push(". matched any character");
  if (parts.length === 0) parts.push(`the text follows the pattern structure "${pattern}"`);
  return `sift found "${match}" because ${parts.join(", ")}.`;
}

function noMatchReason(pattern) {
  if (pattern.startsWith("^")) return "the pattern is anchored to the start of the line (^), so the sample must begin with that pattern.";
  if (pattern.endsWith("$")) return "the pattern is anchored to the end of the line ($), so the sample must end with that pattern.";
  if (pattern.includes("\\d")) return "the pattern expects digits (\\d) but the sample text doesn't have a matching digit sequence in that position.";
  if (pattern.includes("[A-Z]")) return "the pattern expects an uppercase letter in that position.";
  return "the sample text does not contain a part that follows this pattern.";
}

const renderer = await createCliRenderer({ exitOnCtrlC: true });

const container = new BoxRenderable(renderer, { width: "100%", height: "100%", flexDirection: "column", padding: 1, gap: 1 });
const header = new BoxRenderable(renderer, { width: "100%", flexDirection: "column", borderStyle: "rounded", paddingLeft: 1, paddingRight: 1 });
const title = new TextRenderable(renderer, { content: "sift  •  Interactive Regex Parser", fg: "#e2e8f0" });
const subtitle = new TextRenderable(renderer, { content: "Type a regex live. See plain-English meaning, step-by-step breakdown, AST, and live matches.", fg: "#94a3b8" });

const patternRow = new BoxRenderable(renderer, { width: "100%", height: 3, borderStyle: "rounded", title: "Regex pattern (live input)", paddingLeft: 1, paddingRight: 1 });
const patternInput = new InputRenderable(renderer, { id: "regex-input", width: "100%", placeholder: "Type a regex pattern here... e.g. (cat|dog)+", focusedBackgroundColor: "#1e293b", backgroundColor: "#0f172a", textColor: "#f8fafc", cursorColor: "#38bdf8" });

const sampleRow = new BoxRenderable(renderer, { width: "100%", height: 3, borderStyle: "rounded", title: "Sample text to test (live input)", paddingLeft: 1, paddingRight: 1 });
const sampleInput = new InputRenderable(renderer, { id: "sample-input", width: "100%", placeholder: "Type sample text to test against...", value: DEFAULT_SAMPLE, focusedBackgroundColor: "#1e293b", backgroundColor: "#0f172a", textColor: "#f8fafc", cursorColor: "#38bdf8" });

const statusRow = new BoxRenderable(renderer, { width: "100%", flexDirection: "row", gap: 2 });
const statusText = new TextRenderable(renderer, { content: "Status: Ready", fg: "#86efac" });
const focusText = new TextRenderable(renderer, { content: "Focus: Regex pattern (Tab to switch)", fg: "#93c5fd" });

const mainRow = new BoxRenderable(renderer, { width: "100%", flexGrow: 1, flexDirection: "row", gap: 1 });

const leftCol = new BoxRenderable(renderer, { width: "58%", flexGrow: 1, flexDirection: "column", gap: 1 });
const meaningBox = new BoxRenderable(renderer, { width: "100%", flexGrow: 1, borderStyle: "rounded", title: "What this regex means (plain English)", padding: 1 });
const meaningText = new TextRenderable(renderer, { content: "", fg: "#e5e7eb" });
const whyBox = new BoxRenderable(renderer, { width: "100%", height: 7, borderStyle: "rounded", title: "Why it matches (live)", paddingLeft: 1, paddingRight: 1 });
const whyText = new TextRenderable(renderer, { content: "", fg: "#dbeafe" });

const rightCol = new BoxRenderable(renderer, { width: "42%", flexGrow: 1, flexDirection: "column", gap: 1 });
const astBox = new BoxRenderable(renderer, { width: "100%", flexGrow: 1, borderStyle: "rounded", title: "AST (parser structure)", padding: 1 });
const astText = new TextRenderable(renderer, { content: "", fg: "#d1fae5" });
const presetsBox = new BoxRenderable(renderer, { width: "100%", height: 12, borderStyle: "rounded", title: "Preset examples (↑↓ then Enter)", paddingLeft: 1, paddingRight: 1 });
const presets = new SelectRenderable(renderer, { id: "presets", width: "100%", height: 9, options: PRESETS.map((p) => ({ name: p.label, description: p.pattern, value: p })), showDescription: true, wrapSelection: true, backgroundColor: "#0f172a", focusedBackgroundColor: "#111827", selectedBackgroundColor: "#334155", textColor: "#cbd5e1", focusedTextColor: "#e2e8f0", selectedTextColor: "#f8fafc", descriptionColor: "#64748b", selectedDescriptionColor: "#93c5fd", showScrollIndicator: true });

const hint = new TextRenderable(renderer, { content: "Tab: switch fields/presets   Enter (on preset): load example   Type: live parse   Esc/Ctrl+C: exit", fg: "#94a3b8" });

const focusables = [patternInput, sampleInput, presets];
const focusNames = ["Regex pattern", "Sample text", "Preset examples"];
let focusIndex = 0;

function setFocus(idx) {
  focusIndex = (idx + focusables.length) % focusables.length;
  focusables[focusIndex].focus();
  focusText.content = `Focus: ${focusNames[focusIndex]} (Tab to switch)`;
  patternRow.borderColor = focusIndex === 0 ? "#38bdf8" : undefined;
  sampleRow.borderColor = focusIndex === 1 ? "#38bdf8" : undefined;
  presetsBox.borderColor = focusIndex === 2 ? "#38bdf8" : undefined;
  renderer.requestRender?.();
}

function loadPreset(preset) {
  if (!preset) return;
  patternInput.value = preset.pattern;
  sampleInput.value = preset.sample;
  updateAll();
  setFocus(0);
}

function updateAll() {
  const pattern = patternInput.value ?? "";
  const sample = sampleInput.value ?? "";
  const parsed = parseRegex(pattern);

  statusText.content = `Status: ${parsed.status}${parsed.valid === true ? " ✓" : parsed.valid === false ? " ✗" : ""}`;
  statusText.fg = parsed.valid === false ? "#fca5a5" : "#86efac";

  const meaning = explainPattern(pattern);
  const steps = stepByStep(pattern);
  const why = whyItMatches(pattern, sample);

  let meaningBody = meaning + "\n\nStep-by-step:\n" + steps.join("\n");
  if (parsed.valid === false) {
    meaningBody += "\n\nFriendly error:\n- " + friendlyError(parsed.rawError);
    meaningBody += "\n\nParser message:\n- " + (parsed.rawError || "Unknown parse error");
  }
  meaningText.content = meaningBody;
  meaningText.fg = parsed.valid === false ? "#fecaca" : "#e5e7eb";

  astBox.title = parsed.title;
  astText.content = parsed.body;
  astText.fg = parsed.valid === false ? "#fca5a5" : "#d1fae5";

  whyText.content = why;
  whyText.fg = parsed.valid === false ? "#cbd5e1" : "#dbeafe";

  renderer.requestRender?.();
}

patternInput.on(InputRenderableEvents.INPUT, () => updateAll());
patternInput.on(InputRenderableEvents.CHANGE, () => updateAll());
sampleInput.on(InputRenderableEvents.INPUT, () => updateAll());
sampleInput.on(InputRenderableEvents.CHANGE, () => updateAll());

presets.on(SelectRenderableEvents.ITEM_SELECTED, (_index, option) => {
  const preset = option?.value ?? PRESETS[_index];
  loadPreset(preset);
});

renderer.keyInput.on("keypress", (key) => {
  if (key.ctrl && key.name === "c") { renderer.destroy(); process.exit(0); }
  if (key.name === "escape") { renderer.destroy(); process.exit(0); }
  if (key.name === "tab") {
    setFocus(focusIndex + (key.shift ? -1 : 1));
  }
});

header.add(title);
header.add(subtitle);
patternRow.add(patternInput);
sampleRow.add(sampleInput);
statusRow.add(statusText);
statusRow.add(focusText);
meaningBox.add(meaningText);
whyBox.add(whyText);
leftCol.add(meaningBox);
leftCol.add(whyBox);
astBox.add(astText);
presetsBox.add(presets);
rightCol.add(astBox);
rightCol.add(presetsBox);
mainRow.add(leftCol);
mainRow.add(rightCol);
container.add(header);
container.add(patternRow);
container.add(sampleRow);
container.add(statusRow);
container.add(mainRow);
container.add(hint);
renderer.root.add(container);

updateAll();
setFocus(0);
