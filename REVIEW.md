# Review

How to review a change in this repo, for an agent and for a human. The same pass works on your own
branch before a commit and on someone else's PR.

A wrong game rule does not crash. It gives a wrong number on every kill until a player notices.
Correctness comes first, style last.

## Report format

- First line: a tally. `1 blocker, 2 high, 3 nits`, or `No blocking issues` when all are nits.
- Rank each finding: Blocker, High, Medium, Nit. A Blocker or High blocks the change.
- At most five nits, then "plus N similar".
- Each finding names the file and function, the input, the wrong result.
- Say what was built and run, and what was only read.

## Do not report

- What the compiler, the tests or CI already fail on.
- Layout of lines the change does not touch. Old code is not clang-format clean, and stays so.
- Anything under `dep/`, and generated files.
- Shortcuts in `tests/support/` that `TESTING.md` allows, such as leaked maps.
- Code marked "reverse engineered from binary". It is reference behaviour. Report a change that moves
  away from it without proof.

## Inventory

```bash
git diff master...HEAD --stat     # what the change touches
git diff master...HEAD            # read every hunk, not the stat
git clang-format --diff master    # prints nothing when changed lines are clean
```

- List every number literal, config value, opcode and SQL file the diff adds.
- Read the commit messages and the PR body as claims to check, not as a summary.
- For your own change, hand the diff and this file to a fresh agent. The author reads the code the
  way it was meant.

## AI-assisted changes

Agent code reads right and is often never run. Check these first.

- [ ] Every function, field, config key and opcode the diff calls exists on the target branch.
- [ ] Every claim in the PR body ("fixes X", "matches retail", "tested") has evidence: a test, a log,
      a packet dump, a link.
- [ ] No number, game rule or packet field without a source.
- [ ] No defensive code for cases that cannot happen, and no silent fallback that hides a bad state.
- [ ] No code the task did not ask for: extra options, renames, "cleanups" in passing.
- [ ] The test fails without the change. Revert the fix and run it when in doubt.
- [ ] The PR says which parts an agent wrote and what the author ran.

## Scope

- [ ] The diff does one thing. A refactor and a behaviour change are separate commits.
- [ ] No reformatting, renaming or moving of code the change does not need.
- [ ] No function, config value or SQL column that nothing calls or reads.
- [ ] No change under `dep/`.
- [ ] No file extracted from the game client.
- [ ] The commit subject is `Subsystem: Imperative sentence`. The body says why.
- [ ] No commit fixes, rewrites or undoes an earlier commit of the same branch. Each commit builds
      on its own.

## Correctness

- [ ] Every store and manager lookup is checked for null before use: `sMapStore.LookupEntry`,
      `sSpellTemplate.LookupEntry<T>`, `sObjectMgr.Get...`, `GetMap()->GetCreature`,
      `ObjectAccessor::FindPlayer`.
- [ ] `uint32` subtraction cannot go below zero. Levels, counts, timers and health are unsigned.
- [ ] A `float` result stored in an integer is cut on purpose, and at the right step. Example:
      `MaNGOS::XP::Gain` in `src/game/Tools/Formulas.h`.
- [ ] Bit masks keep their full width through every cast, store and SQL column (64-bit stays 64-bit).
- [ ] `static_cast` to `Player*`, `Creature*` or `DungeonMap*` follows a type check.
- [ ] A pointer kept across an update tick is a guid and a lookup, not a raw pointer.
- [ ] Early returns leave no half-done state: flags set, timers started, packets sent.
- [ ] Division: the divisor cannot be 0 (`sum_level`, `GetMaxHealth()`, counts).
- [ ] A member read by the new code is set in the constructor, not only on some later path.

## Game rules

- [ ] The change matches client 2.4.3. A rule from a later patch or expansion is marked as such.
- [ ] A new number has a source: a comment, a link in the PR, or a named constant.
- [ ] A server-side tunable is a config value with the blizzlike default, in
      `src/mangosd/mangosd.conf.dist.in` and in `World::LoadConfigSettings`.
- [ ] Per-creature or per-spell data is in the database or a store, not in an `if (entry == ...)` in
      core code.
- [ ] A script does not work around a core bug. If it must, the core bug is reported.

## Packets

- [ ] Field order, types and sizes match the 2.4.3 client structure for the opcode.
- [ ] The size hint in `WorldPacket(opcode, size)` is close to the real size.
- [ ] A handler validates everything the client sent: guids, counts, indexes, string length.
- [ ] A handler does not trust client position, speed or timing without a check.
- [ ] A handler cannot run in a state where it should not: dead, not in world, on a transport.

## Threads

- [ ] Code that runs in a map update touches only its own map and its objects.
- [ ] Access to another map, to `sObjectAccessor` player lists or to `sWorld` state from a map thread
      is read-only or goes through a message or a lock that already exists.
- [ ] No blocking database query in an update path. Use the async calls.
- [ ] No new global mutable state without an owner and a thread stated in a comment.

## Database

- [ ] A schema or data change has a file in `sql/updates/` for the right database, and the base files
      in `sql/base/` match.
- [ ] Each write a player can trigger is inside the transaction of the save it belongs to.
- [ ] Values in a query string are numbers or escaped strings.
- [ ] MySQL-only syntax is not used where PostgreSQL and SQLite builds run the same query.

## Performance

- [ ] No store-wide loop, grid search or allocation per tick per unit.
- [ ] No new work in `Unit::Update`, `Player::Update` or `Map::Update` without a timer.
- [ ] Containers are not copied by value in a loop.

## Tests

- [ ] The change has the test `TESTING.md` asks for in "Which test a change needs".
- [ ] New arithmetic or rules are in a pure function with a `[unit]` test.
- [ ] A bug fix has a test that fails without the fix. When the code cannot be reached from a test,
      the PR says so and names the missing seam.
- [ ] A revert, or a fix of a fix, comes with the test that would have caught the first change.
- [ ] The test of a fix encodes what the server did (a log, a packet dump, a value read in game), not
      what the report guessed.
- [ ] A `[world]` test checks at least one value that is not 0. See the traps in `TESTING.md`.
- [ ] Expected values are literals, not results of the code under test.
- [ ] The test file is in the mirrored folder, named after the source file plus `Test` (`_test`
      for ScriptDev), with a level tag and a subsystem tag.
- [ ] No production interface, virtual method or `#ifdef` added only for a test.
- [ ] Game objects are real and come from the builders. A mock stands only at the database, socket
      or clock. Any other mock has a reason in a comment, and the reason holds.

## Style

- [ ] CMaNGOS coding standards: 4 spaces, braces on their own line, `m_` members.
- [ ] Changed lines are clang-format clean. Lines the change does not touch stay as they are.
- [ ] Comments say why and state what the code does now. No history, no commented-out code.
- [ ] Log calls use the right level: `sLog.outError` for data errors, `DEBUG_LOG` for traces.
- [ ] No new warning.

## Gates

Local gate, light enough for a desktop:

```bash
cmake -S . -B build-tests -DBUILD_TESTS=ON -DBUILD_SCRIPTDEV=OFF
cmake --build build-tests
ctest --test-dir build-tests
```

- [ ] All three pass. A red gate is a Blocker.
- [ ] `ctest` lists the new test by name, so it compiled and ran.
- [ ] CI builds the full matrix (ScriptDev on, PCH off, the other platforms). A red CI job is a
      Blocker.
- [ ] For a gameplay change: tested in game, or the review says it was not.
