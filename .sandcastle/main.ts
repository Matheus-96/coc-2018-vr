// Runs the issue queue without a person present.
//
// For each issue: implement, verify, merge into the batch branch, push
// and close. When a batch has nothing left to do, it opens the pull request,
// marks the batch's QA issue as ready, and goes on to the next batch.
//
// When the Claude usage limit is reached, it waits for it to renew and goes on.
// It also waits while a person has the game open, because the tests need it.
//
// Opus implements, and its requests go through headroom.
//
// The agents run directly on Windows, with no container, because the game and
// the Visual Studio tools are here.
//
//   npm run sandcastle              run the queue
//   npm run sandcastle -- --plan    show the next step and change nothing
//   npm run sandcastle -- --until 3 stop before any issue numbered above 3

import { execFileSync } from "node:child_process";
import { existsSync } from "node:fs";
import { homedir } from "node:os";
import { join, resolve } from "node:path";
import { parseArgs } from "node:util";
import * as sandcastle from "@ai-hero/sandcastle";
import { noSandbox } from "@ai-hero/sandcastle/sandboxes/no-sandbox";
import { personPlaying } from "./game.ts";
import * as github from "./github.ts";
import { publicProblem } from "./guard.ts";
import { ensureHeadroom, headroomEnv, headroomReady } from "./headroom.ts";
import { retryAt } from "./limit.ts";
import { LABEL, next, type Issue } from "./queue.ts";
import { removeWorktree, saveWork, worktreeOf } from "./worktree.ts";

const MAX_TASKS = 30;
const MAX_BLOCKED_IN_A_ROW = 3;
const MAX_BUSY = 3; // Times one issue may stop because the game was in use.
const IDLE_TIMEOUT_SECONDS = 30 * 60; // A game test can stay silent for a while.
const VERIFY_TIMEOUT_MS = 45 * 60 * 1000;

const DONE = "<promise>COMPLETE</promise>";
const BLOCKED = "<promise>BLOCKED</promise>";
const GAME_BUSY = "<promise>GAME_BUSY</promise>";

const BATCHES = [
  { branch: "lote-1", milestone: "Lote 1: imagem e conforto" },
  { branch: "lote-2", milestone: "Lote 2: menus e legendas" },
  { branch: "lote-3", milestone: "Lote 3: mãos e interação" },
  { branch: "lote-4", milestone: "Lote 4: braços e objetos físicos" },
];
type Batch = (typeof BATCHES)[number];

// ---------------------------------------------------------------------------
// Git
// ---------------------------------------------------------------------------

const git = (args: string[], cwd = process.cwd()) =>
  execFileSync("git", args, { cwd, encoding: "utf8", maxBuffer: 256 * 1024 * 1024 }).trim();

function gitOk(args: string[]): boolean {
  try {
    execFileSync("git", args, { stdio: "ignore" });
    return true;
  } catch {
    return false;
  }
}

const branchExists = (branch: string) => gitOk(["rev-parse", "--verify", "--quiet", `refs/heads/${branch}`]);
const contains = (branch: string, ref: string) => gitOk(["merge-base", "--is-ancestor", ref, branch]);

/** Creates the batch branch from the previous batch, or updates it from GitHub. */
function prepareBatch(batch: Batch) {
  const remote = `refs/remotes/origin/${batch.branch}`;
  const onRemote = gitOk(["rev-parse", "--verify", "--quiet", remote]);

  if (!branchExists(batch.branch)) {
    const previous = BATCHES[BATCHES.indexOf(batch) - 1];
    const stacked = previous && branchExists(previous.branch) && !contains("origin/master", previous.branch);
    git(["branch", "--no-track", batch.branch, onRemote ? remote : stacked ? previous.branch : "origin/master"]);
  } else if (onRemote && !contains(batch.branch, remote)) {
    git(["fetch", ".", `${remote}:${batch.branch}`]); // Fast-forward only.
  }
}

// ---------------------------------------------------------------------------
// Checks before anything reaches the public repository
// ---------------------------------------------------------------------------

