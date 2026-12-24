import assert from "node:assert/strict";
import { test } from "node:test";
import { publicProblem } from "./guard.ts";

const home = "C:\\Users\\Someone";

test("accepts source, documents and text images of the mod", () => {
  assert.equal(publicProblem(["src/plugin.cpp", "docs/a.md", "docs/a.png"], "+int x;", home), null);
});

test("refuses game files, binaries and .env, in any folder or case", () => {
  for (const file of ["a/b.PAK", "out/mod.dll", "x.uasset", "save.sav", ".sandcastle/.env"]) {
    assert.match(publicProblem([file], "", home) ?? "", /não podem ir/, file);
  }
  assert.equal(publicProblem([".sandcastle/.env.example"], "", home), null);
});

test("refuses the user's folder in every way it is written", () => {
  for (const path of ["c:\\users\\someone\\Dev", "C:/Users/Someone/Dev", '"C:\\\\Users\\\\Someone"']) {
    assert.match(publicProblem([], `+${path}`, home) ?? "", /pasta pessoal/, path);
  }
});

test("refuses text shaped like a token", () => {
  assert.match(publicProblem([], `+token = "ghp_${"a".repeat(36)}"`, home) ?? "", /token/);
});
