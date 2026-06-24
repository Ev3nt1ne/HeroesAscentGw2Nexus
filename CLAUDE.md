# HeroesAscentGw2Nexus — Context

@AGENTS.md

## State
Version 0.1.0 per `src/addon.json`; git history shows active iteration (TOME detection added then disabled, localization fixes, UI popup tweaks). Main tick loop runs on a ~200ms interval in `HeroesAscent.cpp`.

## Module map
- `HeroesAscent.cpp` — entry point, ImGui rendering, addon Load/Unload lifecycle, event state machine (LOGIN → LEVEL_UP → LOGOUT, DEAD, MAP_CHANGED, MOUNT_CHANGED, GROUP detection).
- `Network.cpp` — WinHTTP client; endpoints: `/api/status`, `/api/account/register`, `/api/account/check`, `/api/character/update`.
- `ArcIntegration.cpp` — ArcDPS combat callback: hardcoded heal-skill-ID detection, buff-application callback, HP<50% flag, TOME detection (currently disabled — see `list to do.txt`).
- `PlayerData.cpp` — snapshot struct for map/character-state deltas.
- `MumbleLink.cpp` — reads race/identity from Mumble Link.
- `Globals.h/.cpp` — shared state behind `gStateMx`.
- `Localization.cpp` + `src/locales/`, `src/violations/` — UI/violation string loading.
- `src/old/` — deprecated backup code, not part of the active build.

## Open work (from `list to do.txt` + repo state)
- Map-change buff handling (blocked on Nexus API delta clarification, per the TODO file).
- Consumable/booster detection.
- Helper-software compatibility.
- Re-enable/fix TOME detection (currently stubbed; server already has a critical `TOME_USED` EventType waiting for it).

See root `CLAUDE.md` for the ruleset gaps this addon doesn't cover yet, and `Plan/TODO.md` for the prioritized backlog.
