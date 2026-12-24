// GitHub access, always as Matheus-96. The token stays in this process: it is
// passed only to the gh calls below, not to the agents.
import { execFileSync } from "node:child_process";
import { homedir } from "node:os";
import { isTrusted, LABEL, type Issue } from "./queue.ts";

const REPO = "Matheus-96/coc-2018-vr";
const token = execFileSync("gh", ["auth", "token", "--user", "Matheus-96"], { encoding: "utf8" }).trim();

function gh(args: string[], input?: object): string {
  return execFileSync("gh", input ? [...args, "--input", "-"] : args, {
    encoding: "utf8",
    env: { ...process.env, GH_TOKEN: token },
    input: input && JSON.stringify(input),
    maxBuffer: 64 * 1024 * 1024,
  });
}

const api = (method: string, path: string, input?: object) =>
  gh(["api", "-X", method, `repos/${REPO}/${path}`], input);

const list = (path: string): any[] =>
  JSON.parse(gh(["api", "--paginate", "--slurp", `repos/${REPO}/${path}`])).flat();

/** Everything posted is public: drop the user folder from any text. */
const clean = (text: string) =>
  text.replaceAll(homedir(), "~").replaceAll(homedir().replaceAll("\\", "/"), "~");

// GitHub lists can lag behind a change for a few seconds. What this run closed
// or labelled is applied over the list, so no issue is worked on twice.
const closedHere = new Set<number>();
const labelledHere = new Map<number, string[]>();

export function issues(state: "open" | "closed"): Issue[] {
  return list("issues?state=all&per_page=100")
    .filter((i) => !i.pull_request)
    .filter((i) => (closedHere.has(i.number) ? "closed" : i.state) === state)
    .map((i) => ({
      number: i.number,
      title: i.title,
      body: i.body ?? "",
      labels: [...new Set<string>([...i.labels.map((l: any) => l.name), ...(labelledHere.get(i.number) ?? [])])],
      milestone: i.milestone?.title ?? null,
      authorAssociation: i.author_association,
    }));
}

export const comments = (issue: number): string[] =>
  list(`issues/${issue}/comments?per_page=100`)
    .filter((c) => isTrusted(c.author_association))
    .map((c) => c.body);

export const comment = (issue: number, body: string) =>
  void api("POST", `issues/${issue}/comments`, { body: clean(body) });

export function close(issue: number) {
  api("PATCH", `issues/${issue}`, { state: "closed", state_reason: "completed" });
  closedHere.add(issue);
}

export function addLabel(issue: number, label: (typeof LABEL)[keyof typeof LABEL]) {
  api("POST", `issues/${issue}/labels`, { labels: [label] });
  labelledHere.set(issue, [...(labelledHere.get(issue) ?? []), label]);
}

/** Opens the pull request of a branch, or updates the one already open. */
export function pullRequest(branch: string, title: string, body: string): string {
  const owner = REPO.split("/")[0];
  const [existing] = list(`pulls?state=open&head=${owner}:${branch}`);
  const pull = existing
    ? api("PATCH", `pulls/${existing.number}`, { title, body: clean(body) })
    : api("POST", "pulls", { title, body: clean(body), head: branch, base: "master" });
  return JSON.parse(pull).html_url;
}
