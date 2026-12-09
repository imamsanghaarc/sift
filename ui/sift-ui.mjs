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

function runSift(args) {
  if (!existsSync(siftExe)) {
    return {
      ok: false,
      stdout: "",
      stderr: `sift executable not found at ${siftExe}\nRun .\\build.bat first.`,
      status: 2,
    };
  }
  const res = spawnSync(siftExe, args, {
    cwd: root,
    encoding: "utf8",
  });
  return {
    ok: res.status === 0,
    stdout: res.stdout || "",
    stderr: res.stderr || "",
    status: res.status ?? 1,
    error: res.error,
  };
}

function parseRegex(pattern) {
  if (pattern === "") {
    return {
      title: "AST (parsed)",
      body: "Type a regex pattern above. The AST will appear here when the pattern is parsed.",
      status: "Ready",
    };
  }

  const res = runSift(["--ast", pattern]);
  if (res.error) {
    return {
      title: "AST (parse error)",
      body: String(res.error.message || res.error),
      status: "Error",
    };
  }
  if (res.status === 0) {
    return {
      title: "AST (parsed)",
      body: res.stdout.trimEnd() || "(empty output)",
      status: "Valid pattern",
    };
  }

  const msg = (res.stderr || res.stdout || "Invalid pattern").trimEnd();
  return {
    title: "AST (parse error)",
    body: msg,
    status: "Invalid pattern",
  };
}

const renderer = await createCliRenderer({ exitOnCtrlC: true });

const container = new BoxRenderable(renderer, {
  width: "100%",
  height: "100%",
  flexDirection: "column",
  padding: 1,
  gap: 1,
});

const title = new TextRenderable(renderer, {
  content: "sift UI - enter a regex to parse it (Ctrl+C to quit)",
  fg: "#7dd3fc",
});

const subtitle = new TextRenderable(renderer, {
  content: "Pattern is parsed by sift.exe (--ast). This uses the real sift parser.",
  fg: "#a3a3a3",
});

const inputRow = new BoxRenderable(renderer, {
  width: "100%",
  height: 3,
  borderStyle: "rounded",
  title: "Regex pattern",
  paddingLeft: 1,
  paddingRight: 1,
});

const input = new InputRenderable(renderer, {
  id: "regex-input",
  width: "100%",
  placeholder: "e.g. (cat|dog)+  or  ^[A-Za-z_][A-Za-z0-9_]*",
  focusedBackgroundColor: "#1f2937",
  backgroundColor: "#111827",
  textColor: "#f9fafb",
  cursorColor: "#22c55e",
});

const statusText = new TextRenderable(renderer, {
  content: "Status: Ready",
  fg: "#86efac",
});

const outputBox = new BoxRenderable(renderer, {
  width: "100%",
  flexGrow: 1,
  borderStyle: "rounded",
  title: "AST (parsed)",
  padding: 1,
});

const outputText = new TextRenderable(renderer, {
  content: "Type a regex pattern above. The AST will appear here when the pattern is parsed.",
  fg: "#e5e7eb",
});

const hint = new TextRenderable(renderer, {
  content: "Tips: try (a|b)*c   [A-Z]+   ^hello   foo\\.bar$   (press Enter to re-parse)",
  fg: "#a3a3a3",
});

function update(pattern) {
  const result = parseRegex(pattern);
  outputBox.title = result.title;
  outputText.content = result.body;
  statusText.content = `Status: ${result.status}`;
  statusText.fg = result.status === "Invalid pattern" || result.status === "Error" ? "#fca5a5" : "#86efac";
  renderer.requestRender?.();
}

input.on(InputRenderableEvents.INPUT, (value) => {
  update(value);
});

input.on(InputRenderableEvents.CHANGE, (value) => {
  update(value);
});

input.on(InputRenderableEvents.ENTER, (value) => {
  update(value);
});

renderer.keyInput.on("keypress", (key) => {
  if (key.name === "escape" || (key.ctrl && key.name === "c")) {
    renderer.destroy();
    process.exit(0);
  }
});

inputRow.add(input);
outputBox.add(outputText);
container.add(title);
container.add(subtitle);
container.add(inputRow);
container.add(statusText);
container.add(outputBox);
container.add(hint);
renderer.root.add(container);

update("");
input.focus();
renderer.requestRender?.();
