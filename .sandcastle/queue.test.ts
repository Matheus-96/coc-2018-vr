import assert from "node:assert/strict";
import { test } from "node:test";
import { dependencies, next, type Issue } from "./queue.ts";

const issue = (number: number, extra: Partial<Issue> = {}): Issue => ({
  number,
  title: `Issue ${number}`,
  body: "",
  labels: ["Sandcastle"],
  milestone: "Lote 1",
  authorAssociation: "OWNER",
  ...extra,
});

test("reads dependencies only from the 'Depende de' line", () => {
  assert.deepEqual(dependencies("Veja #9.\n\n**Depende de:** #3, #7 e #3\n"), [3, 7]);
  assert.deepEqual(dependencies("Nada aqui, só #4"), []);
});

test("takes the lowest number of the current batch", () => {
  const result = next([issue(5), issue(3), issue(1, { milestone: "Lote 2" })], "Lote 1");
  assert.equal(result.kind === "task" && result.issue.number, 3);
});

test("fixes come first, from any batch", () => {
  const fix = issue(9, { labels: ["Sandcastle", "correcao"], milestone: null });
  const result = next([issue(3), fix], "Lote 1");
  assert.equal(result.kind === "task" && result.issue.number, 9);
});

test("skips blocked issues and the ones that depend on them", () => {
  const open = [issue(3, { labels: ["Sandcastle", "bloqueada"] }), issue(4, { body: "Depende de: #3" }), issue(5)];
  const result = next(open, "Lote 1");
  assert.equal(result.kind === "task" && result.issue.number, 5);
});

test("finishes when only blocked work is left, directly or not", () => {
  const open = [
    issue(3, { labels: ["Sandcastle", "bloqueada"] }),
    issue(4, { body: "Depende de: #3" }),
    issue(5, { body: "Depende de: #4" }),
  ];
  assert.equal(next(open, "Lote 1").kind, "finish");
});

test("waits for a manual test instead of finishing the batch", () => {
  const result = next([issue(1, { labels: ["QA"], milestone: null }), issue(2, { body: "Depende de: #1" })], "Lote 1");
  assert.deepEqual(result.kind === "wait" && result.on, [1]);
});

test("ignores issues without the label or from outsiders", () => {
  const open = [issue(2, { labels: [] }), issue(3, { authorAssociation: "NONE" })];
  assert.equal(next(open, "Lote 1").kind, "finish");
});

test("with all batches finished, only fixes run", () => {
  assert.equal(next([issue(3)], null).kind, "finish");
  assert.equal(next([issue(3, { labels: ["Sandcastle", "correcao"] })], null).kind, "task");
});

test("a dependency cycle waits instead of looping forever", () => {
  const open = [issue(3, { body: "Depende de: #4" }), issue(4, { body: "Depende de: #3" })];
  assert.equal(next(open, "Lote 1").kind, "wait");
});
