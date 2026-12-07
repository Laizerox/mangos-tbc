# CLAUDE.md

CMaNGOS TBC: a World of Warcraft 2.4.3 server emulator in C++20.

- `mangosd`: world server.
- `realmd`: login server.

`REVIEW.md` is the review checklist. `TESTING.md` covers tests and test tooling.
Machine and remote setup is in `CLAUDE.local.md` when that file exists. It is not committed.

## Rules

- Never commit, push or open a PR unless asked.
- Keep a diff small and local. Do not reformat, rename or move code the change does not need. Upstream
  merges come often, and a wide diff makes every merge and cherry-pick conflict.
- One change does one thing. A refactor and a behaviour change are separate commits.
- Do not commit files extracted from the game client (DBC, maps, vmaps, mmaps).
- Code marked "reverse engineered from binary" is reference behaviour. Match it. A change that moves
  away from it needs proof from the 2.4.3 client.
- Read `TESTING.md` before writing a test. Run `REVIEW.md` on your own diff before handing over.

## AI-assisted changes

A change written with an AI agent is held to the same bar as any other, and is checked harder,
because the agent writes code that reads right and was never run.

- The human who opens the PR owns every line. They can explain each hunk without the agent.
- The PR says which parts an agent wrote.
- The gates in "Before handing over" ran on the author's machine, and the PR says what they returned.
- A behaviour change has a test that went red without the change. Where no test can reach the code,
  the PR says so and names the missing seam.
- A fresh agent reviewed the diff with `REVIEW.md`. Each Blocker and High is fixed or answered in the
  PR.
- An agent never invents a game rule, a number, an opcode layout or a SQL column. It names the source,
  or it asks.

## Build

Out-of-source only. Leave IDE build directories (`cmake-build-*/`) alone.

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=install
cmake --build build --config Release
cmake --install build
```

| Option | Default | Use |
|---|---|---|
| `BUILD_GAME_SERVER` | ON | `mangosd` |
| `BUILD_LOGIN_SERVER` | ON | `realmd` |
| `BUILD_SCRIPTDEV` | ON | C++ scripts. OFF makes a dev build much faster. |
| `BUILD_EXTRACTORS` | OFF | Map, DBC, vmap and mmap extractors |
| `BUILD_PLAYERBOTS` | OFF | Playerbot module, fetched at configure time |
| `BUILD_AHBOT` | OFF | Auction house bot |
| `BUILD_TESTS` | OFF | Tests in `tests/` |
| `PCH` | ON | Precompiled headers |
| `DEBUG` | OFF | Debug build with extra checks |

Needs CMake 3.16+, a C++20 compiler, Boost 1.70+, OpenSSL 3, a MySQL client library.
On Windows use the Visual Studio toolchain (MSVC or clang-cl). The libraries in `dep/lib` are MSVC
builds, so MinGW cannot link them.

## Tests

```bash
cmake -S . -B build-tests -DBUILD_TESTS=ON -DBUILD_SCRIPTDEV=OFF
cmake --build build-tests --target test_game
ctest --test-dir build-tests -L unit      # the fast loop
ctest --test-dir build-tests              # everything that needs no database
```

Script tests compile the script they test, so they build with `BUILD_SCRIPTDEV=OFF` too.

## This repo

```
src/framework/   grid containers, singleton, type lists
src/shared/      auth (SRP6), database layer, network, log, config, ByteBuffer
src/game/        the game library, one folder per subsystem
src/mangosd/     world server entry point and main loop
src/realmd/      login server
sql/             base schema and updates
tests/           tests and test tooling
contrib/         extractors and tools
dep/             third-party code, never edited here
```

Folders in `src/game/` that most changes touch:

- `Entities/`: `Object`, `Unit`, `Player`, `Creature`, `GameObject`.
- `Server/`: `WorldSession`, opcodes, DBC and SQL stores.
- `Maps/`, `Grids/`: map instances, grid and cell system.
- `Spells/`, `Combat/`: casts, auras, damage, threat.
- `AI/`: EventAI (database) and ScriptDevAI (C++).
- `Globals/`: `ObjectMgr`, `ObjectAccessor`.
- `Tools/Formulas.h`: XP and honor formulas.

How the server runs:

- One world thread runs the update loop. Maps update on worker threads.
- Database writes are async (`SqlDelayThread`). Network is Boost.Asio.
- Game data lives in global singletons and stores: `sWorld`, `sObjectMgr`, `sMapMgr`, DBC stores
  (`sMapStore`), SQL stores (`sSpellTemplate`). All are filled at startup.
- `WorldDatabase`, `CharacterDatabase`, `LoginDatabase` and `LogsDatabase` are globals defined in
  `src/mangosd/Main.cpp`.

## Code style

- [CMaNGOS coding standards](https://github.com/cmangos/issues/wiki/Coding-Standards): 4 spaces,
  braces on their own line, `m_` for members.
- Format with clang-format and the repo's `.clang-format`. The AStyle scripts in
  `contrib/cleanupTools/` are older and not used. CI does not check formatting.
- Format only the lines you change: `git clang-format` before a commit. A new file is formatted
  whole.
- A new file starts with the CMaNGOS GPL license block, copied from any file in `src/game/`.
- Headers use include guards (`#ifndef CREATURE_SPELL_LIST_H`), not `#pragma once`.
- Includes are quoted and rooted at `src/game/` or `src/shared/`: `"Entities/Unit.h"`.
- Names: types and methods `PascalCase`, accessors `GetX()` and `SetX()`, members `m_x`, locals and
  parameters `camelCase`, enum values and ids `UPPER_CASE` (`SPELL_SHADOWSHOCK`).
