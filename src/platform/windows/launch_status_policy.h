/**
 * @file src/platform/windows/launch_status_policy.h
 * @brief Pure, unit-testable launch status and blocker evaluation policy helpers.
 */
#pragma once

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

namespace platf::launch_status_policy {

  inline std::string to_lower_ascii(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
      return static_cast<char>(std::tolower(c));
    });
    return out;
  }

  inline std::string basename_lower(std::string_view path) {
    const auto pos = path.find_last_of("\\/");
    const auto name = pos == std::string_view::npos ? path : path.substr(pos + 1);
    return to_lower_ascii(name);
  }

  inline bool is_transient_launcher_exe(std::string_view path) {
    const auto name = basename_lower(path);
    return name == "steam.exe" ||
           name == "steamwebhelper.exe" ||
           name == "steamservice.exe" ||
           name == "playnite.desktopapp.exe" ||
           name == "playnite.fullscreenapp.exe" ||
           name == "playnite-launcher.exe" ||
           name == "epicgameslauncher.exe" ||
           name == "epicwebhelper.exe" ||
           name == "eadesktop.exe" ||
           name == "eabackgroundservice.exe" ||
           name == "ealauncher.exe" ||
           name == "link2ea.exe" ||
           name == "upc.exe" ||
           name == "ubisoftconnect.exe" ||
           name == "uplaywebcore.exe" ||
           name == "ubisoftgamelauncher.exe" ||
           name == "ubisoftgamelauncher64.exe" ||
           name == "galaxyclient.exe" ||
           name == "goggalaxy.exe" ||
           name == "galaxyclienthelper.exe" ||
           name == "battle.net.exe" ||
           name == "rockstarlauncher.exe" ||
           name == "rockstarservice.exe" ||
           name == "socialclubhelper.exe" ||
           name == "xboxapp.exe" ||
           name == "gamingservices.exe" ||
           name == "riotclientservices.exe" ||
           name == "riotclientux.exe" ||
           name == "riotclientuxrender.exe" ||
           name == "launcherpatcher.exe" ||
           name == "easyanticheat.exe" ||
           name == "easyanticheat_eos.exe" ||
           name == "start_protected_game.exe" ||
           name == "beservice.exe" ||
           name == "belauncher.exe";
  }

  inline bool is_always_urgent_blocker_exe(std::string_view path) {
    const auto name = basename_lower(path);
    return name == "consent.exe" || name == "werfault.exe";
  }

  inline bool is_urgent_blocker_window(
    std::string_view blocker_exe,
    std::string_view blocker_class
  ) {
    return is_always_urgent_blocker_exe(blocker_exe) || blocker_class == "#32770";
  }

  inline bool is_steam_app_metadata(
    std::string_view playnite_plugin_id,
    std::string_view playnite_plugin_name,
    std::string_view cmd
  ) {
    if (to_lower_ascii(playnite_plugin_id) == "cb91dfc9-b977-43bf-8e70-55f46e410fab") {
      return true;
    }
    if (to_lower_ascii(playnite_plugin_name) == "steam") {
      return true;
    }
    return to_lower_ascii(cmd).find("steam://") != std::string::npos;
  }

  inline std::uint64_t make_launch_token(
    int app_id,
    std::chrono::steady_clock::time_point launch_started_at
  ) {
    const auto launch_epoch_ms = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
        launch_started_at.time_since_epoch()
      ).count()
    );
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(app_id)) << 32) ^
           (launch_epoch_ms & 0xFFFFFFFFULL);
  }

  struct launch_blocker_eval_t {
    bool blocker_present {false};
    bool blocker_desktop_ui {false};
    bool blocker_passive_overlay {false};
    std::string_view blocker_exe;
    std::string_view blocker_class;
    std::string_view blocker_classification;
    bool is_pre_launch_window {false};
    std::int64_t elapsed_ms {0};
    std::int64_t blocker_dwell_ms {0};
  };

  inline bool should_report_launch_blocker(const launch_blocker_eval_t &in) {
    if (!in.blocker_present ||
        in.blocker_desktop_ui ||
        in.blocker_passive_overlay ||
        is_transient_launcher_exe(in.blocker_exe)) {
      return false;
    }

    const bool always_urgent = is_always_urgent_blocker_exe(in.blocker_exe);
    const bool urgent = is_urgent_blocker_window(in.blocker_exe, in.blocker_class);

    if (in.is_pre_launch_window && !always_urgent) {
      return false;
    }
    if (always_urgent) {
      return in.elapsed_ms >= 1500 && in.blocker_dwell_ms >= 500;
    }
    if (urgent) {
      return in.elapsed_ms >= 2500 && in.blocker_dwell_ms >= 1500;
    }
    if (in.blocker_classification == "framed-application") {
      return in.elapsed_ms >= 8000 && in.blocker_dwell_ms >= 8000;
    }
    return false;
  }

  inline bool is_playnite_fullscreen_ready(
    bool fullscreen_on_capture_display,
    bool shell_window,
    bool blocker_desktop_ui,
    bool valid_window,
    std::string_view foreground_exe,
    bool blocker_present,
    std::string_view blocker_exe,
    double blocker_coverage_percent
  ) {
    if (fullscreen_on_capture_display && !shell_window && !blocker_desktop_ui) {
      return true;
    }
    if (basename_lower(foreground_exe) == "playnite.fullscreenapp.exe" && valid_window) {
      return true;
    }
    if (basename_lower(blocker_exe) == "playnite.fullscreenapp.exe" &&
        blocker_present &&
        blocker_coverage_percent >= 95.0) {
      return true;
    }
    return false;
  }

}  // namespace platf::launch_status_policy
