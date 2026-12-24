# AGENTS.md

Guidance for Codex (and any agent that reads `AGENTS.md`) working in this repository. Same working method as `D:\ShogoBot` and `D:\KissPsychoBot`, written for Codex.

## What this project is

requiembot adds multiplayer bots to **Requiem: Avenging Angel** (Cyclone Studios, 1999, GOG) by injecting our own DLL into the stock game: no game source, no patched files on disk. Everything known about the game comes from disassembly and recorded runtime observation. `Documentation/readme.md` indexes the rest.

Requiem runs on Cyclone's own engine, not LithTech. Sister projects share the **method** (launcher, injection, docs, tests), not the engine facts:

- `D:\ShogoBot` (shogobot) and `D:\KissPsychoBot` (kpcbot): launcher, injector, tools, docs layout and test scripts. Port these first.
- `D:\Blood2-src` (OpenBlood2): navigation and brain maths, engine-independent parts only.

Read-only for all three.

**Scope:** multiplayer deathmatch only (`Gamers\DM*.mpc` configurations, maps under `Maps\*.jam`). Exact map list: TBD, record it in `Documentation/engine/` once known. Bots never join a single-player game.

## Install facts (observed 2026-12-20, to be confirmed)

- Install: `D:\games\Requiem - Avenging Angel`
- `Requiem.exe` (40 KB, launcher), `D3D.exe` and `3DFX.exe` (game per renderer: which one we target is TBD)
- Community patch and wrappers are installed: `d3d9.dll`, `ddraw.dll`, `WINMM.DLL`, `glide*.dll`, `borderless-mod\`, `SysInfoPatch.dll`, backups in `RequiemPatchBackups\`. These are third-party code, not the game: never document them as engine facts, and keep them in mind when injecting (they load before us).

## Approach

2026-12-20: D3D.exe, host-controlled bots. Start with passive observation. See [integration](Documentation/contracts/integration.md).

## Layout (target, mirrors shogobot)

| Path | What |
|---|---|
| `tools/` | Analysis tools for 32-bit images (`vendor`, `peinfo`, `strings`, `xref`, `disasm`, `ghidra`, `check-docs`, `.py`; `pe.py` is the shared reader), `build.cmd`, run scripts, `package.ps1`. Port from `D:\ShogoBot\tools` |
| `vendor/` | Per-build snapshot (gitignored): `bin/`, extracted data, `analysis/*.tsv`, `ghidra/` |
| `out/` | Run outputs (gitignored): `out/runs/<time>-<scenario>/` |
| `Documentation/` | `engine/` reverse-engineered facts, `contracts/` decisions, `roadmap.md`, `testing.md`, `implementation/reports/` dated results |
| `src/` | `launcher/`, `dll/`, `common/` (injection), `nav/` |
| `package/`, `licenses/` | Files for the players' zip |
| `.agents/skills/` | `re-analyst` and `game-runner` roles (see below) |

## Commands

Once the tools are ported (same as shogobot):

```sh
python tools/vendor.py                                  # snapshot the install into vendor/<build>/
B=vendor/$(cat vendor/current)
python tools/xref.py $B/bin/D3D.exe -s 'deathmatch'     # references to matching strings
python tools/disasm.py $B/bin/D3D.exe 0x1000            # capstone, targets annotated
python tools/ghidra.py decompile D3D.exe 0x1000 -o out/dec.c
python tools/check-docs.py
```

```powershell
tools\build.cmd
```

MSVC 14.44 x86 with CMake and Ninja. Ghidra 10.2.2 is in `D:/Programs/`. Test switches: `Documentation/testing.md`.

## Rules

### Engine facts

- **Never guess the ABI.** Every offset, prototype and layout comes from disassembly or a recorded observation and goes into `Documentation/engine/symbols.md` with its evidence and status (`candidate` or `confirmed`). Code uses only `confirmed` entries.
- Findings from shogobot, kpcbot or Blood 2 are hypotheses here, and mostly do not apply (different engine).
- Addresses are RVAs of one build (`Documentation/engine/binary.md`), per module. The DLL refuses unknown SHA-256s.
- No game source is used. Changing that is the user's decision.

### Running the game

- LAN or loopback only; any online browser or registration stays off.
- Never write into the game folder (`D:\games\Requiem - Avenging Angel`) without asking.
- Close the game after each run, by process id (`Stop-Process -Id`), never by name.
- Our log is `%LOCALAPPDATA%\requiembot\requiembot.log`; runs are copied to `out/runs/`.

### Codex sandbox and approvals

- Building, launching the game, injecting, and writing to `%LOCALAPPDATA%` or outside this repository need escalated permissions. Ask for approval with the exact command; never work around the sandbox (no alternative paths, no disabling checks).
- Never download or install anything without asking. Never open the Ghidra project for writing.
- Reading `D:\ShogoBot`, `D:\KissPsychoBot`, `D:\Blood2-src` and the game folder is allowed; writing there is not.

### Repository

- Game files never enter git; they live in the gitignored `vendor/`.
- One maintained description per topic: facts in `engine/`, decisions in `contracts/`, plans in `roadmap.md` only, dated results in `implementation/reports/`.
- Keep comments and docs minimal: tables and one-line explanations, command first.
- Commit only when the user asks.

## Roles

Codex runs one session; long analysis and game runs use these roles so their output stays short. Each role is a skill in `.agents/skills/<role>/SKILL.md`; when a skill is not loaded, read that file and follow it.

- **re-analyst**: one precise engine question, answered with evidence; records `candidate` entries.
- **game-runner**: one in-game scenario; never changes code.

The main task owns the plan, the contracts and every commit, and alone promotes `candidate` entries to `confirmed`. Never two roles editing the same doc at once.
