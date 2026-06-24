# HeroesAscentGw2Nexus — Guidelines

@../AGENTS.md

Stack-specific rules for this C++ Nexus addon. Ecosystem-wide rules (sanctioned APIs only, never give competitive advantage, etc., in the imported file above) apply here in full.

## Build
- Visual Studio solution `HeroesAscentGw2Nexus.sln`, MSVC v143 toolset, builds an `x86`/`x64` DLL (`HeroesAscentGw2Nexus.dll`) loaded by Nexus.
- Links `winhttp.lib` for HTTPS networking — don't introduce a second HTTP stack.

## Conventions
- All game data comes from three vendored API surfaces: Nexus API (`src/nexus/`), RTAPI (`src/RTAPI/`), MumbleLink (`src/mumble/`). Don't add new data sources outside these without flagging it — see the sanctioned-data-sources constraint in the root AGENTS.md.
- Global mutable state lives in `Globals.h/.cpp` guarded by `gStateMx`; keep new shared state behind that same mutex rather than inventing a new locking scheme.
- UI is ImGui (vendored in `src/imgui/`); keep it minimal — this is a compliance HUD, not a dashboard. Critical violations should be visually distinct from informational data (per root design philosophy).
- JSON parsing via vendored nlohmann/json (`src/json/`).
- User-facing strings (UI + violation text) are loaded at runtime from `src/locales/*.json` and `src/violations/*.json`, keyed by code, with `en`/`it` locales. New strings go in both files, not inline in code.
- The addon's job stops at detecting and sending raw events (`PlayerEventType`); it must not decide whether something is a violation — that's server-side. `Network.cpp` should only relay, never judge.

## Known tech debt (don't make worse; fix opportunistically)
- Account token is stored in plaintext on disk (`accounttoken` file). Don't add further plaintext secrets; if touching auth storage, prefer fixing this.
- Network response handling uses substring search (e.g. looking for `"result":true`) instead of parsing the JSON response — fragile. Prefer real JSON parsing when touching `Network.cpp`.
- No retry logic on failed POSTs — a dropped event is silently lost.
- Debug probe keys (F7–F9) toggle combat-event logging and appear to be live outside debug builds — gate these behind a debug/feature flag.
- The 100+ entry hardcoded healing-skill-ID list in `ArcIntegration.cpp` needs manual maintenance per GW2 balance patch.
