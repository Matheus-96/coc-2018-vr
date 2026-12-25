// Tells whether a person is using the game. Only one copy of it can be open, so
// the tests of the queue have to wait until that person closes it.

import { execFileSync } from "node:child_process";

const GAME = "CallOfCthulhu.exe";
const RUNNER = "coc2018vr_runner.exe"; // Opens the game for scripts/game.ps1, and closes it.

/**
 * Reads the output of `tasklist /FO CSV /NH`. A game with the runner beside it
 * belongs to a test, which closes it by itself.
 */
export function openedByPerson(tasklist: string): boolean {
  const names = new Set([...tasklist.matchAll(/^"([^"]+)"/gm)].map((match) => match[1].toLowerCase()));
  return names.has(GAME.toLowerCase()) && !names.has(RUNNER.toLowerCase());
}

export const personPlaying = () =>
  openedByPerson(execFileSync("tasklist", ["/FO", "CSV", "/NH"], { encoding: "utf8", maxBuffer: 16 * 1024 * 1024 }));
