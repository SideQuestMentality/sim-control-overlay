// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#include <obs.h>
#include <filesystem>
#include <cstring>
#include <string>

// Only scan the isolated plugin directory. Never create a source or publish input.
int wmain(int argc, wchar_t** argv) {
    if (argc != 2 || !obs_startup("en-US", nullptr, nullptr)) return 1;
    std::string bin = std::filesystem::path(argv[1]).generic_u8string() + "/%module%";
    std::string data = bin + "/data";
    obs_runtime_module_info info{{bin.c_str(),data.c_str()}, OBS_MODULE_TYPE_PLUGIN, nullptr};
    obs_module_failure_info failures{};
    obs_load_plugins(&info, &failures);
    auto name = obs_source_get_display_name("control_visualizer_hud");
    bool ok = !failures.count && obs_get_module("sim-control-overlay") &&
              name && !std::strcmp(name,"Sim Control Overlay");
    obs_module_failure_info_free(&failures);
    obs_shutdown();
    return ok ? 0 : 2;
}
