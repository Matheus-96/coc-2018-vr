// The headroom proxy that compresses what the agents send to Claude.
//
// It has its own port, because the proxy of `headroom wrap claude` closes with
// that terminal, and the queue runs for hours.

import { execFileSync, spawn } from "node:child_process";
import { mkdirSync, openSync } from "node:fs";
import { setTimeout as sleep } from "node:timers/promises";

const PORT = 8790;
const URL = `http://127.0.0.1:${PORT}`;
const LOG = ".sandcastle/logs/headroom.log";
const START_TIMEOUT_MS = 2 * 60 * 1000; // It loads a model first.

const ARGS = [
  "proxy",
  ...["--port", String(PORT)],
  // Never rewrite earlier turns: that would lose Claude's own prompt cache.
  ...["--mode", "cache"],
  // Everything except "image": the agents judge the captures of the game.
  ...["--compressor", "smart_crusher,kompress,code_aware,search,log,tabular,config,html"],
  // Its limit of 60 requests a minute would look like a Claude usage limit.
  "--no-rate-limit",
];

/** Sends an agent through the proxy, even if this terminal already uses another one. */
export const headroomEnv = {
  ANTHROPIC_BASE_URL: URL,
  ANTHROPIC_CUSTOM_HEADERS: "X-Headroom-Project: coc-2018-vr",
  HEADROOM_PROXY_URL: URL, // For the tool that retrieves the original text.
  HEADROOM_PORT: String(PORT),
  ENABLE_TOOL_SEARCH: "true", // Claude Code turns it off behind a proxy.
};

export async function headroomReady(): Promise<boolean> {
  try {
    const response = await fetch(`${URL}/health`, { signal: AbortSignal.timeout(5000) });
    const health = (await response.json()) as { service?: string; ready?: boolean };
    return health.service === "headroom-proxy" && health.ready === true;
  } catch {
    return false;
  }
}

let stop = () => {};
process.on("exit", () => stop());
for (const signal of ["SIGINT", "SIGTERM", "SIGHUP"] as const) process.on(signal, () => process.exit(130));

/** Starts the proxy unless it is already running. It closes with this process. */
export async function ensureHeadroom() {
  if (await headroomReady()) return;
  stop();

  mkdirSync(".sandcastle/logs", { recursive: true });
  const log = openSync(LOG, "a");
  const proxy = spawn("headroom", ARGS, {
    stdio: ["ignore", log, log],
    windowsHide: true,
    env: { ...process.env, PYTHONIOENCODING: "utf-8", PYTHONSAFEPATH: "1" },
  });
  proxy.unref(); // Otherwise this process would never end.
  let failure = "";
  proxy.on("error", (error) => (failure = error.message));
  proxy.on("exit", (code) => (failure ||= `saiu com código ${code}`));
  stop = () => {
    stop = () => {};
    if (!proxy.pid || failure) return;
    try {
      execFileSync("taskkill", ["/pid", String(proxy.pid), "/T", "/F"], { stdio: "ignore" });
    } catch {
      // It has already closed.
    }
  };

  const deadline = Date.now() + START_TIMEOUT_MS;
  while (!(await headroomReady())) {
    if (failure || Date.now() > deadline) {
      const reason = failure || "não respondeu a tempo";
      stop();
      throw new Error(`O headroom não abriu na porta ${PORT}: ${reason}. Veja ${LOG}.`);
    }
    await sleep(500);
  }
}
