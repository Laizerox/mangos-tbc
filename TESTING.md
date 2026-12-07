# Testing

Tests use Catch2 v3 and live in `tests/`. They link the real `shared` and `game` libraries.
No database, no client data, no network.

A pass is evidence only when the run could have failed on the change. Before reading green as proof:
the test compiled, `ctest` lists it, and it went red once without the change.

## Run

```bash
cmake -S . -B build-tests -DBUILD_TESTS=ON -DBUILD_SCRIPTDEV=OFF
cmake --build build-tests --target test_game
ctest --test-dir build-tests -L unit          # pure functions, the fast loop
ctest --test-dir build-tests -L world         # game objects and simulated time
build-tests/tests/test_game "[xp]"            # one tag, Catch2 output
build-tests/tests/test_game --order rand      # what CI runs
```

Add `--config Debug` and `-C Debug` with Visual Studio generators.
Catch2 comes from `find_package`, or from FetchContent when it is not installed. FetchContent needs
network on the first configure.

## Coverage

Clang or clang-cl only, CMake 3.25 or newer. Use its own build directory: `COVERAGE` instruments
every target.

```bash
cmake -S . -B build-coverage -DBUILD_TESTS=ON -DCOVERAGE=ON -DBUILD_SCRIPTDEV=OFF
cmake --build build-coverage --target coverage
```

The target runs every test once, prints a summary per file and writes an HTML report to
`build-coverage/coverage/html/index.html`. Code under `dep/` and `tests/` is left out. Coverage
shows what a test reached, not what it checked: a line run by a test with no check on its result is
covered and still untested.

## Levels

| Tag | What it covers |
|---|---|
| `[unit]` | A pure function: formulas, ByteBuffer, parsers, the event queue. No `Scene`. |
| `[world]` | Game objects on a test map, simulated time: cooldowns, events, creatures casting real spells |
| `[script]` | A real ScriptDev or EventAI script, unchanged, over simulated time |
| `[protocol]` | Opcode table, handlers called on a session without a socket |

Each test case has exactly one level tag and at least one subsystem tag (`[xp]`, `[spells]`,
lowercase). `[.slow]` hides a test that takes over a second from the default run. Tags become CTest
labels.

## Which test a change needs

| Change | Test |
|---|---|
| Formula, calculation, parser | `[unit]` with hand-worked or measured values |
| Spell, aura, proc, cooldown | `[world]` over simulated time, with a fixed random seed |
| Boss or creature script | `[script]` over the encounter's timers |
| Opcode handler or packet layout | `[protocol]` |
| Timing, update loops, transports | `[world]` that counts updates per tick |
| SQL update or loader | Not reachable yet. The PR says so. |
| Build options (PCH off, playerbots) | CI build matrix, not a test |

## Where a test goes

- The path mirrors the source: a test for `src/game/Groups/Group.cpp` is in `tests/game/Groups/`.
  A script test mirrors the script's folder under `tests/game/AI/ScriptDevAI/scripts/`.
- File name: the source file it tests, plus `Test`: `Object.cpp` is tested in `ObjectTest.cpp`.
  ScriptDev files are snake_case, so their tests are too: `boss_lucifron_test.cpp`.
- Add the file to `tests/CMakeLists.txt`.

## Writing a test

- Name: `"Subject: what it does"`. `"XP: a gray mob gives nothing"`.
- Use `TEST_CASE` with `SECTION` for formulas. Use `SCENARIO`, `GIVEN`, `WHEN`, `THEN` for behaviour
  with several objects.
- Table data goes through `GENERATE` with `table<...>`. One row per case.
- `CHECK` for values, so one run shows every wrong number. `REQUIRE` only when the next line would
  crash.
- Write the expected number as a literal, with the formula in a comment when it is not obvious. Do
  not compute it with the code under test.
- One behaviour per `THEN`. Do not branch on the result under test. Cases go through `GENERATE`, not
  a loop.
- Time comes only from the simulation. Never sleep, never read the wall clock.
- Randomness is seeded. A test that depends on a roll states its seed.
- A test must not depend on another test or on run order. CI runs `--order rand`.
- For a bug fix, take the input and the wrong value from what the server did: a log line, a packet
  dump, a value read in game. A test built from a guess repeats the guess.
- A known bug that is not fixed yet gets a test with the correct expectation, tagged
  `[known-bug][!shouldfail]` and linked to the issue. Only the failing check sits in that test case.
  It turns red when the bug is fixed.

