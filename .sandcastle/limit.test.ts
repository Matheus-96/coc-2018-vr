import assert from "node:assert/strict";
import { test } from "node:test";
import { retryAt } from "./limit.ts";

const at = (day: number, hour: number, minute: number) => new Date(2026, 11, day, hour, minute);
const hit = (rest: string) => `claude exited with code 1:\nYou've hit your 5-hour limit${rest}`;

test("waits until just after the stated time", () => {
  assert.deepEqual(retryAt(hit(" · resets 3:20am (America/Sao_Paulo)"), at(24, 1, 0)), at(24, 3, 22));
  assert.deepEqual(retryAt(hit(" · resets 3pm (America/Sao_Paulo) · out of usage credits"), at(24, 12, 0)), at(24, 15, 2));
});

test("handles midnight, noon and a reset on the next day", () => {
  assert.deepEqual(retryAt(hit(" · resets 3:20am (America/Sao_Paulo)"), at(23, 23, 28)), at(24, 3, 22));
  assert.deepEqual(retryAt(hit(" · resets 12:30am (America/Sao_Paulo)"), at(23, 22, 0)), at(24, 0, 32));
  assert.deepEqual(retryAt(hit(" · resets 12pm (America/Sao_Paulo)"), at(24, 11, 0)), at(24, 12, 2));
});

test("tries again in 30 minutes without a usable time", () => {
  assert.deepEqual(retryAt(hit(""), at(24, 1, 0)), at(24, 1, 30));
  assert.deepEqual(retryAt("You've hit your weekly limit · resets Dec 28, 3pm", at(24, 1, 0)), at(24, 1, 30));
  // The time has just passed, so it would otherwise wait for a whole day.
  assert.deepEqual(retryAt(hit(" · resets 3:20am (America/Sao_Paulo)"), at(24, 3, 25)), at(24, 3, 55));
});

test("ignores errors that waiting does not solve", () => {
  for (const message of ["Please log in", "API Error: 401", "Path length limit exceeded", "timed out"]) {
    assert.equal(retryAt(message, at(24, 1, 0)), null);
  }
});
