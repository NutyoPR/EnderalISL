#include "Settings.h"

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
				<< "; Brightness multiplier on converted lights (1 = matches vanilla)\n"
				<< "intensity=" << a_s.intensity << '\n'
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
				if (key == "intensity")
					intensity = std::clamp(std::stof(val), 0.05f, 16.0f);
				else if (key == "fixPlacedLights")
					fixPlacedLights = val.starts_with('1') || val.starts_with('t');
			} catch (...) {
				logger::warn("Bad ini value: {}", line);
			}
		}
	}
}
