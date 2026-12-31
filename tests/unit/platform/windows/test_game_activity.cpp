#ifdef _WIN32

#include "src/platform/windows/game_activity_policy.h"
#include "src/platform/windows/launch_status_policy.h"

#include <gtest/gtest.h>

#include <array>
#include <chrono>

namespace {
  using platf::game_activity_policy::signal_source_e;
  using platf::game_activity_policy::signal_t;
  using platf::game_activity_policy::visible_window_evidence_t;

  TEST(GameActivity, HighestPriorityPositiveSignalWins) {
    const std::array signals {
      signal_t {signal_source_e::fullscreen_foreground, true, 10, "fallback.exe"},
      signal_t {signal_source_e::tracked_process, true, 20, "tracked.exe"},
      signal_t {signal_source_e::playnite, true, 30, "playnite-game.exe"},
    };

    const auto state = platf::game_activity_policy::reduce_signals(signals);

    EXPECT_TRUE(state.active);
    EXPECT_EQ(state.source, signal_source_e::playnite);
    EXPECT_EQ(state.pid, 30u);
    EXPECT_EQ(state.executable, "playnite-game.exe");
  }

  TEST(GameActivity, RetractingOneSourceLeavesOtherClaimsActive) {
    const std::array signals {
      signal_t {signal_source_e::playnite, false, 0, {}},
      signal_t {signal_source_e::tracked_process, true, 20, "tracked.exe"},
      signal_t {signal_source_e::fullscreen_foreground, true, 10, "fallback.exe"},
    };

    const auto state = platf::game_activity_policy::reduce_signals(signals);

    EXPECT_TRUE(state.active);
    EXPECT_EQ(state.source, signal_source_e::tracked_process);
    EXPECT_EQ(state.executable, "tracked.exe");
  }

  TEST(GameActivity, VisibleFullscreenGameWinsOverDesktopBehindIt) {
    const std::array evidence {
      visible_window_evidence_t {
        .belongs_to_active_app = true,
        .fullscreen_on_capture_display = true,
      },
      visible_window_evidence_t {
        .desktop_ui = true,
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_TRUE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      true
    ));
  }

  TEST(GameActivity, ActiveAppOwnedOverlayAllowsFullscreenGameBelowIt) {
    const std::array evidence {
      visible_window_evidence_t {
        .belongs_to_active_app = true,
      },
      visible_window_evidence_t {
        .belongs_to_active_app = true,
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_TRUE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      true
    ));
  }

  TEST(GameActivity, VisibleDesktopUiBlocksFullscreenGameBelowIt) {
    const std::array evidence {
      visible_window_evidence_t {
        .desktop_ui = true,
      },
      visible_window_evidence_t {
        .belongs_to_active_app = true,
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_FALSE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      true
    ));
  }

  TEST(GameActivity, WindowedGameDoesNotHideDesktopBehindIt) {
    const std::array evidence {
      visible_window_evidence_t {
        .belongs_to_active_app = true,
      },
      visible_window_evidence_t {
        .desktop_ui = true,
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_FALSE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      true
    ));
  }

  TEST(GameActivity, UnrelatedVisibleWindowBlocksFullscreenGameBelowIt) {
    const std::array evidence {
      visible_window_evidence_t {},
      visible_window_evidence_t {
        .belongs_to_active_app = true,
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_FALSE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      true
    ));
  }

  TEST(GameActivity, PassiveCompositorHostAllowsFullscreenGameBelowIt) {
    const std::array evidence {
      visible_window_evidence_t {
        .passive_host = true,
        .fullscreen_on_capture_display = true,
      },
      visible_window_evidence_t {
        .belongs_to_active_app = true,
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_TRUE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      true
    ));
  }

  TEST(GameActivity, NoActivateLayeredToolStyleIsPassive) {
    constexpr std::uintptr_t borderless_visible_popup = 0x94000000;
    constexpr std::uintptr_t layered_noactivate_tool = 0x08080080;

    EXPECT_TRUE(platf::game_activity_policy::passive_compositor_style(
      borderless_visible_popup,
      layered_noactivate_tool
    ));
  }

