#include "Bases.h"
#include "PlacedLights.h"
#include "Settings.h"

namespace
{
	bool g_active = true;

	void InitLogger()
	{
		auto path = SKSE::log::log_directory();
		if (!path)
			return;
		*path /= "EnderalISL.log";
		auto log = std::make_shared<spdlog::logger>("global", std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true));
#ifndef NDEBUG
		log->set_level(spdlog::level::debug);
#else
		log->set_level(spdlog::level::info);
#endif
		log->flush_on(spdlog::level::debug);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%H:%M:%S.%e] [%l] %v");
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kPostPostLoad:
			// Both would convert the same records and fight over per-reference data.
			if (GetModuleHandleW(L"SKSE_ISL.dll")) {
				g_active = false;
				logger::error("ISL Helper SKSE (SKSE_ISL.dll) is loaded - Enderal ISL replaces it. Disable one of them. Enderal ISL is inactive.");
			}
			break;
		case SKSE::MessagingInterface::kDataLoaded:
			if (!g_active) {
				RE::DebugMessageBox("Enderal ISL: disable ISL Helper SKSE, Enderal ISL replaces it. Enderal ISL is inactive this session.");
				return;
			}
			isl::GetSettings().Load();
			isl::ConvertBases();
			// After CS's kPostPostLoad detours, so ours wraps theirs.
			if (isl::GetSettings().fixPlacedLights)
				isl::InstallPlacedLightHooks();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
			if (g_active)
				logger::info("Save loaded; placed lights re-solved so far: {}", isl::CorrectedCount());
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	InitLogger();
	logger::info("Enderal ISL {} loading", SKSE::PluginDeclaration::GetSingleton()->GetVersion().string());
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}

SKSEPluginInfo(
	.Version = { 1, 0, 0, 0 },
	.Name = "EnderalISL",
	.Author = "Nutman",
	.StructCompatibility = SKSE::StructCompatibility::Independent,
	.RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary)