```cpp
TEST_CASE("XP: base gain by level difference", "[unit][xp]")
{
    auto [killer, mob, expected] = GENERATE(table<uint32, uint32, uint32>({
        {10, 10,  95},   // 10 * 5 + 45
        {10,  8,  67},   // 95 * (1 - 2 / 7) = 67.86, cut to a whole number
        {30, 10,   0},   // gray
    }));
    CHECK(uint32(MaNGOS::XP::BaseGain(killer, mob, CONTENT_1_60)) == expected);
}
```

## Code style in tests

Test code follows the core's style in `CLAUDE.md`, so it reads like the rest of the server: the
license block, include guards, `GetX`/`SetX`, `m_` members. Test helpers live in
`namespace MaNGOS::Test`, like `MaNGOS::XP` in the core. Builder and row setters keep the `Set`
prefix, like `SpellCastArgs::SetTarget`. Two things are test-only: `TEST_CASE` names are
`"Subject: rule"` sentences, and times are `std::chrono` literals.

## Real objects, not mocks

A test builds the real `Player`, `Creature`, `Map` or `Spell` through the builders in
`tests/support/` and runs the real game code on them. A mock tests what its author believed the
code does, so a pass proves the belief, not the code.

- Mock only a true outside boundary: the database, the network socket, the wall clock.
- Do not mock an AI, a manager or a game object to make a test easy. Build the real one. When a
  builder is missing, add it.
- A recorder that only watches a call and passes it on to the real code is fine.
- A test that needs a mock of game code says why in a comment, and the review checks the reason.

Tests read as behaviour, like testing-library over jest. A `Scene` builds the world and the
matchers in `support/catch/Matchers.h` say what must be true. A test file never reaches into the
server's wiring when a helper can say it.

```cpp
TEST_CASE("Aura: a periodic damage spell ticks every period until it expires", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(19702).SetPeriodicDamage(500, 3s, 15s);
    auto& boss = scene.Creature("Boss").SetLevel(63).Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(scene.Cast(boss, 19702, raider) == SPELL_CAST_OK);
    scene.RunFor(20s);

    CHECK_THAT(raider, HasHealth(10'000 - 5 * 500));   // 15 s / 3 s = 5 ticks
    CHECK_THAT(raider, !HasAura(19702));
}
```

A matcher asks the unit through its own public query (`HasAura`, `IsInCombat`, `GetVictim`,
`GetHealth`). A failed check prints the unit's name, guid, health and combat state.

## Vocabulary

Code, test names, this file and review findings use these words with this meaning only.

| Term | Meaning |
|---|---|
| Baseline | The world at run start: default config, the server generator untouched. Restored after each test case. |
| Scene | One test's world on the shared test map: creatures, spell rows, config overrides, clock and seed. Gone at the end of its scope. |
| Actor | A creature a scene made. The scene owns it, the test holds a reference. |
| Builder | A short-lived object that describes one actor and makes it with `Spawn()`. Every setter is optional. |
| Row | One store entry written by the test instead of loaded from the database or a DBC file. `scene.AddSpell(id)`. |
| Guard | An object whose constructor changes global state and whose destructor puts it back. |
| Tick | One world update of a given length: `Map::Update` and everything under it. |
| Encounter | A boss fight on a scene: the boss with its shipped script, the raid, ability rows, the timeline. |
| Pull | The moment the boss enters combat. Encounter times count from it. |
| Timeline | The ordered record of what happened in a scene: hits and deaths, with times. |
| Recorder | An observer that writes to the timeline and passes every call on to the real code. |
| Probe | A subclass that replaces one virtual call to watch it alone. Allowed only with a comment that says why a recorder cannot do it. |
| Matcher | A check that reads as behaviour and asks the subject through its own public query. |
| Trap | Missing world data that makes game code return early or give a wrong number without a crash. Listed below. |

## Scene

A scene is a local variable. It is the only way a test makes creatures and spell rows and moves
time. There is no fixture class.

