#pragma once

namespace isl
{
	struct Settings
	{
		float intensity = 1.0f;  // brightness multiplier on every converted light
		bool  fixPlacedLights = true;

		void Load();
	};

	Settings& GetSettings();
}
