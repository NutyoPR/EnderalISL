#include "PlacedLights.h"
#include "Bases.h"
#include "ISL.h"
#include "Settings.h"

// Why this exists
// ---------------
// CS computes an ISL light's reach purely from intensity, size and cutoff, so a reference's own
// radius override (XRDS) is ignored once its base is converted. ISL Helper tries to compensate
// by rewriting ExtraLightData per reference, but:
//   * it skips every ref that has an XLIG record (CK stores FOV as an offset, default 0, which
//     fails its `fov < 50` check), every persistent ref and every cell it has seen once this
//     session (a re-loaded cell comes back with vanilla extra data and is never redone);
//   * it reads the XLIG fade as a multiplier while the engine adds it ("Fade 1.35+/-");
//   * it can run after a cell's lights already exist.
// Every one of those leaves the light with the base record's solve: base radius, base fade.
// Placed lights with a bigger radius than their base end up far smaller and dimmer.
//
// Here the solve happens on the NiLight itself, every time one is created, from the engine's
// own radius and the ref's real fade. Nothing is written to forms or saves.

namespace isl
{
	namespace
	{
		struct Entry
		{
			RE::FormID refID;
			RE::FormID baseID;
			float      size;
			float      cutoff;
			float      intensity;  // target unmodulated fade
			float      scale;      // target / engine's unmodulated fade, 0 = write absolute
			float      lastFade;   // what we last wrote, to never rescale our own value
		};

		std::mutex                              g_lock;
		std::unordered_map<RE::NiLight*, Entry> g_entries;
		std::atomic<std::uint32_t>              g_corrected{ 0 };

		float FadeOffset(RE::TESObjectREFR* a_ref)
		{
			const auto* xlig = a_ref->extraList.GetByType<RE::ExtraLightData>();
			return xlig ? xlig->data.fade : 0.0f;  // additive in the engine
		}

		float DataRadius(const RE::TESObjectLIGH* a_ligh, RE::TESObjectREFR* a_ref)
		{
			const auto* xrds = a_ref->extraList.GetByType<RE::ExtraRadius>();
			return xrds && xrds->radius > 0.0f ? xrds->radius : static_cast<float>(a_ligh->data.radius);
		}

		// Returns false when the ref uses its base unchanged (the base solve is already right).
		bool SolveRef(const RE::TESObjectLIGH* a_ligh, const BaseInfo& a_base, float a_fadeOffset, float a_radius, Entry& a_out)
		{
			if (a_fadeOffset == 0.0f && std::fabs(a_radius - a_base.radius) < 0.5f)
				return false;

			const auto& s = GetSettings();
			const auto  flags = a_ligh->data.flags.underlying();
			const float F = a_base.fade + a_fadeOffset;

			Params p{};
			if (Solve(F, a_radius, s.CutoffFor(flags), p)) {
				a_out.intensity = p.intensity * s.FactorFor(flags);
				a_out.size = p.size;
				a_out.cutoff = p.cutoff;
			} else {
				// F at or below the cutoff (a dimmed ref) or a degenerate size: keep the base shape,
				// scale brightness by the vanilla fade ratio.
				a_out.intensity = F > 0.0f ? a_ligh->fade * (F / a_base.fade) : 0.0f;
				a_out.size = a_ligh->data.fov;
				a_out.cutoff = a_ligh->data.fallofExponent;
			}
			return true;
		}

		void WriteShape(RE::NiLight* a_light, const Entry& a_e)
		{
			auto* ext = Ext(a_light);
			ext->flags |= kRuntimeInitialised | kRuntimeInverseSquare;
			ext->size = a_e.size;
			ext->cutoffOverride = a_e.cutoff;
		}

