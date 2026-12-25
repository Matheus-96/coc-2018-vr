// Removes the worktree of an issue.
//
// Sandcastle does it when the sandbox closes, but only tries once and says
// nothing when it fails. On Windows it fails while any program still uses the
// folder, which happens for a while after a build. The branch then stays
// checked out there, and can be neither deleted nor used in a new attempt.

import { execFileSync } from "node:child_process";
import { randomUUID } from "node:crypto";
import { existsSync, renameSync, rmSync } from "node:fs";
import { dirname, join } from "node:path";

const git = (args: string[], cwd: string) => execFileSync("git", args, { cwd, encoding: "utf8" }).trim();

/** The folder Sandcastle uses for a branch. */
export const worktreeOf = (repo: string, branch: string) =>
  join(repo, ".sandcastle", "worktrees", branch.replaceAll("/", "-"));

/** Commits what is not committed yet, so removing the folder loses nothing. */
export function saveWork(worktree: string, issue: number) {
  if (!git(["status", "--porcelain"], worktree)) return;
  git(["add", "-A"], worktree);
  git(["commit", "-m", `WIP: unfinished work on #${issue}`], worktree);
}

/** Returns false when the folder is still in use after the wait. Refuses to drop uncommitted work. */
export async function removeWorktree(repo: string, worktree: string, waitMs = 60_000): Promise<boolean> {
  if (existsSync(worktree)) {
    // Without its own .git, git would answer for the main folder instead.
    if (!existsSync(join(worktree, ".git"))) throw new Error(`${worktree} não é um worktree.`);
    if (git(["status", "--porcelain"], worktree)) throw new Error(`${worktree} tem trabalho fora do commit.`);

    // Renaming first makes it all or nothing. Sandcastle clears this prefix
    // later if the files cannot be deleted now.
    const aside = join(dirname(worktree), `.closing-${randomUUID()}`);
    const deadline = Date.now() + waitMs;
    for (;;) {
      try {
        renameSync(worktree, aside);
        break;
      } catch {
        if (Date.now() >= deadline) return false;
        await new Promise((resolve) => setTimeout(resolve, 1000));
      }
    }
    try {
      rmSync(aside, { recursive: true, force: true, maxRetries: 5, retryDelay: 500 });
    } catch (error: any) {
      console.warn(`Sobrou uma pasta para apagar: ${aside} (${error.code})`);
    }
  }
  git(["worktree", "prune"], repo);
  return true;
}
