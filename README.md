# Enderal ISL

SKSE plugin that converts lights to Community Shaders' Inverse Square Lighting, built to
replace ISL Helper SKSE on Enderal SE, where many placed lights come out far smaller and dimmer
than vanilla.

**Do not run it alongside ISL Helper SKSE (`SKSE_ISL.dll`).** It detects the helper and turns itself off.

## What was wrong

CS derives an ISL light's reach only from intensity, size and cutoff, so once a base `LIGH` is
converted, a reference's own radius override (`XRDS`) no longer does anything. Enderal's level
design leans on per-reference radius and fade overrides, so those lights fall back to the base
record's small radius. ISL Helper tries to re-solve such references by rewriting their
`ExtraLightData`, but it misses most of them:

- It skips any reference that has an `XLIG` record: the CK stores FOV as an offset (default 0),
  which fails its `fov < 50` "already authored" check.
- It skips persistent references.
- It processes each cell only once per session. A cell that unloads and reloads comes back with
  vanilla extra data and is never processed again.
- It runs on cell attach, so lights whose 3D already exists keep the base solve until reload.
- It reads the `XLIG` fade as a multiplier, but the engine adds it to the base fade
  (xEdit: `Fade 1.35+/-`).
- It writes per-reference size into `XLIG` FOV, but CS reads size from the base record only.

## What this does

1. **Base records** (on data load): the same radius-matched solve as ISL Helper. It keeps vanilla
   peak brightness `F` and reach `r` at cutoff `c`: `s = sqrt(c r² / (1960 (F − c)))`,
   `I = F s² / 8`. Spot lights, magic/projectile/explosion/hazard lights, Light Placer bases and
   already-ISL records are left alone.
2. **Placed lights** (every time a light is created): reads the engine's actual radius for that
   reference and its real fade (base + `XLIG` offset), solves again, and writes intensity, size
   and cutoff straight into the NiLight fields CS reads. A detour on the engine's per-frame light
   update keeps the ratio through flicker, pulse and dimming. Nothing is written to forms or
   saves, so it is safe to add or remove mid-playthrough.

## Settings

`Data/SKSE/Plugins/EnderalISL.ini` (restart after editing):

| key | default | |
|---|---|---|
| `cutoff` | 0.05 | light level where a light's reach ends; shadow casters use 0.44× |
| `intensity` | 1.0 | multiplier on regular converted lights |
| `shadowBoost` | 8.0 | multiplier on shadow-casting converted lights |
| `fixPlacedLights` | 1 | per-reference re-solve (set 0 to compare against plain base conversion) |

## Log

`Documents/My Games/Enderal Special Edition/SKSE/EnderalISL.log`. Debug builds log every
re-solved reference with its vanilla vs base radius and fade.

## Build

GitHub Actions (`.github/workflows/build.yml`) produces `SKSE/Plugins/EnderalISL.dll`. Locally:
VS 2022, vcpkg with `VCPKG_ROOT` set, then `cmake --preset release && cmake --build --preset release`.

## Credits

Conversion math and exclusion rules from [ISL Helper SKSE](https://github.com/InTheBottle/SKSE-ISL)
by Bottle (GPL-3.0). Hook IDs from Community Shaders and Light Placer. Licensed GPL-3.0.