| Call | Does |
|---|---|
| `Scene scene;` / `Scene scene {Seed {42}};` | Takes the clock and seeds the server generator (7 by default). |
| `scene.Creature(name)` | A creature builder. The name shows in failure messages. |
| `scene.AddSpell(id)` | A spell row. `sSpellTemplate` finds it from the next `Cast` or tick. |
| `scene.SetConfig(key, value)` | Overrides one `sWorld` value until the scene ends. |
| `scene.Cast(caster, spellId, target)` | Casts through `Unit::CastSpell`, returns the real `SpellCastResult`. |
| `scene.Tick(100ms)` | One world update. |
| `scene.RunFor(20s)` / `scene.RunFor(20s, Ticks(20ms, 400ms))` | Fixed 100 ms ticks, or seeded jittered ticks. |
| `scene.RunUntil(done, 30s)` | Ticks until `done()` is true. False when the time runs out. |
| `scene.GetElapsed()` | Time since the scene started. |
| `scene.OnTick(step)` | Runs `step(diff)` after every tick. |
| `scene.GetTimeline()` | What recorded creatures saw. |

A creature with no setter: level 60, 10000 health, normal rank, humanoid, monster side, at
(100, 100), standing still with melee off, the plain core `CreatureAI`. Setters: `SetEntry`, `SetLevel`,
`SetHealth`, `SetElite`, `SetType`, `SetSide`, `SetPosition`, `SetPositionNear`,
`SetMelee(damage, attackTime)`, `SetAI<T>(args...)`, `SetRecordingAI()`.

A spell row with no setter: instant, 30 yards, always hits, no partial resists, shadow, silenceable,
no effect. Setters: `SetSchool`, `SetSilenceable`, `SetCastTime`, `SetDuration`, `SetRecovery`,
`SetCategory`, `SetGlobalCooldown`, `SetEffect`, `SetDirectDamage`, `SetPeriodicDamage`,
`SetAreaAroundCaster`. Cast times, durations
and radii come from fixed rows in `data/SpellRow.h`; add a value there when a test needs a new one.

Time is a `std::chrono` value with a literal (`3s`, `500ms`), never a bare number of milliseconds.

## Encounter

```cpp
Scene scene;
Encounter fight {scene, scene.Creature("Lucifron").SetLevel(63).SetElite(CREATURE_ELITE_WORLDBOSS).SetAI<boss_lucifronAI>()};
fight.AddAbility(SPELL_SHADOWSHOCK).SetDirectDamage(800);   // a row shaped like the real spell
fight.SpawnRaid(1);

REQUIRE(fight.Pull());
fight.RunFor(60s);

CHECK_THAT(fight.GetTimeline(), Hits(SPELL_SHADOWSHOCK).AtLeast(8).FirstWithin(3s, 6s + Slack).Every(3s, 6s + Slack));
```

- `SpawnRaid(n)` spawns `n` recorded raiders 10 yards from the boss with 1000000 health.
- `Pull()` has the first raider hit the boss for 1 and is true when the boss is in combat a tick
  later. Timeline times count from there.
- `Slack` is the one allowance for an ability that comes due on the same tick as another. A test
  writes no slack of its own.
- A timer test that needs every cast attempt, also the ones the core would refuse, uses a probe
  instead (`LucifronProbe`), with the boss off the map's update list.

## Prefer a pure function

The cheapest test calls a function that takes values and returns a value, like
`MaNGOS::XP::BaseGain`. When logic sits inside a method that reads `sWorld`, `sObjectMgr` or a
`Player`, first move the arithmetic into a pure function in the same subsystem, with the old method
as the caller. Then test the pure function with `[unit]`.

Rules for such a production change:

- Same behaviour. The extraction and a behaviour fix are two commits.
- No new singleton access in the pure function. Rates and config come in as arguments.
- No interface, virtual method, parameter or `#ifdef` added only for a test. The test works through
  the real surface of the code. A stub it needs lives in `tests/support/`.

## Tooling

`tests/support/` is plain C++. Only `support/catch/` includes Catch2. A folder includes the ones
above it in this table, never the ones below.

| Folder | Holds |
|---|---|
| `world/` | `ServerGlobals.cpp` (the database globals `Main.cpp` would define, never opened), `PrivateAccess.h` (every private member a test touches, each with its reason), `Clock.h` (`SimClock`, `ScopedRandomSeed`), `ScopedConfig.h`, `WorldSnapshot.h` |
| `data/` | `DbcRows.h` (rows for the whole run, and `ScopedDbcRows` for one scope), `SpellRow.h` |
| `scene/` | `CombatMap.h` (the one test map), `TestCreature.h`, `Scene.h` with the creature builder, `Timeline.h`, `RecordingAI.h` |
| `encounter/` | `Encounter.h`, `Slack`, shipped scripts compiled into the test (`LucifronScript.h`) |
| `catch/` | `Main.cpp` (the run, the baseline and the leak check), `Matchers.h` and the printers |