/** Returns why the finished work cannot be merged, or null when it can. */
function problemWith(worktree: string, base: string): string | null {
  const dirty = git(["status", "--porcelain"], worktree);
  if (dirty) return `Sobraram arquivos fora do commit:\n\n\`\`\`\n${dirty}\n\`\`\``;

  const range = `${base}..HEAD`;
  const files = git(["-c", "core.quotepath=off", "log", "--name-only", "--format=", range], worktree).split("\n");
  const problem = publicProblem(files, git(["log", "-p", "--format=%an%n%ae%n%B", range], worktree), homedir());
  if (problem) return problem;

  const verify = join(worktree, "scripts", "verify.ps1");
  if (existsSync(verify)) {
    try {
      execFileSync("powershell", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", verify], {
        cwd: worktree,
        encoding: "utf8",
        timeout: VERIFY_TIMEOUT_MS,
        maxBuffer: 64 * 1024 * 1024,
      });
    } catch (error: any) {
      const output = `${error.stdout ?? ""}\n${error.stderr ?? ""}`.trim().slice(-3000);
      return `\`scripts/verify.ps1\` falhou:\n\n\`\`\`\n${output || error.message}\n\`\`\``;
    }
  }
  return null;
}

// ---------------------------------------------------------------------------
// One issue
// ---------------------------------------------------------------------------

type Outcome = { kind: "done" | "blocked" | "busy"; report: string };

class StopRun extends Error {}

/** Checks the clock every minute, so the wait stays right if the PC sleeps. */
async function waitUntil(time: Date) {
  while (Date.now() < time.getTime()) {
    await new Promise((resolve) => setTimeout(resolve, Math.min(60_000, Math.max(0, time.getTime() - Date.now()))));
  }
}

async function waitForGame() {
  console.log(`\n${new Date().toLocaleString("pt-BR")}: o jogo está aberto por outra pessoa. Esperando fechar. Ctrl+C para parar.`);
  while (personPlaying()) await waitUntil(new Date(Date.now() + 60_000));
  console.log(`${new Date().toLocaleString("pt-BR")}: o jogo fechou. Continuando.`);
}

// It can call the "testador" of agents.json, on Sonnet, to run the tests.
const implementer = sandcastle.claudeCode("opus", {
  effort: "medium",
  permissionMode: "auto",
  env: headroomEnv,
  // The settings leave out what the mod does not need, and summarize the
  // conversation before it reaches 200 thousand tokens.
  extraArgs: ["--agents", resolve(".sandcastle/agents.json"), "--settings", resolve(".sandcastle/settings.json")],
});

const lastBlock = (text: string, tag: string) =>
  [...text.matchAll(new RegExp(`<${tag}>([\\s\\S]*?)</${tag}>`, "g"))].at(-1)?.[1]?.trim() ?? "";

/** Clears a folder that an earlier attempt left on another branch, keeping its work. */
async function clearLeftover(issue: Issue, branch: string) {
  const worktree = worktreeOf(process.cwd(), branch);
  if (!existsSync(join(worktree, ".git"))) return;
  const holder = git(["branch", "--show-current"], worktree);
  if (holder === branch) return; // An interrupted run, which continues there.
  if (!holder) git(["switch", "-c", `antiga/${issue.number}-${Date.now()}`], worktree);
  saveWork(worktree, issue.number);
  if (!(await removeWorktree(process.cwd(), worktree))) {
    throw new StopRun(`Algum programa está usando ${worktree}. Feche-o e rode de novo.`);
  }
}

async function work(issue: Issue, batch: Batch): Promise<Outcome> {
  const branch = `tarefa/${issue.number}`;

  // Continue an interrupted run. If the batch moved on since, start again.
  if (branchExists(branch) && !contains(branch, batch.branch)) {
    git(["branch", "-m", branch, `antiga/${issue.number}-${Date.now()}`]);
  }
  await clearLeftover(issue, branch);

  const sandbox = await sandcastle.createSandbox({ branch, baseBranch: batch.branch, sandbox: noSandbox() });
  const promptArgs = {
    NUMBER: String(issue.number),
    TITLE: issue.title,
    BODY: issue.body,
    COMMENTS: github.comments(issue.number).join("\n\n---\n\n") || "(nenhum)",
    BASE: batch.branch,
  };

  try {
    // One iteration normally finishes the issue. The others continue the work
    // if a session ends without saying whether it is done or blocked.
    const implement = await sandbox.run({
      name: `implementar-${issue.number}`,
      agent: implementer,
      maxIterations: 3,
      completionSignal: [DONE, BLOCKED, GAME_BUSY],
      idleTimeoutSeconds: IDLE_TIMEOUT_SECONDS,
      promptFile: "./.sandcastle/implement-prompt.md",
      promptArgs,
    });
    const report = lastBlock(implement.stdout, "resultado");
    if (implement.completionSignal !== DONE) {
      if (implement.completionSignal === GAME_BUSY || personPlaying()) return { kind: "busy", report };
      return { kind: "blocked", report: report || "O agente terminou sem concluir e sem explicar o motivo." };
    }

    const problem = problemWith(sandbox.worktreePath, batch.branch);
    if (problem) return { kind: "blocked", report: `${report}\n\n**Verificação final:** ${problem}` };

    return { kind: "done", report };
  } catch (error: any) {
    // Usage limits and logins affect every issue, so they stop the run instead
    // of marking this one as blocked.
    const message = String(error?.message ?? error);
    if (/limit|log ?in|auth|credit|billing|overloaded|\b(401|403|429|529)\b/i.test(message)) throw new StopRun(message);
    if (!(await headroomReady())) throw new StopRun(`O headroom parou de responder: ${message}`);
    const report = `A execução falhou: ${message.slice(0, 2000)}`;
    return { kind: personPlaying() ? "busy" : "blocked", report };
  } finally {
    // Keep unfinished work in a commit, so the worktree can be removed.
    saveWork(sandbox.worktreePath, issue.number);
    await sandbox.close();
  }
}

