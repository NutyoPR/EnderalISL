#pragma once

// Shared definitions for the Community Shaders "Inverse Square Lighting" contract.
// Everything here mirrors CS source (src/Features/InverseSquareLighting*), not guesses.

namespace isl
{
	// LIGH DATA flag bits.
	inline constexpr std::uint32_t kFlagInverseSquare = 0x00004000;  // CS TES_LIGHT_FLAGS_EXT::kInverseSquare
	inline constexpr std::uint32_t kFlagShadowMask = 0x00001C00;     // spot/hemi/omni shadow
	inline constexpr std::uint32_t kFlagSpotMask = 0x00000600;       // spotlight | spot shadow

	// CS LightLimitFix::LightFlags
	inline constexpr std::uint32_t kRuntimeInitialised = 1u << 8;
	inline constexpr std::uint32_t kRuntimeInverseSquare = 1u << 10;

	// CS: radius^2 = 1960 * s^2 * (F - c) / c when intensity = 4 * fade and fade = F * s^2 / 8.
	inline constexpr float kSizeConstant = 1960.0f;
	inline constexpr float kDefaultCutoff = 0.05f;
	inline constexpr float kShadowCutoffRatio = 0.022f / 0.05f;
	inline constexpr float kMinCutoff = 0.01f;   // CS clamps to [0.01, 1]; exactly 1.0 means "unset"
	inline constexpr float kMaxCutoff = 0.30f;
	inline constexpr float kMaxSize = 49.99f;    // CS treats FOV >= 50 as "no size" (sqrt 2)

	// Overlay CS writes over NiLight::LIGHT_RUNTIME_DATA (ISLCommon::RuntimeLightDataExt).
	struct RuntimeExt
	{
		std::uint32_t flags;           // 00 (was ambient.r)
		float         cutoffOverride;  // 04
		RE::FormID    lighFormID;      // 08
		RE::NiColor   diffuse;         // 0C
		float         radius;          // 18
		float         pad1C;           // 1C
		float         size;            // 20
		float         fade;            // 24
		std::uint32_t unk28;           // 28
	};
	static_assert(sizeof(RuntimeExt) == sizeof(RE::NiLight::LIGHT_RUNTIME_DATA));

	inline RuntimeExt* Ext(RE::NiLight* a_light)
	{
		return reinterpret_cast<RuntimeExt*>(&a_light->GetLightRuntimeData());
	}

	struct Params
	{
		float intensity;  // fade to feed CS
		float size;
		float cutoff;
	};

	// Radius-matched conversion (same solve as ISL Helper SKSE, credit: Bottle).
	// Keeps vanilla peak brightness F and vanilla reach r at cutoff c.
	inline bool Solve(float a_fade, float a_radius, float a_cutoff, Params& a_out)
	{
		if (a_radius <= 0.0f || a_cutoff <= 0.0f || a_fade - a_cutoff < 0.001f)
			return false;
		const float s2 = (a_cutoff * a_radius * a_radius) / (kSizeConstant * (a_fade - a_cutoff));
		const float s = std::sqrt(s2);
		if (!std::isfinite(s) || s <= 0.0f || s >= kMaxSize)
			return false;
		a_out = { a_fade * s2 / 8.0f, s, a_cutoff };
		return std::isfinite(a_out.intensity);
	}

	constexpr bool IsShadowCaster(std::uint32_t a_flags) { return (a_flags & kFlagShadowMask) != 0; }
	constexpr bool IsSpot(std::uint32_t a_flags) { return (a_flags & kFlagSpotMask) != 0; }
	constexpr bool IsISL(std::uint32_t a_flags) { return (a_flags & kFlagInverseSquare) != 0; }
}