  TEST(GameActivity, NormalActivatableWindowStyleIsNotPassive) {
    constexpr std::uintptr_t normal_window = 0x14C70000;
    constexpr std::uintptr_t window_edge = 0x00000100;

    EXPECT_FALSE(platf::game_activity_policy::passive_compositor_style(
      normal_window,
      window_edge
    ));
  }

  TEST(GameActivity, DesktopPlaceboSkipsPassiveHostBeforeFullscreenApplication) {
    const std::array evidence {
      visible_window_evidence_t {
        .passive_host = true,
        .fullscreen_on_capture_display = true,
      },
      visible_window_evidence_t {
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_TRUE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      false
    ));
  }

  TEST(GameActivity, DesktopPlaceboRejectsFullscreenShellSurface) {
    const std::array evidence {
      visible_window_evidence_t {
        .desktop_ui = true,
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_FALSE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      false
    ));
  }

  TEST(GameActivity, DesktopPlaceboAcceptsTopmostFullscreenApplication) {
    const std::array evidence {
      visible_window_evidence_t {
        .fullscreen_on_capture_display = true,
      },
    };

    EXPECT_TRUE(platf::game_activity_policy::visible_fullscreen_game_selected(
      evidence,
      false
    ));
  }

  TEST(GameActivity, OwnDisplayTransitionPreservesKnownGameResize) {
    platf::game_activity_policy::foreground_sample_t sample;
    sample.source = "desktop-visible";
    sample.matching_window_seen = true;

    platf::game_activity_policy::foreground_sample_t last_confirmed;
    last_confirmed.fullscreen_on_capture_display = true;

    EXPECT_TRUE(platf::game_activity_policy::preserve_confirmed_game_during_display_transition(
      sample,
      last_confirmed,
      true
    ));
  }

  TEST(GameActivity, OwnDisplayTransitionPreservesIndeterminateComposition) {
    platf::game_activity_policy::foreground_sample_t sample;
    sample.source = "visibility-unknown";

    platf::game_activity_policy::foreground_sample_t last_confirmed;
    last_confirmed.fullscreen_on_capture_display = true;

    EXPECT_TRUE(platf::game_activity_policy::preserve_confirmed_game_during_display_transition(
      sample,
      last_confirmed,
      true
    ));
  }

  TEST(GameActivity, ConfirmedDesktopStillDemotesDuringDisplayTransition) {
    platf::game_activity_policy::foreground_sample_t sample;
    sample.source = "desktop-visible";
    sample.matching_window_seen = false;

    platf::game_activity_policy::foreground_sample_t last_confirmed;
    last_confirmed.fullscreen_on_capture_display = true;

    EXPECT_FALSE(platf::game_activity_policy::preserve_confirmed_game_during_display_transition(
      sample,
      last_confirmed,
      true
    ));
  }

  TEST(GameActivity, OwnDisplayTransitionMinimumHoldPreventsImmediateModeReversal) {
    platf::game_activity_policy::foreground_sample_t sample;
    sample.source = "desktop-visible";

    platf::game_activity_policy::foreground_sample_t last_confirmed;
    last_confirmed.fullscreen_on_capture_display = true;

    EXPECT_TRUE(platf::game_activity_policy::preserve_confirmed_game_during_display_transition(
      sample,
      last_confirmed,
      true,
      true
    ));
  }

  using platf::launch_status_policy::is_playnite_fullscreen_ready;
  using platf::launch_status_policy::is_steam_app_metadata;
  using platf::launch_status_policy::is_transient_launcher_exe;
  using platf::launch_status_policy::launch_blocker_eval_t;
  using platf::launch_status_policy::should_report_launch_blocker;