- A fluent setter returns `*this` and keeps the `Set` prefix, like `SpellCastArgs::SetTarget`.
- Script AIs are structs named `boss_nameAI` or `npc_nameAI` with `m_` members, and spell and
  action ids in an unnamed `enum` at the top of the file.
- Lambdas put their braces on their own lines; clang-format does this.
- A store lookup returns a pointer. Check it for null before use.
- Level, count and id values are `uint32`. Watch subtraction.
- A new number has a source: a named constant, a comment or a link in the PR.
- A new config value needs an entry in `src/mangosd/mangosd.conf.dist.in`.
- A schema or data change needs a file in `sql/updates/`.
- Time in game code comes from the `World`/`Map` clock and randomness from `urand`/`roll_chance`, so
  tests can simulate and seed them.
- A comment says why, and states what the code does now. History goes in the commit message.
- Refer to code by function name, not by line number. Upstream merges move lines every week.

## Commits

- Subject: `Subsystem: Imperative sentence`. Examples from the log:
  `Unit: Compare a speed change with the last ordered speed`,
  `BattleGround: Reset the battleground before its map loads objects`.
- The subsystem is the `src/game/` folder or class. Tests and test tooling use `Tests:`.
- A fix and its test go in one commit, under the subsystem of the fix.
- The body says why. One commit per piece of work, small, one concern.
- No add-then-fix. A commit never fixes, rewrites or undoes an earlier commit of the same unmerged
  branch. Fold the change into the commit it belongs to (`git commit --fixup`, then
  `git rebase --autosquash`), so the history reads as if built cleanly from scratch.
- Every commit builds and passes the tests on its own.
- Rewriting a pushed branch is fine on your own fork: `git push --force-with-lease`. Never on a
  shared branch.
- PRs use `.github/PULL_REQUEST_TEMPLATE.md`. `Proof` names the source of the behaviour. `How2Test`
  says what was run and what it returned, what was not tested in game, and which parts an agent
  wrote.

## Before handing over

- The build passes with `BUILD_TESTS=ON` and adds no warning.
- `ctest --test-dir build-tests` passes. A new test was seen to fail without the change.
- `git clang-format --diff` prints nothing.
- The diff holds only what the task needs. Read it once more with `git diff`.
- A fresh agent ran `REVIEW.md` on the diff. Its Blockers and Highs are fixed or answered.
- Say what was built and run, and what was only read.

## What not to do

- Do not run clang-format over a whole file. The reformat hides the change and breaks later merges.
- Do not edit `dep/`. Third-party code changes in its own project.
- Do not add an interface, a virtual method or an `#ifdef` only for a test. A pure function or a
  small observer is fine.
- Do not put per-creature or per-spell data in an `if (entry == ...)` in core code. It belongs in the
  database or a store.
- Do not run a blocking database query in an update path. Use the async calls.
- Do not keep a raw `Unit*` or `Player*` across an update tick. Keep the guid and look it up.
- Do not bring in a rule from a later patch or expansion without marking it.
- Do not build an expected test value with the code under test.
- Do not weaken a test to get green. A wrong number is a finding.
- Do not add a `utils` or `helpers` file. Put the function in the subsystem that owns it.

## Docs

- `TESTING.md`: tests and test tooling.
- `REVIEW.md`: review checklist.
- `doc/EventAI.txt`: database creature AI.
- `doc/script_commands.txt`: database script commands.
