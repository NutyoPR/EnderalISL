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

	inline constexpr float kSizeConstant = 1960.0f;  // 0.5 * 0.8 * 70^2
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

	// CS shader: B(d) = 4 * fade * 3920 / (d^2 + 1960 s^2) * smoothstep fade over the last min(252, R) units,
	// with reach R^2 = 15680 fade / c - 1960 s^2.  Vanilla: B(d) = F (1 - (d/r)^2).
	inline constexpr float kFadeZone = 4.5f * 0.8f * 70.0f;  // CS FadeZoneBase
	inline constexpr float kSoftness = 0.3f;                // source size: 1960 s^2 = kSoftness r^2

	// Least-squares brightness scale `a` (B = a F r^2 / (d^2 + k)) against the vanilla curve,
	// area-weighted, including CS's edge fade.
	inline float FitScale(float a_radius, float a_reach, float a_k)
	{
		constexpr int N = 128;
		const float   zone = std::min(kFadeZone, a_reach);
		double        num = 0.0, den = 0.0;
		for (int i = 0; i < N; ++i) {
			const float d = a_reach * (i + 0.5f) / N;
			const float x = d / a_radius;
			const float v = std::max(0.0f, 1.0f - x * x);
			const float t = std::clamp((a_reach - d) / zone, 0.0f, 1.0f);
			const float g = t * t * (3.0f - 2.0f * t) * a_radius * a_radius / (d * d + a_k);
			num += d * g * v;
			den += d * g * g;
		}
		return den > 0.0 ? static_cast<float>(num / den) : 0.0f;
	}

	// Inverse-square light matching vanilla brightness across its radius.
	// Reach is pushed out by half a fade zone so CS's edge fade lands on the vanilla radius
	// instead of eating the whole light.
	inline bool Solve(float a_fade, float a_radius, float a_multiplier, Params& a_out)
	{
		if (a_fade <= 0.0f || a_radius <= 0.0f)
			return false;
		const float reach = a_radius + 0.5f * kFadeZone;
		const float size = std::min(a_radius * std::sqrt(kSoftness / kSizeConstant), kMaxSize);
		const float k = kSizeConstant * size * size;
		const float A = FitScale(a_radius, reach, k) * a_fade * a_radius * a_radius * a_multiplier;
		if (!std::isfinite(A) || A <= 0.0f)
			return false;
		float cutoff = A / (reach * reach + k);
		if (std::fabs(cutoff - 1.0f) < 1e-4f)  // exactly 1.0 means "unset" to CS
			cutoff = 0.9999f;
		a_out = { A / 15680.0f, size, cutoff };
		return true;
	}

	constexpr bool IsShadowCaster(std::uint32_t a_flags) { return (a_flags & kFlagShadowMask) != 0; }
	constexpr bool IsSpot(std::uint32_t a_flags) { return (a_flags & kFlagSpotMask) != 0; }
	constexpr bool IsISL(std::uint32_t a_flags) { return (a_flags & kFlagInverseSquare) != 0; }
}
