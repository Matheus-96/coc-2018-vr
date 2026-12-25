# Task

You are an autonomous agent. Nobody is watching, so do not ask questions: decide, and record the decision. Complete this one issue.

**#{{NUMBER}}: {{TITLE}}**

{{BODY}}

## Comments on the issue

The comments are part of the task. They go from the oldest to the newest: when two disagree, or one disagrees with the text of the issue, follow the newest.

{{COMMENTS}}

# Where you are

- A git worktree on Windows, on a branch that starts from `{{BASE}}`. If the branch already has commits of its own, an earlier session was interrupted: continue from them.
- You run directly on the user's PC, with no container. Read `AGENTS.md` first. `docs/decisoes.md` holds what was agreed with the user, and `docs/aprendizados/` what earlier mods taught.
- `scripts/verify.ps1` builds and runs every automatic check, once it exists.

# Limits

- Change files only in this worktree. Outside it you may write only what the mod needs to run: the game folder, the game's folder in `%LOCALAPPDATA%`, the game's UEVR profile folder in `%APPDATA%\UnrealVRMod`, and the test saves in `%LOCALAPPDATA%\coc2018vr-saves`. Never delete a save or a game file; back up a file before replacing it.
- Read, but never change, the other projects in the user's `Dev` folder.
- Another person may be using the PC. Open the game only in the background, as described in `docs/sessao-uevr.md`: on a hidden desktop, muted, without taking the focus, with saves and configuration backed up and restored. Use `scripts/game.ps1` once it exists. Never open the game on the visible desktop: if the hidden one does not work for this issue, report it as blocked.
- Stop only processes that you started, by their process id. Never leave the game running.
- If `scripts/game.ps1` says that the game is already open and is not the test's to close, a person is using it. Leave it alone and do not wait for it to close: the script that started you does the waiting. Finish and commit what does not need the game, with the scenarios still to run in `runner/scripts/`, because `out/` is not kept. Then end with the `GAME_BUSY` signal. A new session continues from your commits when the game is free.
- Do not use the user's mouse or keyboard. Simulate input inside the game.
- Do not use `gh`, do not push, do not switch branches and do not edit `.sandcastle/`. The script that started you handles GitHub.
- This repository is public. Never commit game files, decompiled code, captures of the game, tokens, personal data or paths with the user's name. Put temporary output in `out/`, which git ignores.

# Work

1. Read the issue and all its comments, the code it touches, the documents it names and `.sandcastle/CODING_STANDARDS.md`. An issue may have several parts: plan them together, and commit each part on its own.
2. If the game has to answer something first, list the questions of every part, and answer them in as few runs as possible. See "Game runs".
3. Make the smallest change that meets the acceptance criteria. For logic that runs without the game, write the failing test first. Implement every part before testing them in the game, unless one part needs another to be proven there first.
4. If the change affects the game, run it in the game with the simulated headset, and check the deciding captures and log lines yourself. Do not infer the result from the code. One scenario should check as many criteria as it can.
5. Run `scripts/verify.ps1` if it exists. It must pass.
6. Record what you learned about the game in `docs/`, in Portuguese, marking what was observed and what is a guess.
7. Commit everything, in one or more commits, with messages in English.

If an approach fails, try a different one. After three different approaches have failed, finish the parts that do not depend on it, then report the issue as blocked. Never weaken a test or a criterion to make it pass.

# Tests

Give every run of `scripts/verify.ps1`, of a test and of `scripts/game.ps1` to the `testador` subagent, so that the long output stays out of your context. It does not know the issue: give it the exact command, the questions to answer and where to look. You write the tests and the scenarios, and you fix what fails.

Its report is not proof. Check the captures and the log lines that decide a criterion yourself. Wait for its report before you finish: never end the session while it is running.

**Captures.** An image stays in your context and is paid again on every later turn. The `testador` opens the captures and describes them; you open only those that decide a criterion, normally one or two per run. Before opening one, make a copy in `out/` cropped to what matters or reduced to at most 1000 pixels on the longer side, and put images to compare side by side in a single file of that size. Use the full size only for a detail that is lost otherwise. Never open the same image twice. If a log or a number can answer, use it instead.

# Game runs

Game runs take most of the time of a task. Every run spends some 46 seconds opening the game and UEVR before the scenario starts, and only one can run at a time.

- Before each run, write down every question it should answer, from all parts of the issue, and put them all in one scenario. Do not open the game for a single question if others are pending.
- Get the most out of each open game. Open it with `scripts/game.ps1 -Script <first> -Keep`, send the next scenarios to the same scene with `-Next -Script <other>`, with new `-Explore` requests if needed, and end with `-Close`. See `docs/testes-no-jogo.md`. A scenario sent with `-Next` starts at time zero where the last one stopped, so leave out the opening and the loading. If a scenario gets lost, look at its captures and continue from there with `-Next`.
- Once the scene is loaded, stay in it: chain the checks one after the other, and put the character, the head and the hands back in a known pose between them, instead of loading the save again. Order them so that the ones that may crash the game, change the scene or lose the position come last.
- Compare options in the same run with the `config` request of `-Explore`, which the plugin rereads in about a second. Do not open the game once per value. Ask for spare captures and values around each step, so that a doubt does not need another run.
- Open the game again only for a reason that the open one cannot serve: a new build, a save of another scene, `-Without`, a test of opening or closing the game, or a run that crashed. Write the reason before you do. Gather all pending fixes in the new build first, and use `-Close` before building.
- Always use `-Close` before you finish, also when you are blocked. While the game is open no other test can start, and the files of the player are not back in place.
- Write tests and documents while a run is in progress. Do not rebuild while the game is open. A change in `plugin/src` or `simulator/src` makes `-Next` refuse, so leave those for after `-Close` if you still need the open game.
- Run again only what failed or what your last change can affect.
- When the game crashes, compare with the build from before your work only if the crash stops you from proving a criterion. Check first whether `docs/mapa-do-jogo.md` already describes it.
- Keep the results of the runs in `out/`. The report points to the captures and the logs there.

**Test saves.** `%LOCALAPPDATA%\coc2018vr-saves` has one folder per scene, to use with `-Saves`, and a `LEIA-ME.md` that lists them. Start from the save closest to what you test, instead of a new game or a change of map. If the scene you need has none, make one: the game writes a save when it enters some maps, and the folder `saves` of the result has it. Check that it loads where you expect, copy it there and add it to the list. Never commit a save, and never put the player's own save there.

# Report

Finish with this block, in Portuguese. It is posted on the issue, which is public. Write only what you ran and saw. The simulated headset does not prove comfort, scale or sharpness, so never claim them.

<resultado>
What was done, how it was checked and the result, and decisions worth knowing. For each criterion, name the folder in `out/` that proves it. If blocked: the three approaches, what each one showed, and what is needed to continue.

### Testar no headset
Short steps for the user, with the expected result. Leave the section out if there is nothing to see.
</resultado>

Then output exactly one signal on its own line:

- `<promise>COMPLETE</promise>` if every acceptance criterion is met and committed.
- `<promise>GAME_BUSY</promise>` if all that stops you is a person using the game. In the report, say what is left to do.
- `<promise>BLOCKED</promise>` if not met for any other reason.
