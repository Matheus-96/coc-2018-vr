import assert from "node:assert/strict";
import { test } from "node:test";
import { openedByPerson } from "./game.ts";

const list = (...names: string[]) =>
  names.map((name, i) => `"${name}","${1000 + i}","Console","1","44.856 K"`).join("\r\n") + "\r\n";

test("a game without the runner belongs to a person", () => {
  assert.equal(openedByPerson(list("explorer.exe", "CallOfCthulhu.exe", "UEVRInjector.exe")), true);
  assert.equal(openedByPerson(list("callofcthulhu.EXE")), true);
});

test("a game with the runner belongs to a test", () => {
  assert.equal(openedByPerson(list("CallOfCthulhu.exe", "coc2018vr_runner.exe")), false);
});

test("nobody is playing when the game is closed", () => {
  assert.equal(openedByPerson(list("explorer.exe", "UEVRInjector.exe", "NotCallOfCthulhu.exe")), false);
  assert.equal(openedByPerson(""), false);
});