		void OnCreated(RE::TESObjectLIGH* a_ligh, RE::TESObjectREFR* a_ref, RE::NiLight* a_light)
		{
			const auto* base = FindBase(a_ligh->formID);
			if (!base)
				return;

			// Freshly created: radius.x is still the engine's (CS only overwrites it while rendering).
			auto&       rd = a_light->GetLightRuntimeData();
			const float radius = rd.radius.x > 0.0f ? rd.radius.x : DataRadius(a_ligh, a_ref);

			Entry e{ a_ref->formID, a_ligh->formID };
			const bool needed = SolveRef(a_ligh, *base, FadeOffset(a_ref), radius, e);

			std::scoped_lock lk{ g_lock };
			if (!needed) {
				g_entries.erase(a_light);
				return;
			}

			e.scale = rd.fade > 1e-6f ? e.intensity / rd.fade : 0.0f;
			e.lastFade = e.intensity;
			rd.fade = e.intensity;
			WriteShape(a_light, e);

			if (g_entries.size() > 16384)
				g_entries.clear();
			g_entries.insert_or_assign(a_light, e);
			++g_corrected;

			logger::debug("ref {:08X} base {:08X}: r={:.0f} (base {:.0f}) F={:.3f} (base {:.3f}) -> I={:.2f} s={:.3f} c={:.3f}",
				a_ref->formID, a_ligh->formID, radius, base->radius, base->fade + FadeOffset(a_ref), base->fade,
				e.intensity, e.size, e.cutoff);
		}

		void OnUpdated(RE::TESObjectLIGH* a_ligh, RE::TESObjectREFR* a_ref, RE::NiLight* a_light)
		{
			std::scoped_lock lk{ g_lock };
			const auto       it = g_entries.find(a_light);
			if (it == g_entries.end())
				return;

			auto& e = it->second;
			if (e.refID != a_ref->formID || e.baseID != a_ligh->formID) {  // address reused by another light
				g_entries.erase(it);
				return;
			}

			// CS re-reads size/cutoff every frame; keep ours even if CS's creation hook ran after ours.
			WriteShape(a_light, e);

			// The engine rewrites fade for flicker/pulse/dimming from its own base value.
			auto& fade = a_light->GetLightRuntimeData().fade;
			if (fade != e.lastFade) {
				fade = e.scale > 0.0f ? fade * e.scale : e.intensity;
				e.lastFade = fade;
			}
		}

		struct CreatePointLight
		{
			static RE::NiPointLight* thunk(RE::TESObjectLIGH* a_ligh, RE::TESObjectREFR* a_ref, RE::NiAVObject* a_root,
				bool a_forceDynamic, bool a_useLightRadius, bool a_affectRequesterOnly)
			{
				auto* light = func(a_ligh, a_ref, a_root, a_forceDynamic, a_useLightRadius, a_affectRequesterOnly);
				if (light && a_ligh && a_ref)
					OnCreated(a_ligh, a_ref, light);
				return light;
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		struct UpdateLight
		{
			static void thunk(RE::TESObjectLIGH* a_ligh, const RE::NiPointer<RE::NiPointLight>& a_light, RE::TESObjectREFR* a_ref, float a_wantDimmer)
			{
				func(a_ligh, a_light, a_ref, a_wantDimmer);
				if (a_ligh && a_ref && a_light && FindBase(a_ligh->formID))
					OnUpdated(a_ligh, a_ref, a_light.get());
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		template <class T>
		bool Detour(REL::RelocationID a_id, const char* a_name)
		{
			T::func = a_id.address();
			DetourTransactionBegin();
			DetourUpdateThread(GetCurrentThread());
			DetourAttach(reinterpret_cast<PVOID*>(&T::func), reinterpret_cast<PVOID>(T::thunk));
			const auto err = DetourTransactionCommit();
			if (err != NO_ERROR)
				logger::error("Failed to detour {} (error {})", a_name, err);
			return err == NO_ERROR;
		}
	}

	void InstallPlacedLightHooks()
	{
		// IDs: CreatePointLight from Community Shaders, UpdateLight from Light Placer.
		const bool ok = Detour<CreatePointLight>(REL::RelocationID(17208, 17610), "CreatePointLight") &&
		                Detour<UpdateLight>(REL::RelocationID(17212, 17614), "UpdateLight");
		logger::info("Placed-light hooks {}", ok ? "installed" : "FAILED");
	}

	std::uint32_t CorrectedCount()
	{
		return g_corrected.load();
	}
}