/** Merges a finished issue into the batch, publishes the batch and closes the issue. */
async function deliver(issue: Issue, batch: Batch, report: string) {
  const branch = `tarefa/${issue.number}`;
  const changed = git(["rev-parse", branch]) !== git(["rev-parse", batch.branch]);
  if (changed) {
    git(["fetch", ".", `${branch}:${batch.branch}`]); // Fast-forward only.
    git(["push", "origin", batch.branch]);
  }
  github.comment(issue.number, `${report || "Concluída."}\n\nEntregue na branch \`${batch.branch}\`.`);
  github.close(issue.number);

  // Last, because the work is already delivered: a folder in use must neither
  // stop the queue nor make the issue run again.
  const worktree = worktreeOf(process.cwd(), branch);
  if (await removeWorktree(process.cwd(), worktree)) git(["branch", "-D", branch]);
  else console.warn(`Não consegui apagar ${worktree}, porque algum programa está usando a pasta. A fila continua.`);
}

function block(issue: Issue, report: string) {
  const branch = `tarefa/${issue.number}`;
  const kept = `bloqueada/${issue.number}-${Date.now()}`;
  if (branchExists(branch)) git(["branch", "-m", branch, kept]);
  github.comment(
    issue.number,
    `**Bloqueada.**\n\n${report}\n\nO trabalho parcial está neste PC, na branch \`${kept}\`. ` +
      `Para tentar de novo, responda aqui e retire a label \`${LABEL.blocked}\`.`,
  );
  github.addLabel(issue.number, LABEL.blocked);
}

// ---------------------------------------------------------------------------
// End of a batch
// ---------------------------------------------------------------------------

const bullets = (issues: Issue[]) => issues.map((i) => `- #${i.number} ${i.title}`).join("\n") || "- nenhuma";