Rules for tooling:

- A helper gives a valid object with no other call. Every setter is optional.
- A helper never calls the database, even to fail.
- Tooling has no tests of its own. A wrong helper shows in the test that uses it.
- A new private-member read goes in `world/PrivateAccess.h` with a comment that says why no public
  way works.

## Traps

The game code assumes a loaded world. In a test most misses do not crash. They return early or give a
wrong number. Know them when a test passes for the wrong reason.

| What is missing | What happens | Where |
|---|---|---|
| `MapEntry` in `sMapStore` when the `Map` is built | `IsDungeon()` and `IsNoRaid()` are false, content is 1 to 60 | `Map::Map` |
| `PLAYER_FIELD_MAX_LEVEL` on a player | `GiveXP` returns at once | `Player::GiveXP` |
| `PLAYER_NEXT_LEVEL_XP` on a player | `GiveXP` levels the player up and crashes in `ObjectMgr` | `Player::GiveXP` |
| Player not in world, or not linked to the group | Group rewards skip the player | `Group::RewardGroupAtKill` |
| Open database | `Execute` returns false, no log | `Database::Execute` |
| Socket on the session | Every outbound packet is dropped | `WorldSession::SendPacket` |
| `m_damageByOthers` on a creature | Not set in the `Unit` constructor, only when combat starts | `Unit::Unit` |
| Grid state machine | First grid load crashes. Only `MapManager::Initialize` sets it. | `MapManager::Initialize` |
| Movement map data for the map | `MMapManager::loadMap` asserts on the first grid load | `MMapManager::loadMap` |
| AI on a creature | Pull asserts | `Creature::CallAssistanceOnPull` |
| Spell rows outliving creatures | Auras keep `SpellEntry*`. Freed rows crash at exit. | `Scene` member order |
| Singletons created out of order | Exit crashes in `~TerrainInfo` | `catch/Main.cpp` |
| An idle creature on the map | Updated only every 500 to 1000 ms, so its cooldowns, timers and AI run late | `Unit::UpdateNextUpdateTime` |
| A one-time setup that draws random numbers | The test that runs it first sees other numbers | `CombatMap::Get` |

Guard against a false pass: in a `[world]` test, check at least one value that is not 0.
A new trap found while writing a test gets a row here in the same commit.

## Lifetime

Every change a test makes has one owner, and the owner's destructor undoes it. A test has no `new`,
no `delete` and no cleanup code.

| What | Owner | Undone |
|---|---|---|
| `sLog`, `sWorld`, default config | `catch/Main.cpp` | At exit, in reverse creation order |
| The test map and its grids | `CombatMap` | Never: leaked on purpose, `~Map` needs a full server |
| Creatures | `Scene` | Removed from the map, then destroyed, first of all |
| Spell rows | `Scene` | Taken out of `sSpellTemplate` after the creatures |
| Config overrides | `Scene` or a `ScopedConfig` | Old value written back |
| Clock and seed | `Scene` | Old clock and generator state written back |

- After each test case the run compares config and the server generator with the baseline. A
  difference prints `LEAK:` with the test name, fails the run, and is put back.
- A one-time setup (a static, a lazy singleton) changes no config and leaves the generator as it
  found it.
- A guard is not copyable and not movable. `SimClock` asserts that only one exists.
- Do not touch a new singleton from a static initialiser in a test file.

## Data

- Build fixture rows in code.
- Never commit a file extracted from the game client.

## Do not

- Do not `#define private public`.
- Do not weaken a `CHECK` to get green. A wrong number is a finding: fix the code or report it.

## Not built yet

- Builders for players, game objects, items, groups and quests, in `Scene` next to `Creature()`.
  Each fills the fields and store rows the game code reads without a check, so `Spawn()` alone
  gives a valid object.
- An observer on `WorldSession::SendPacket`. Without it outbound packets are dropped, so player tests
  cannot see what the client gets.
- `Creature::Create` and `Player::Create` with real templates.
- Terrain height and line of sight. No map files are loaded.
- SQL load and update tests against a throwaway database.
- A headless client that drives a real server.
