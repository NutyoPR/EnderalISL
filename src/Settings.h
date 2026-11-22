#pragma once

namespace isl
{
	struct Settings
	{
		float cutoff = 0.05f;        // regular-light cutoff; shadow casters use 0.44x of it
		float intensity = 1.0f;      // multiplier on converted regular lights
		float shadowBoost = 8.0f;    // multiplier on converted shadow casters (they get a lower cutoff)
		bool  fixPlacedLights = true;

		void Load();

		float CutoffFor(std::uint32_t a_flags) const;
		float FactorFor(std::uint32_t a_flags) const;
	};

	Settings& GetSettings();
}
