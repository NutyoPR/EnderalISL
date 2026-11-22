#include "Settings.h"
#include "ISL.h"

namespace isl
{
	namespace
	{
		constexpr auto kPath = "Data/SKSE/Plugins/EnderalISL.ini"sv;

		void WriteDefaults(const Settings& a_s)
		{
			std::ofstream out{ std::string{ kPath } };
			if (!out)
				return;
			out << "; Enderal ISL - restart the game after editing\n"
				   "; Light level at which a light's reach ends. Lower = flatter curve that carries further.\n"
				<< "cutoff=" << a_s.cutoff << '\n'
				<< "; Brightness multiplier for converted regular lights\n"
				<< "intensity=" << a_s.intensity << '\n'
				<< "; Brightness multiplier for converted shadow-casting lights\n"
				<< "shadowBoost=" << a_s.shadowBoost << '\n'
				<< "; Re-solve placed lights that override radius (XRDS) or fade (XLIG) per reference\n"
				<< "fixPlacedLights=" << (a_s.fixPlacedLights ? 1 : 0) << '\n';
		}
	}

	Settings& GetSettings()
	{
		static Settings s;
		return s;
	}

	void Settings::Load()
	{
		std::ifstream in{ std::string{ kPath } };
		if (!in) {
			WriteDefaults(*this);
			return;
		}

		std::string line;
		while (std::getline(in, line)) {
			if (line.empty() || line[0] == ';' || line[0] == '#')
				continue;
			const auto eq = line.find('=');
			if (eq == std::string::npos)
				continue;
			const auto key = line.substr(0, eq);
			const auto val = line.substr(eq + 1);
			try {
				if (key == "cutoff")
					cutoff = std::clamp(std::stof(val), kMinCutoff, kMaxCutoff);
				else if (key == "intensity")
					intensity = std::clamp(std::stof(val), 0.1f, 16.0f);
				else if (key == "shadowBoost")
					shadowBoost = std::clamp(std::stof(val), 0.1f, 32.0f);
				else if (key == "fixPlacedLights")
					fixPlacedLights = val.starts_with('1') || val.starts_with('t');
			} catch (...) {
				logger::warn("Bad ini value: {}", line);
			}
		}
	}

	float Settings::CutoffFor(std::uint32_t a_flags) const
	{
		const float c = IsShadowCaster(a_flags) ? cutoff * kShadowCutoffRatio : cutoff;
		return std::max(c, kMinCutoff);
	}

	float Settings::FactorFor(std::uint32_t a_flags) const
	{
		return IsShadowCaster(a_flags) ? shadowBoost : intensity;
	}
}
