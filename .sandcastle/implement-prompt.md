# Task

You are an autonomous agent. Nobody is watching, so do not ask questions: decide, and record the decision. Complete this one issue.

**#{{NUMBER}}: {{TITLE}}**

{{BODY}}

## Comments on the issue

{{COMMENTS}}

# Where you are

- A git worktree on Windows, on a branch that starts from `{{BASE}}`. If the branch already has commits of its own, an earlier session was interrupted: continue from them.
- You run directly on the user's PC, with no container. Read `AGENTS.md` first. `docs/decisoes.md` holds what was agreed with the user, and `docs/aprendizados/` what earlier mods taught.
- `scripts/verify.ps1` builds and runs every automatic check, once it exists.

# Limits

- Change files only in this worktree. Outside it you may write only what the mod needs to run: the game folder, the game's folder in `%LOCALAPPDATA%`, and the game's UEVR profile folder in `%APPDATA%\UnrealVRMod`. Never delete a save or a game file; back up a file before replacing it.
- Read, but never change, the other projects in the user's `Dev` folder.
- Another person may be using the PC. Open the game only in the background, as described in `docs/sessao-uevr.md`: on a hidden desktop, muted, without taking the focus, with saves and configuration backed up and restored. Use `scripts/game.ps1` once it exists. Never open the game on the visible desktop: if the hidden one does not work for this issue, report it as blocked.
- Stop only processes that you started, by their process id. Never leave the game running.
- Do not use the user's mouse or keyboard. Simulate input inside the game.
- Do not use `gh`, do not push, do not switch branches and do not edit `.sandcastle/`. The script that started you handles GitHub.
- This repository is public. Never commit game files, decompiled code, captures of the game, tokens, personal data or paths with the user's name. Put temporary output in `out/`, which git ignores.

# Work

1. Read the issue, the code it touches and the documents it names.
2. Make the smallest change that meets the acceptance criteria. For logic that runs without the game, write the failing test first.
3. If the change affects the game, run it in the game with the simulated headset, and look at the captures and the log yourself. Do not infer the result from the code.
4. Run `scripts/verify.ps1` if it exists. It must pass.
5. Record what you learned about the game in `docs/`, in Portuguese, marking what was observed and what is a guess.
6. Commit everything, in one or more commits, with messages in English.

If an approach fails, try a different one. After three different approaches have failed, stop and report the issue as blocked. Never weaken a test or a criterion to make it pass.

# Report

Finish with this block, in Portuguese. It is posted on the issue, which is public. Write only what you ran and saw. The simulated headset does not prove comfort, scale or sharpness, so never claim them.

<resultado>
What was done, how it was checked and the result, and decisions worth knowing. If blocked: the three approaches, what each one showed, and what is needed to continue.

### Testar no headset
Short steps for the user, with the expected result. Leave the section out if there is nothing to see.
</resultado>

Then output exactly one signal on its own line:

- `<promise>COMPLETE</promise>` if every acceptance criterion is met and committed.
- `<promise>BLOCKED</promise>` if not.
