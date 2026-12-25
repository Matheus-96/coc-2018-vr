import assert from "node:assert/strict";
import { execFileSync, spawn } from "node:child_process";
import { existsSync, mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test, type TestContext } from "node:test";
import { removeWorktree, saveWork, worktreeOf } from "./worktree.ts";

function setUp(t: TestContext) {
  const repo = mkdtempSync(join(tmpdir(), "worktree-test-"));
  t.after(() => rmSync(repo, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 }));
  const git = (args: string[], cwd = repo) => execFileSync("git", args, { cwd, encoding: "utf8", stdio: "pipe" }).trim();
  git(["init", "-q", "-b", "master"]);
  git(["config", "user.name", "Test"]);
  git(["config", "user.email", "test@example.com"]);
  git(["commit", "-q", "--allow-empty", "-m", "Start"]);
  const worktree = worktreeOf(repo, "tarefa/1");
  git(["worktree", "add", "-q", "-b", "tarefa/1", worktree]);
  return { repo, worktree, git };
}

/** A program running inside the folder, which stops Windows from renaming it. */
async function occupy(t: TestContext, folder: string) {
  const child = spawn(process.execPath, ["-e", "console.log(1); setInterval(() => {}, 1000)"], { cwd: folder });
  const exited = new Promise((resolve) => child.once("exit", resolve));
  const release = () => (child.kill(), exited);
  t.after(release);
  await new Promise((resolve) => child.stdout.once("data", resolve));
  return release;
}

test("removes the folder and frees the branch", async (t) => {
  const { repo, worktree, git } = setUp(t);
  assert.equal(await removeWorktree(repo, worktree, 0), true);
  assert.equal(existsSync(worktree), false);
  git(["branch", "-D", "tarefa/1"]);
});

test("frees the branch when the folder is already gone", async (t) => {
  const { repo, worktree, git } = setUp(t);
  rmSync(worktree, { recursive: true });
  assert.equal(await removeWorktree(repo, worktree, 0), true);
  git(["branch", "-D", "tarefa/1"]);
});

test("waits for the program that uses the folder", { skip: process.platform !== "win32" }, async (t) => {
  const { repo, worktree, git } = setUp(t);
  const release = await occupy(t, worktree);
  assert.equal(await removeWorktree(repo, worktree, 0), false);
  assert.equal(existsSync(join(worktree, ".git")), true);

  setTimeout(release, 1500);
  assert.equal(await removeWorktree(repo, worktree, 20_000), true);
  git(["branch", "-D", "tarefa/1"]);
});

test("keeps uncommitted work until it is saved", async (t) => {
  const { repo, worktree, git } = setUp(t);
  writeFileSync(join(worktree, "new.txt"), "work");
  await assert.rejects(removeWorktree(repo, worktree, 0), /fora do commit/);
  assert.equal(existsSync(join(worktree, "new.txt")), true);

  saveWork(worktree, 1);
  assert.equal(await removeWorktree(repo, worktree, 0), true);
  assert.equal(git(["show", "tarefa/1:new.txt"]), "work");
});