  TEST(LaunchStatusPolicy, TransientLaunchersAreNeverBlockers) {
    for (const auto *path : {
           "C:\\Users\\maxga\\AppData\\Local\\Playnite\\Playnite.FullscreenApp.exe",
           "C:\\Users\\maxga\\AppData\\Local\\Playnite\\Playnite.DesktopApp.exe",
           "C:\\Program Files\\Apollo\\tools\\playnite-launcher.exe",
           "C:\\Program Files (x86)\\Steam\\steam.exe",
           "C:\\Program Files (x86)\\Steam\\bin\\cef\\cef.win7x64\\steamwebhelper.exe",
           "C:\\Program Files (x86)\\Common Files\\Steam\\steamservice.exe",
           "C:\\Program Files (x86)\\Epic Games\\Launcher\\Portal\\Binaries\\Win64\\EpicWebHelper.exe",
           "C:\\Program Files (x86)\\GOG Galaxy\\GOGGalaxy.exe",
           "C:\\Program Files\\Electronic Arts\\EA Desktop\\EA Desktop\\EALauncher.exe",
           "C:\\Program Files (x86)\\Ubisoft\\Ubisoft Game Launcher\\UbisoftGameLauncher64.exe",
           "C:\\Riot Games\\Riot Client\\RiotClientUX.exe",
         }) {
      EXPECT_TRUE(is_transient_launcher_exe(path)) << path;
      const launch_blocker_eval_t eval {
        .blocker_present = true,
        .blocker_exe = path,
        .blocker_classification = "framed-application",
        .is_pre_launch_window = false,
        .elapsed_ms = 20000,
        .blocker_dwell_ms = 20000,
      };
      EXPECT_FALSE(should_report_launch_blocker(eval)) << path;
    }

    for (const auto *non_transient : {
           "C:\\Windows\\System32\\consent.exe",
           "C:\\Windows\\System32\\WerFault.exe",
           "C:\\Games\\Foo\\CrashReportClient.exe",
           "C:\\Games\\Foo\\UE4PrereqSetup_x64.exe",
           "C:\\Temp\\vc_redist.x64.exe",
         }) {
      EXPECT_FALSE(is_transient_launcher_exe(non_transient)) << non_transient;
    }
  }

  TEST(LaunchStatusPolicy, PreExistingDesktopWindowsAreNeverReportedAsBlockers) {
    for (const auto *exe : {
           "C:\\Program Files\\WindowsApps\\Microsoft.WindowsTerminal\\WindowsTerminal.exe",
           "C:\\Users\\maxga\\AppData\\Local\\Programs\\T3 Code\\T3 Code.exe",
         }) {
      const launch_blocker_eval_t eval {
        .blocker_present = true,
        .blocker_exe = exe,
        .blocker_classification = "framed-application",
        .is_pre_launch_window = true,
        .elapsed_ms = 15000,
        .blocker_dwell_ms = 15000,
      };
      EXPECT_FALSE(should_report_launch_blocker(eval)) << exe;
    }
  }

  TEST(LaunchStatusPolicy, NewFramedWindowRequiresElapsedAndDwellThresholds) {
    launch_blocker_eval_t eval {
      .blocker_present = true,
      .blocker_exe = "C:\\Games\\Launcher\\CustomSetup.exe",
      .blocker_classification = "framed-application",
      .is_pre_launch_window = false,
      .elapsed_ms = 6000,
      .blocker_dwell_ms = 6000,
    };
    EXPECT_FALSE(should_report_launch_blocker(eval));

    eval.elapsed_ms = 10000;
    eval.blocker_dwell_ms = 7999;
    EXPECT_FALSE(should_report_launch_blocker(eval));

    eval.elapsed_ms = 7999;
    eval.blocker_dwell_ms = 8000;
    EXPECT_FALSE(should_report_launch_blocker(eval));

    eval.elapsed_ms = 8000;
    eval.blocker_dwell_ms = 8000;
    EXPECT_TRUE(should_report_launch_blocker(eval));
  }

