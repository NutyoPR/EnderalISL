#pragma once

namespace isl
{
	// Detours light creation and the per-frame light update so placed references that override
	// radius (XRDS) or fade (XLIG) get their own ISL solve, written straight into what CS reads.
	// Must run after Community Shaders installs its CreatePointLight detour (kPostPostLoad).
	void InstallPlacedLightHooks();

	// Number of placed-light NiLights re-solved so far.
	std::uint32_t CorrectedCount();
}
