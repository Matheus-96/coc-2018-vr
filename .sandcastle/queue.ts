// Pure queue rules: which issue comes next, and when a batch is finished.
// No GitHub or git access here, so the rules can be tested on their own.

export interface Issue {
  number: number;
  title: string;
  body: string;
  labels: string[];
  milestone: string | null;
  authorAssociation: string;
}

export const LABEL = {
  queue: "Sandcastle",
  fix: "correcao",
  blocked: "bloqueada",
  qa: "QA",
  ready: "pronta-para-testar",
} as const;

export type Next =
  | { kind: "task"; issue: Issue }
  | { kind: "finish"; blocked: Issue[] }
  | { kind: "wait"; issues: Issue[]; on: number[] };

// The repository is public, so only text from people with write access may
// become instructions for an agent that runs directly on this machine.
const TRUSTED = new Set(["OWNER", "MEMBER", "COLLABORATOR"]);
export const isTrusted = (authorAssociation: string) => TRUSTED.has(authorAssociation);

/** Issue numbers on "Depende de:" lines, such as `Depende de: #3, #7`. */
export function dependencies(body: string): number[] {
  const lines = body.match(/^\W*depende de\b.*$/gim) ?? [];
  return [...new Set(lines.flatMap((line) => [...line.matchAll(/#(\d+)/g)].map((m) => Number(m[1]))))];
}

const has = (issue: Issue, label: string) => issue.labels.includes(label);

/**
 * Picks the next step for a batch.
 *
 * @param open every open issue of the repository, because a dependency can be
 *   an issue outside the queue, such as a manual test.
 * @param batch the milestone title of the batch, or null when all batches are
 *   finished and only fixes are left.
 */
export function next(open: Issue[], batch: string | null): Next {
  const byNumber = new Map(open.map((issue) => [issue.number, issue]));
  const openDependencies = (issue: Issue) => dependencies(issue.body).filter((n) => byNumber.has(n));

  const queue = open.filter((i) => has(i, LABEL.queue) && isTrusted(i.authorAssociation));
  const inBatch = queue.filter((i) => batch !== null && i.milestone === batch);

  const ready = queue
    .filter((i) => has(i, LABEL.fix) || inBatch.includes(i))
    .filter((i) => !has(i, LABEL.blocked) && openDependencies(i).length === 0)
    .sort((a, b) => Number(has(b, LABEL.fix)) - Number(has(a, LABEL.fix)) || a.number - b.number);
  if (ready[0]) return { kind: "task", issue: ready[0] };

  const heldByBlocked = (issue: Issue, seen = new Set<number>()): boolean => {
    if (has(issue, LABEL.blocked)) return true;
    if (seen.has(issue.number)) return false;
    seen.add(issue.number);
    return openDependencies(issue).some((n) => heldByBlocked(byNumber.get(n)!, seen));
  };

  const waiting = inBatch.filter((i) => !heldByBlocked(i));
  if (waiting.length > 0) {
    return { kind: "wait", issues: waiting, on: [...new Set(waiting.flatMap(openDependencies))] };
  }
  return { kind: "finish", blocked: inBatch };
}
