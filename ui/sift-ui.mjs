import {
  BoxRenderable,
  InputRenderable,
  InputRenderableEvents,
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

const SAMPLE_TEXT = [
  "cat dog fox",
  "hello world 123",
  "abc123def",
  "FOO foo Bar",
  "user_name_42",
  "error: file missing",
  "color colour",
  "aaaab",
].join("\n");

function runSift(args, inputText) {
  if (!existsSync(siftExe)) {
    return {
      ok: false,
      stdout: "",
      stderr: `sift executable not found at ${siftExe}\nRun .\\build.bat first.`,
      status: 2,
      error: null,
    };
  }
  const res = spawnSync(siftExe, args, {
    cwd: root,
    encoding: "utf8",
    input: inputText ?? undefined,
  });
  return {
    ok: res.status === 0,
    stdout: res.stdout || "",
    stderr: res.stderr || "",
    status: res.status ?? 1,
    error: res.error || null,
  };
}

function explainPattern(pattern) {
  if (pattern === "") {
    return "Type a regex and I'll explain it in plain English for the audience.\n\nExample: (cat|dog)+ means \"one or more of (cat OR dog)\".";
  }

  const parts = splitTopLevel(pattern, "|");
  if (parts.length > 1) {
    const options = parts.map((p) => describeSequence(p));
    return "Match EITHER: " + options.join("  OR  ") + ".";
  }
  return "Match: " + describeSequence(pattern) + ".";
}

function splitTopLevel(str, delim) {
  const out = [];
  let cur = "";
  let depth = 0;
  let inClass = false;
  let esc = false;
  for (let i = 0; i < str.length; i++) {
    const ch = str[i];
    if (esc) {
      cur += ch;
      esc = false;
      continue;
    }
    if (ch === "\\") {
      cur += ch;
      esc = true;
      continue;
    }
    if (inClass) {
      cur += ch;
      if (ch === "]") inClass = false;
      continue;
    }
    if (ch === "[") {
      inClass = true;
      cur += ch;
      continue;
    }
    if (ch === "(") depth++;
    if (ch === ")") depth = Math.max(0, depth - 1);
    if (ch === delim && depth === 0) {
      out.push(cur);
      cur = "";
    } else {
      cur += ch;
    }
  }
  out.push(cur);
  return out;
}

function describeSequence(pattern) {
  const tokens = readTokens(pattern);
  if (tokens.length === 0) return "an empty pattern (matches an empty position)";

  const pieces = [];
  for (let i = 0; i < tokens.length; i++) {
    const t = tokens[i];
    const next = tokens[i + 1];
    if (next && isQuant(next)) {
      pieces.push(applyQuant(describeAtom(t), next));
      i++;
    } else {
      pieces.push(describeAtom(t));
    }
  }

  const compact = compactLiterals(pieces);
  if (compact.length === 1) return compact[0];
  if (compact.length === 2) return compact[0] + ", then " + compact[1];
  return compact.join(", then ");
}

function compactLiterals(pieces) {
  const out = [];
  let literalRun = "";
  const flush = () => {
    if (literalRun.length > 0) {
      out.push(`the text "${literalRun}"`);
      literalRun = "";
    }
  };
  for (const p of pieces) {
    const m = p.match(/^the character "(.+)"$/);
    if (m && m[1].length === 1) {
      literalRun += m[1];
    } else {
      flush();
      out.push(p);
    }
  }
  flush();
  return out;
}

function isQuant(t) {
  return t === "*" || t === "+" || t === "?";
}

function applyQuant(base, q) {
  if (q === "*") return "zero or more of " + base;
  if (q === "+") return "one or more of " + base;
  if (q === "?") return "an optional " + base + " (may appear or not)";
  return base;
}

function readTokens(pattern) {
  const tokens = [];
  let i = 0;
  while (i < pattern.length) {
    const ch = pattern[i];

    if (ch === "\\") {
      tokens.push(pattern.slice(i, Math.min(i + 2, pattern.length)));
      i += 2;
      continue;
    }

    if (ch === "[") {
      let j = i + 1;
      if (j < pattern.length && pattern[j] === "^") j++;
      if (j < pattern.length && pattern[j] === "]") j++; // literal ] at start
      while (j < pattern.length && pattern[j] !== "]") j++;
      tokens.push(pattern.slice(i, Math.min(j + 1, pattern.length)));
      i = Math.min(j + 1, pattern.length);
      continue;
    }

    if (ch === "(") {
      let depth = 0;
      let j = i;
      let inClass = false;
      let esc = false;
      for (; j < pattern.length; j++) {
        const c = pattern[j];
        if (esc) {
          esc = false;
          continue;
        }
        if (c === "\\") {
          esc = true;
          continue;
        }
        if (inClass) {
          if (c === "]") inClass = false;
          continue;
        }
        if (c === "[") {
          inClass = true;
          continue;
        }
        if (c === "(") depth++;
        if (c === ")") {
          depth--;
          if (depth === 0) {
            j++;
            break;
          }
        }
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

function describeAtom(token) {
  if (token === ".") return "any single character";
  if (token === "^") return "the start of a line";
  if (token === "$") return "the end of a line";
  if (token === "(" || token === ")") return `a literal "${token}"`;

  if (token.startsWith("(") && token.endsWith(")")) {
    const inner = token.slice(1, -1);
    const alts = splitTopLevel(inner, "|");
    if (alts.length > 1) {
      return "a group containing (" + alts.map((p) => describeSequence(p)).join(" OR ") + ")";
    }
    return "a group (" + describeSequence(inner) + ")";
  }

  if (token.startsWith("[") && token.endsWith("]")) return describeClass(token);
  if (token.startsWith("\\")) return describeEscape(token);
  if (/^[A-Za-z0-9 ]$/.test(token)) return `the character "${token}"`;
  return `the character "${token}"`;
}

function describeClass(token) {
  const inner = token.slice(1, -1);
  const neg = inner.startsWith("^");
  const body = neg ? inner.slice(1) : inner;
  const parts = [];

  for (let i = 0; i < body.length; i++) {
    if (body[i] === "\\" && i + 1 < body.length) {
      parts.push(describeEscape(body.slice(i, i + 2)));
      i++;
      continue;
    }
    if (i + 2 < body.length && body[i + 1] === "-" && body[i + 2] !== undefined) {
      parts.push(`"${body[i]}" to "${body[i + 2]}"`);
      i += 2;
      continue;
    }
    parts.push(`"${body[i]}"`);
  }

  const label = parts.length > 0 ? parts.join(", ") : "nothing";
  return (neg ? "any character EXCEPT " : "any one of: ") + label;
}

function describeEscape(token) {
  const c = token[1];
  const map = {
    d: "a digit (0-9)",
    D: "a non-digit",
    w: "a word character (letter, digit, or underscore)",
    W: "a non-word character",
    s: "a whitespace character (space/tab/newline)",
    S: "a non-whitespace character",
    n: "a newline",
    t: "a tab",
    ".": 'a literal dot "."',
    "\\": "a literal backslash",
    "(": 'a literal "("',
    ")": 'a literal ")"',
    "[": 'a literal "["',
    "]": 'a literal "]"',
    "*": 'a literal "*"',
    "+": 'a literal "+"',
    "?": 'a literal "?"',
    "|": 'a literal "|"',
    "^": 'a literal "^"',
    "$": 'a literal "$"',
  };
  return map[c] || `the character "${c ?? "\\"}"`;
}

function parseRegex(pattern) {
  if (pattern === "") {
    return {
      title: "Parsed AST (structure)",
      body: "Type a regex pattern above.\nThe AST (internal parse tree) will appear here.",
      status: "Ready",
      valid: null,
    };
  }

  const res = runSift(["--ast", pattern]);
  if (res.error) {
    return {
      title: "Parsed AST (error)",
      body: String(res.error.message || res.error),
      status: "Error",
      valid: false,
    };
  }
  if (res.status === 0) {
    return {
      title: "Parsed AST (structure built by sift parser)",
      body: res.stdout.trimEnd() || "(empty output)",
      status: "Valid pattern",
      valid: true,
    };
  }

  const msg = (res.stderr || res.stdout || "Invalid pattern").trimEnd();
  return {
    title: "Parsed AST (parse error)",
    body: msg,
    status: "Invalid pattern",
    valid: false,
  };
}

function livePreview(pattern) {
  if (pattern === "") {
    return "Sample text: " + SAMPLE_TEXT.replace(/\n/g, " | ") + "\n\nType a valid pattern to see what it matches here.";
  }

  const ast = runSift(["--ast", pattern]);
  if (ast.status !== 0) {
    return "Fix the pattern to see live matches.";
  }

  const res = runSift(["-o", pattern], SAMPLE_TEXT);
  if (res.error) return String(res.error.message || res.error);
  if (res.status === 1) return "No matches in the sample text.";
  if (res.status !== 0) return (res.stderr || "Error running match preview").trimEnd();

  const lines = res.stdout.replace(/\r/g, "").split("\n").filter((l) => l.length > 0);
  const uniq = [...new Set(lines)].slice(0, 10);
  return "Matches found: " + uniq.map((m) => `"${m}"`).join(", ");
}

const renderer = await createCliRenderer({ exitOnCtrlC: true });

const container = new BoxRenderable(renderer, {
  width: "100%",
  height: "100%",
  flexDirection: "column",
  padding: 1,
  gap: 1,
});

const header = new BoxRenderable(renderer, {
  width: "100%",
  flexDirection: "column",
  borderStyle: "rounded",
  paddingLeft: 1,
  paddingRight: 1,
});

const title = new TextRenderable(renderer, {
  content: "sift  •  Interactive Regex Parser  (OpenTUI)",
  fg: "#67e8f9",
});

const subtitle = new TextRenderable(renderer, {
  content: "Type a regex pattern. sift parses it live, explains it in English, and shows the AST it builds.",
  fg: "#c4b5fd",
});

const inputRow = new BoxRenderable(renderer, {
  width: "100%",
  height: 3,
  borderStyle: "rounded",
  title: "Regex pattern (type here)",
  paddingLeft: 1,
  paddingRight: 1,
});

const input = new InputRenderable(renderer, {
  id: "regex-input",
  width: "100%",
  placeholder: "Try: (cat|dog)+    ^hello    [A-Z][a-z]+    [0-9]+    colou?r",
  focusedBackgroundColor: "#1e293b",
  backgroundColor: "#0f172a",
  textColor: "#f8fafc",
  cursorColor: "#22d3ee",
});

const statusRow = new BoxRenderable(renderer, {
  width: "100%",
  flexDirection: "row",
  gap: 2,
});

const statusText = new TextRenderable(renderer, {
  content: "Status: Ready",
  fg: "#86efac",
});

const patternEcho = new TextRenderable(renderer, {
  content: "Pattern: (none)",
  fg: "#93c5fd",
});

const middleRow = new BoxRenderable(renderer, {
  width: "100%",
  flexGrow: 1,
  flexDirection: "row",
  gap: 1,
});

const meaningBox = new BoxRenderable(renderer, {
  width: "52%",
  flexGrow: 1,
  borderStyle: "rounded",
  title: "What this regex means (plain English)",
  padding: 1,
});

const meaningText = new TextRenderable(renderer, {
  content: "Type a regex and I'll explain it in plain English for the audience.\n\nExample: (cat|dog)+ means \"one or more of (cat OR dog)\".",
  fg: "#fde68a",
});

const astBox = new BoxRenderable(renderer, {
  width: "48%",
  flexGrow: 1,
  borderStyle: "rounded",
  title: "Parsed AST (structure)",
  padding: 1,
});

const astText = new TextRenderable(renderer, {
  content: "Type a regex pattern above.\nThe AST (internal parse tree) will appear here.",
  fg: "#d1fae5",
});

const previewBox = new BoxRenderable(renderer, {
  width: "100%",
  height: 5,
  borderStyle: "rounded",
  title: "Live match preview (sample text)",
  paddingLeft: 1,
  paddingRight: 1,
});

const previewText = new TextRenderable(renderer, {
  content: "Sample text: " + SAMPLE_TEXT.replace(/\n/g, " | ") + "\n\nType a valid pattern to see what it matches here.",
  fg: "#bfdbfe",
});

const hint = new TextRenderable(renderer, {
  content: "Try: (cat|dog)+   ^[A-Z][a-z]+   [0-9]+   \\w+   colou?r   foo\\.bar$     |     Esc/Ctrl+C to exit",
  fg: "#94a3b8",
});

function update(pattern) {
  const parsed = parseRegex(pattern);
  const meaning = explainPattern(pattern);
  const preview = livePreview(pattern);

  statusText.content = `Status: ${parsed.status}${parsed.valid === true ? " ✓" : parsed.valid === false ? " ✗" : ""}`;
  statusText.fg = parsed.valid === false ? "#fca5a5" : "#86efac";
  patternEcho.content = pattern ? `Pattern: /${pattern}/` : "Pattern: (none)";

  meaningBox.title = "What this regex means (plain English)";
  if (parsed.valid === false) {
    meaningText.content = meaning + "\n\n(This pattern has a syntax error — see the AST panel for parser details.)";
    meaningText.fg = "#fda4af";
  } else {
    meaningText.content = meaning;
    meaningText.fg = "#fde68a";
  }

  astBox.title = parsed.title;
  astText.content = parsed.body;
  astText.fg = parsed.valid === false ? "#fca5a5" : "#d1fae5";

  previewText.content = preview;
  previewText.fg = parsed.valid === false ? "#94a3b8" : "#bfdbfe";

  renderer.requestRender?.();
}

input.on(InputRenderableEvents.INPUT, (value) => update(value));
input.on(InputRenderableEvents.CHANGE, (value) => update(value));
input.on(InputRenderableEvents.ENTER, (value) => update(value));

renderer.keyInput.on("keypress", (key) => {
  if (key.name === "escape" || (key.ctrl && key.name === "c")) {
    renderer.destroy();
    process.exit(0);
  }
});

header.add(title);
header.add(subtitle);
inputRow.add(input);
statusRow.add(statusText);
statusRow.add(patternEcho);
meaningBox.add(meaningText);
astBox.add(astText);
middleRow.add(meaningBox);
middleRow.add(astBox);
previewBox.add(previewText);

container.add(header);
container.add(inputRow);
container.add(statusRow);
container.add(middleRow);
container.add(previewBox);
container.add(hint);
renderer.root.add(container);

update("");
input.focus();
renderer.requestRender?.();