function finish(batch: Batch, blocked: Issue[], qa: Issue) {
  const done = github
    .issues("closed")
    .filter((i) => i.milestone === batch.milestone && i.labels.includes(LABEL.queue))
    .sort((a, b) => a.number - b.number);

  if (contains("origin/master", batch.branch)) {
    throw new StopRun(`O lote "${batch.milestone}" terminou sem nenhum commit. Veja as issues bloqueadas.`);
  }

  const url = github.pullRequest(
    batch.branch,
    batch.milestone,
    `## Feito\n${bullets(done)}\n\n## Bloqueado\n${bullets(blocked)}\n\n` +
      `## Antes do merge\nFaça o QA da issue #${qa.number}. Use **merge commit**, não squash: ` +
      `o lote seguinte parte desta branch.\n\n🤖 Generated with [Claude Code](https://claude.com/claude-code)`,
  );

  const checks = done
    .map((i) => {
      const steps = github.comments(i.number).join("\n").split(/^### Testar no headset\s*$/m).at(1);
      const text = steps?.split(/^(?:### |Entregue na branch )/m)[0]?.trim();
      return text && `#### #${i.number} ${i.title}\n${text}`;
    })
    .filter(Boolean)
    .join("\n\n");

  github.comment(
    qa.number,
    `**Pronto para testar:** ${url}\n\nBranch \`${batch.branch}\`.\n\n` +
      `### O que cada tarefa pede para conferir\n${checks || "Siga o roteiro desta issue."}\n\n` +
      `### Ficou bloqueado\n${bullets(blocked)}`,
  );
  github.addLabel(qa.number, LABEL.ready);
  console.log(`\nLote pronto para QA: ${url}`);
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

// Refuse anything unexpected: a mistyped option must not start a full run.
const { values: options } = parseArgs({ options: { plan: { type: "boolean" }, until: { type: "string" } } });
const until = options.until === undefined ? Infinity : Number(options.until);
const planOnly = options.plan ?? false;
if (until !== Infinity && !(Number.isInteger(until) && until > 0)) throw new Error("--until precisa do número de uma issue.");

let blockedInARow = 0;
let tasks = 0;
const busy = new Map<number, number>();

while (tasks < MAX_TASKS) {
  const open = github.issues("open");
  const qaOf = (batch: Batch) => open.find((i) => i.labels.includes(LABEL.qa) && i.milestone === batch.milestone);

  // A batch is current until its QA issue is marked as ready or closed.
  const current = BATCHES.find((batch) => {
    const qa = qaOf(batch);
    return qa && !qa.labels.includes(LABEL.ready);
  });
  const batch = current ?? BATCHES.at(-1)!; // Late fixes go to the last batch.
  const step = next(open, current?.milestone ?? null);

  if (step.kind === "wait") {
    console.log(`\nNada a fazer agora em "${batch.milestone}".`);
    console.log(`Tarefas esperando: ${step.issues.map((i) => `#${i.number}`).join(", ")}`);
    console.log(`Falta fechar: ${step.on.map((n) => `#${n}`).join(", ")}`);
    break;
  }
  if (until !== Infinity && (step.kind === "finish" || step.issue.number > until)) {
    const reached = step.kind === "task" ? `A próxima seria a #${step.issue.number}.` : "Não há mais tarefas até esse número.";
    console.log(`\nParando no limite --until ${until}. ${reached}`);
    break;
  }
  if (planOnly) {
    console.log(
      step.kind === "task"
        ? `Próxima: #${step.issue.number} ${step.issue.title} (${batch.branch})`
        : current
          ? `Próximo passo: fechar "${batch.milestone}" e abrir o PR.`
          : "Todos os lotes terminaram e não há correções na fila.",
    );
    break;
  }
  if (step.kind === "finish" && !current) {
    console.log("\nTodos os lotes terminaram e não há correções na fila.");
    break;
  }

  git(["fetch", "origin"]);
  prepareBatch(batch);

  try {
    if (step.kind === "finish") {
      finish(batch, step.blocked, qaOf(batch)!);
      continue;
    }

    if (personPlaying()) {
      await waitForGame();
      continue; // The issues may have changed during the wait.
    }

    await ensureHeadroom();
    tasks++;
    console.log(`\n=== ${tasks}/${MAX_TASKS}: #${step.issue.number} ${step.issue.title} ===\n`);
    const outcome = await work(step.issue, batch);

    if (outcome.kind === "busy") {
      const times = (busy.get(step.issue.number) ?? 0) + 1;
      busy.set(step.issue.number, times);
      if (times < MAX_BUSY) {
        console.log(`Interrompida: #${step.issue.number}, porque o jogo estava em uso. Ela continua de onde parou.`);
        continue; // Its branch stays, and the next attempt goes on from it.
      }
      outcome.report = `O jogo estava em uso nas ${times} tentativas.\n\n${outcome.report}`;
    }

    if (outcome.kind === "done") {
      await deliver(step.issue, batch, outcome.report);
      // A fix after the last batch needs its pull request to exist again.
      if (!current && !contains("origin/master", batch.branch)) {
        github.pullRequest(batch.branch, `${batch.milestone} (correções)`, "Correções do QA.");
      }
      blockedInARow = 0;
      console.log(`Concluída: #${step.issue.number}`);
    } else {
      block(step.issue, outcome.report);
      console.log(`Bloqueada: #${step.issue.number}`);
      if (++blockedInARow === MAX_BLOCKED_IN_A_ROW) {
        console.log(`\n${MAX_BLOCKED_IN_A_ROW} tarefas bloqueadas seguidas. Parando.`);
        break;
      }
    }
  } catch (error) {
    if (!(error instanceof StopRun)) throw error;
    const retry = retryAt(error.message, new Date());
    if (retry) {
      tasks--; // The same issue continues, so it does not count twice.
      console.log(`\nLimite de uso atingido. Tentando de novo em ${retry.toLocaleString("pt-BR")}. Ctrl+C para parar.`);
      await waitUntil(retry);
      continue;
    }
    console.log(`\nParando: ${error.message}\nO trabalho em andamento continua na próxima execução.`);
    process.exitCode = 1;
    break;
  }
}

console.log("\nFim da execução.");
