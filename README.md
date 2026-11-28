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

1. **Matching vanilla brightness.** ISL Helper's formula keeps vanilla brightness only at the
   centre of the light (inside the bulb) and then falls off as 1/d², so by half the radius a
   converted light is about 17% as bright as vanilla. That is the "smaller and weaker" look.
   Enderal ISL fits the inverse-square curve to vanilla's `F (1 − (d/r)²)` across the whole
   radius instead (least squares, area-weighted, with CS's edge fade included):
   - source size: `1960 s² = 0.3 r²`
   - intensity: fitted, around `0.36 F r² / 15680`
   - reach: `r + 126` units, so CS's 252-unit edge fade ends on the vanilla radius
   - result: about 1.2× vanilla at the centre, 0.65× at half radius, 0.42× at three quarters,
     then a soft tail past vanilla's hard edge.
2. **Base records** (on data load): every point light is converted this way. Spot lights,
   magic/projectile/explosion/hazard lights, Light Placer bases and already-ISL records are
   left alone.
3. **Placed lights** (every time a light is created): reads the engine's actual radius for that
   reference and its real fade (base + `XLIG` offset), solves again, and writes intensity, size
   and cutoff straight into the NiLight fields CS reads. A detour on the engine's per-frame light
   update keeps the ratio through flicker, pulse and dimming. Nothing is written to forms or
   saves, so it is safe to add or remove mid-playthrough.

## Settings

`Data/SKSE/Plugins/EnderalISL.ini` (restart after editing):

| key | default | |
|---|---|---|
| `intensity` | 1.0 | brightness multiplier on converted lights; reach stays the same |
| `fixPlacedLights` | 1 | per-reference re-solve |

## Log

`Documents/My Games/Enderal Special Edition/SKSE/EnderalISL.log`. Debug builds log every
re-solved reference with its vanilla vs base radius and fade.

## Build

GitHub Actions (`.github/workflows/build.yml`) produces `SKSE/Plugins/EnderalISL.dll`. Locally:
VS 2022, vcpkg with `VCPKG_ROOT` set, then `cmake --preset release && cmake --build --preset release`.

## Credits

Exclusion rules from [ISL Helper SKSE](https://github.com/InTheBottle/SKSE-ISL)
by Bottle (GPL-3.0). Hook IDs from Community Shaders and Light Placer. Licensed GPL-3.0.