  TEST(LaunchStatusPolicy, UrgentBlockersAndPreExistingDialogHandling) {
    // consent.exe and werfault.exe report promptly even if flagged pre-launch
    for (const auto *urgent_exe : {
           "C:\\Windows\\System32\\consent.exe",
           "C:\\Windows\\System32\\WerFault.exe",
         }) {
      launch_blocker_eval_t eval {
        .blocker_present = true,
        .blocker_exe = urgent_exe,
        .blocker_classification = "framed-application",
        .is_pre_launch_window = true,
        .elapsed_ms = 1500,
        .blocker_dwell_ms = 500,
      };
      EXPECT_TRUE(should_report_launch_blocker(eval)) << urgent_exe;

      eval.blocker_dwell_ms = 499;
      EXPECT_FALSE(should_report_launch_blocker(eval)) << urgent_exe;
    }

    // New #32770 dialog reports at 2500ms elapsed / 1500ms dwell
    launch_blocker_eval_t dialog {
      .blocker_present = true,
      .blocker_exe = "C:\\Games\\Foo\\Game.exe",
      .blocker_class = "#32770",
      .blocker_classification = "framed-application",
      .is_pre_launch_window = false,
      .elapsed_ms = 2500,
      .blocker_dwell_ms = 1500,
    };
    EXPECT_TRUE(should_report_launch_blocker(dialog));

    dialog.blocker_dwell_ms = 1499;
    EXPECT_FALSE(should_report_launch_blocker(dialog));

    // Pre-existing #32770 dialog is ignored
    dialog.is_pre_launch_window = true;
    dialog.elapsed_ms = 15000;
    dialog.blocker_dwell_ms = 15000;
    EXPECT_FALSE(should_report_launch_blocker(dialog));
  }

  TEST(LaunchStatusPolicy, PlayniteFullscreenReadyAcceptsFramedHighCoverageWindow) {
    EXPECT_TRUE(is_playnite_fullscreen_ready(
      /*fullscreen_on_capture_display=*/false,
      /*shell_window=*/false,
      /*blocker_desktop_ui=*/false,
      /*valid_window=*/false,
      /*foreground_exe=*/"",
      /*blocker_present=*/true,
      /*blocker_exe=*/"C:\\Users\\maxga\\AppData\\Local\\Playnite\\Playnite.FullscreenApp.exe",
      /*blocker_coverage_percent=*/95.0
    ));

    EXPECT_FALSE(is_playnite_fullscreen_ready(
      /*fullscreen_on_capture_display=*/false,
      /*shell_window=*/false,
      /*blocker_desktop_ui=*/false,
      /*valid_window=*/false,
      /*foreground_exe=*/"",
      /*blocker_present=*/true,
      /*blocker_exe=*/"C:\\Users\\maxga\\AppData\\Local\\Playnite\\Playnite.FullscreenApp.exe",
      /*blocker_coverage_percent=*/94.9
    ));

    EXPECT_TRUE(is_playnite_fullscreen_ready(
      /*fullscreen_on_capture_display=*/false,
      /*shell_window=*/false,
      /*blocker_desktop_ui=*/false,
      /*valid_window=*/true,
      /*foreground_exe=*/"C:\\Users\\maxga\\AppData\\Local\\Playnite\\Playnite.FullscreenApp.exe",
      /*blocker_present=*/false,
      /*blocker_exe=*/"",
      /*blocker_coverage_percent=*/0.0
    ));
  }

  TEST(LaunchStatusPolicy, SteamAppMetadataDetection) {
    EXPECT_TRUE(is_steam_app_metadata("cb91dfc9-b977-43bf-8e70-55f46e410fab", "", ""));
    EXPECT_TRUE(is_steam_app_metadata("CB91DFC9-B977-43BF-8E70-55F46E410FAB", "", ""));
    EXPECT_TRUE(is_steam_app_metadata("", "Steam", ""));
    EXPECT_TRUE(is_steam_app_metadata("", "steam", ""));
    EXPECT_TRUE(is_steam_app_metadata("", "", "cmd /c start steam://rungameid/1245620"));
    EXPECT_TRUE(is_steam_app_metadata("", "", "STEAM://rungameid/1245620"));

    // Non-Steam Playnite game (e.g. Project Fantasy)
    EXPECT_FALSE(is_steam_app_metadata("00000000-0000-0000-0000-000000000000", "Playnite", ""));
    EXPECT_FALSE(is_steam_app_metadata("", "Epic", "C:\\Games\\Project Fantasy\\ProjectFantasy.exe"));
    EXPECT_FALSE(is_steam_app_metadata("", "", ""));
  }

}

#endif
