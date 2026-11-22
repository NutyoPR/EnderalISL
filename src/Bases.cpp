#include "Bases.h"
#include "ISL.h"
#include "Settings.h"

namespace isl
{
	namespace
	{
		std::unordered_map<RE::FormID, BaseInfo> g_bases;

		bool ContainsNoCase(std::string_view a_text, std::string_view a_needle)
		{
			const auto it = std::search(a_text.begin(), a_text.end(), a_needle.begin(), a_needle.end(),
				[](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); });
			return it != a_text.end();
		}

		// Decorative bulbs that particle-light packs and CS's own editor handle (same list as ISL Helper).
		bool IsExcludedEditorID(std::string_view a_id)
		{
			return ContainsNoCase(a_id, "glowfill") || ContainsNoCase(a_id, "window") || ContainsNoCase(a_id, "sun") ||
			       (a_id.size() >= 2 && ContainsNoCase(a_id.substr(0, 2), "fx") && ContainsNoCase(a_id, "light")) ||
			       ContainsNoCase(a_id, "defaultgreen");
		}

		void Add(std::unordered_set<RE::FormID>& a_set, const RE::TESObjectLIGH* a_light)
		{
			if (a_light)
				a_set.insert(a_light->formID);
		}

		void AddExplosion(std::unordered_set<RE::FormID>& a_set, const RE::BGSExplosion* a_expl)
		{
			if (a_expl)
				Add(a_set, a_expl->data.light);
		}

		void AddProjectile(std::unordered_set<RE::FormID>& a_set, const RE::BGSProjectile* a_proj)
		{
			if (!a_proj)
				return;
			Add(a_set, a_proj->data.light);
			Add(a_set, a_proj->data.muzzleFlashLight);
			AddExplosion(a_set, a_proj->data.explosionType);
		}

		// Lights spawned by spells, projectiles, explosions, hazards: not placed lighting, leave linear.
		void CollectDynamicFX(RE::TESDataHandler* a_dh, std::unordered_set<RE::FormID>& a_out)
		{
			for (auto* mgef : a_dh->GetFormArray<RE::EffectSetting>()) {
				if (!mgef)
					continue;
				Add(a_out, mgef->data.light);
				AddProjectile(a_out, mgef->data.projectileBase);
				AddExplosion(a_out, mgef->data.explosion);
			}
			for (auto* proj : a_dh->GetFormArray<RE::BGSProjectile>())
				AddProjectile(a_out, proj);
			for (auto* expl : a_dh->GetFormArray<RE::BGSExplosion>())
				AddExplosion(a_out, expl);
			for (auto* hazard : a_dh->GetFormArray<RE::BGSHazard>()) {
				if (hazard)
					Add(a_out, hazard->data.light);
			}

			const auto& [map, lock] = RE::TESForm::GetAllFormsByEditorID();
			const RE::BSReadLockGuard guard{ lock };
			if (!map)
				return;
			for (const auto& [edid, form] : *map) {
				if (auto* ligh = form ? form->As<RE::TESObjectLIGH>() : nullptr; ligh && IsExcludedEditorID(edid.c_str()))
					a_out.insert(ligh->formID);
			}
		}

		// Light Placer bases: LP drives those NiLights itself, mutating the base would double-apply.
		void CollectLightPlacer(std::unordered_set<RE::FormID>& a_out)
		{
			namespace fs = std::filesystem;
			const fs::path root{ "Data/LightPlacer" };
			std::error_code ec;
			if (!fs::is_directory(root, ec))
				return;

			static const std::regex re{ R"re("light"\s*:\s*"([^"]+)")re" };
			for (auto it = fs::recursive_directory_iterator(root, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
				if (!it->is_regular_file(ec) || it->path().extension() != ".json")
					continue;
				std::ifstream f(it->path());
				std::stringstream ss;
				ss << f.rdbuf();
				const auto buf = ss.str();
				for (std::sregex_iterator m{ buf.begin(), buf.end(), re }, end; m != end; ++m) {
					const std::string value = (*m)[1].str();
					std::size_t       start = 0;
					while (start <= value.size()) {
						const auto bar = value.find('|', start);
						const auto stop = bar == std::string::npos ? value.size() : bar;
						const auto edid = value.substr(start, stop - start);
						start = stop + 1;
						if (auto* form = edid.empty() ? nullptr : RE::TESForm::LookupByEditorID(edid); form && form->Is(RE::FormType::Light))
							a_out.insert(form->GetFormID());
					}
				}
			}
		}
	}

	void ConvertBases()
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh)
			return;

		std::unordered_set<RE::FormID> excluded;
		CollectDynamicFX(dh, excluded);
		const auto fxCount = excluded.size();
		CollectLightPlacer(excluded);
		const auto lpCount = excluded.size() - fxCount;

		const auto& s = GetSettings();
		std::uint32_t converted = 0, foreign = 0, spot = 0, skipped = 0, unsolvable = 0;

		for (auto* ligh : dh->GetFormArray<RE::TESObjectLIGH>()) {
			if (!ligh)
				continue;
			const auto flags = ligh->data.flags.underlying();
			if (IsSpot(flags)) {
				++spot;
				continue;
			}
			if (IsISL(flags)) {  // authored ISL from another mod: respect it
				++foreign;
				continue;
			}
			if (excluded.contains(ligh->formID)) {
				++skipped;
				continue;
			}

			const float F = ligh->fade;
			const float r = static_cast<float>(ligh->data.radius);
			Params p{};
			if (!Solve(F, r, s.CutoffFor(flags), p)) {
				++unsolvable;
				continue;
			}

			g_bases.emplace(ligh->formID, BaseInfo{ F, r });
			ligh->fade = p.intensity * s.FactorFor(flags);
			ligh->data.fov = p.size;
			ligh->data.fallofExponent = p.cutoff;
			ligh->data.flags.set(static_cast<RE::TES_LIGHT_FLAGS>(kFlagInverseSquare));
			++converted;
		}

		logger::info("LIGH pass: converted={} alreadyISL={} spot={} excluded={} (fx/edid={}, LightPlacer={}) unsolvable={}",
			converted, foreign, spot, skipped, fxCount, lpCount, unsolvable);
	}

	const BaseInfo* FindBase(RE::FormID a_id)
	{
		const auto it = g_bases.find(a_id);
		return it != g_bases.end() ? &it->second : nullptr;
	}
}
