#pragma once

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include <Windows.h>
#include <detours/detours.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

namespace logger = SKSE::log;
using namespace std::literals;
