cmake_minimum_required(VERSION 3.10)
project(Blackjack2 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Enable testing
enable_testing()

add_executable(Blackjack2)

# Include directories
target_include_directories(Blackjack2 PRIVATE include)

# ==================== SFML Configuration ====================

# Detect build environment
if(DEFINED ENV{GITHUB_ACTIONS})
    message(STATUS "=== GitHub Actions build detected ===")
    set(GITHUB_BUILD ON)
elseif(CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg")
    message(STATUS "=== vcpkg toolchain detected (local) ===")
    set(GITHUB_BUILD OFF)
else()
    message(STATUS "=== Standard local build (no vcpkg) ===")
    set(GITHUB_BUILD OFF)
endif()

if(GITHUB_BUILD OR CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg")
    # --- vcpkg-based build (GitHub Actions or local vcpkg) ---

    # vcpkg defaults to dynamic linking; don't force static
    set(SFML_STATIC_LIBRARIES OFF CACHE BOOL "Use static SFML" FORCE)
    message(STATUS "SFML_STATIC_LIBRARIES = OFF (vcpkg dynamic)")

    # Find SFML via vcpkg (toolchain handles paths)
    # Use minimum version requirement instead of exact match for flexibility
    find_package(SFML 3.0 REQUIRED COMPONENTS Graphics Window System Audio Network)
    if(NOT SFML_FOUND)
        message(FATAL_ERROR "SFML not found via vcpkg toolchain. Check vcpkg install step.")
    endif()

    message(STATUS "SFML version: ${SFML_VERSION}")
    message(STATUS "SFML libraries: ${SFML_LIBRARIES}")
    target_link_libraries(Blackjack2 PRIVATE
        SFML::Graphics SFML::Window SFML::System SFML::Audio SFML::Network
    )

elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # --- Cross-compiling to Windows with MinGW (manual SFML_ROOT) ---

    message(STATUS "Cross-compiling for Windows with MinGW")
    option(SFML_STATIC_LIBRARIES "Use static SFML libraries" ON)

    if(NOT DEFINED SFML_ROOT)
        message(FATAL_ERROR "SFML_ROOT must be set when cross-compiling with MinGW")
    endif()

    target_include_directories(Blackjack2 PRIVATE ${SFML_ROOT}/include)
    target_link_directories(Blackjack2 PRIVATE ${SFML_ROOT}/lib)
    target_link_libraries(Blackjack2 PRIVATE
        sfml-graphics sfml-window sfml-system sfml-audio sfml-network
    )

else()
    # --- Standard local build (Linux/macOS/Windows native) ---

    option(SFML_STATIC_LIBRARIES "Use static SFML libraries" ON)
    message(STATUS "SFML_STATIC_LIBRARIES = ${SFML_STATIC_LIBRARIES}")

    find_package(SFML 3.0 REQUIRED COMPONENTS Graphics Window System Audio Network)
    target_link_libraries(Blackjack2 PRIVATE
        SFML::Graphics SFML::Window SFML::System SFML::Audio SFML::Network
    )
endif()

# ==================== Sources ====================

# Sources
target_sources(Blackjack2 PRIVATE
    main.cpp
    src/Card.cpp
    src/Deck.cpp
    src/Game.cpp
    src/BettingHandler.cpp
    # B4b: the Simulator module (IDEAS.md #2) -- N headless Games behind the BetPolicy seam,
    # seeded, chunked, one worker thread. Pure module: no window type, no graphics-library type,
    # so it links into both targets unchanged. Registered in BOTH source lists: an unregistered
    # TU is not built.
    src/Simulator.cpp
    # B4a: the BetPolicy seam (Flat / Kelly / RekoRamp / BasicStrategyNoCount + the separate StrategyPolicy axis).
    # Pure module -- no SFML, no Game&, no RNG -- so it links into both targets unchanged.
    src/BetPolicy.cpp
    src/BasicStrategy.cpp
    # B4c: the Simulation Lab's pure surface helper (rows, series, geometry — no window, no Game&).
    # Rule 7: the screen and the test read the same rows, so the helper is a link unit, not inline
    # draw code. Registered in BOTH source lists: an unregistered TU looks like coverage and is nothing.
    src/SimLabSurface.cpp
    src/Graphics.cpp
    src/Hand.cpp
    src/Player.cpp
    src/PlayerProfile.cpp
    src/HUD.cpp
    src/StatBox.cpp
    src/FontManager.cpp
    src/Replay.cpp
    src/ReplayView.cpp
    src/GameRenderer.cpp
    src/InputHandler.cpp
    src/Logger.cpp
    src/SoundManager.cpp
    src/SideBet.cpp
    src/StrategyTrainer.cpp
    # B5b: the practice drill's own scoring module (IDEAS.md #8: the bet-to-edge drill).
    # An unregistered TU looks like coverage and is nothing -- register it in BOTH lists.
    src/DrillScorer.cpp
    src/Tournament.cpp
    src/Achievement.cpp
    src/GameRules.cpp
    src/StatsDashboard.cpp
    src/AchievementFeeder.cpp
    src/HandEvaluator.cpp
    src/RoundDealer.cpp
    src/RoundEngine.cpp
    # B6b (IDEAS.md #7): the toast queue with a real lifetime -- an unregistered TU is not built.
    src/ToastQueue.cpp
    src/SessionLifecycle.cpp
    src/DailyChallenge.cpp
    src/ChartPrimitives.cpp
    src/ShoeCode.cpp
    src/ShoeImport.cpp
    src/ActionEV.cpp
    src/ShoeShare.cpp
    src/DecisionFork.cpp
    # B6a: the challenge module's own TUs (IDEAS.md #7) -- the app's source list.
    src/Challenge.cpp
    src/ChallengeManager.cpp
    # D0b: the shared on-screen editable-value control (the app's source list).
    src/ValueControl.cpp
    # D2c: the Lab run-history second file (the app's source list).
    src/SimLabHistory.cpp


)

# Copy assets to build output (for local testing)
add_custom_command(TARGET Blackjack2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/assets
    $<TARGET_FILE_DIR:Blackjack2>/assets
)

# ==================== Testing ====================

include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.6.0
)

FetchContent_MakeAvailable(Catch2)

add_executable(Blackjack2Tests
    src/Card.cpp
    src/Deck.cpp
    src/Game.cpp
    src/BettingHandler.cpp
    src/BetPolicy.cpp
    # B4b: the Simulator module (IDEAS.md #2) -- the second (tests) source list. An unregistered
    # TU looks like coverage and is nothing, so the module is registered here exactly as above.
    src/Simulator.cpp
    src/BasicStrategy.cpp
    # B4c: the Simulation Lab's pure surface helper — the test TU asserts its rows, so it must
    # link into Blackjack2Tests exactly like Blackjack2.
    src/SimLabSurface.cpp
    src/Graphics.cpp
    src/Hand.cpp
    src/Player.cpp
    src/PlayerProfile.cpp
    src/HUD.cpp
    src/StatBox.cpp
    src/FontManager.cpp
    src/Replay.cpp
    src/ReplayView.cpp
    src/GameRenderer.cpp
    src/InputHandler.cpp
    src/Logger.cpp
    src/SoundManager.cpp
    src/SideBet.cpp
    src/StrategyTrainer.cpp
    # B5b: the practice drill's own scoring module -- the second (tests) source list.
    src/DrillScorer.cpp
    src/Tournament.cpp
    src/Achievement.cpp
    src/GameRules.cpp
    src/StatsDashboard.cpp
    src/AchievementFeeder.cpp
    src/HandEvaluator.cpp
    src/RoundDealer.cpp
    src/RoundEngine.cpp
    # B6b (IDEAS.md #7): the toast queue -- registered in BOTH source lists.
    src/ToastQueue.cpp
    src/SessionLifecycle.cpp
    src/DailyChallenge.cpp
    src/ChartPrimitives.cpp
    src/ShoeCode.cpp
    src/ShoeImport.cpp
    src/ShoeShare.cpp
    src/ActionEV.cpp
    src/DecisionFork.cpp
    # B6a: the challenge module's own TUs (IDEAS.md #7). An unregistered TU looks like coverage
    # and is nothing -- register it in BOTH source lists.
    src/Challenge.cpp
    src/ChallengeManager.cpp
    # D0b: the shared on-screen editable-value control (the test binary's production list).
    src/ValueControl.cpp
    # D2c: the Lab run-history second file (the test binary's production list).
    src/SimLabHistory.cpp


    tests/test_card.cpp
    tests/test_deck.cpp
    tests/test_deck_empty_draw.cpp
    tests/test_hand.cpp
    tests/test_game.cpp
    tests/test_player.cpp
    tests/test_assets.cpp
    tests/test_reko_counting.cpp
    tests/test_advisor_feedback.cpp
    tests/test_betting_handler.cpp
    tests/test_settlement.cpp
    tests/test_side_bets.cpp
    tests/test_analytics.cpp
    tests/test_stats_batching.cpp
    tests/test_deal_timing.cpp
    # C3b: the Replay:anim: sync cases (the deal-animation age from the stepped position) live in this TU
    tests/test_achievements.cpp
    # D4b: the achievements-tier cases (the seven simple feats with a near-miss each) live in this TU
    tests/test_achievements_tier.cpp
    tests/test_rendering.cpp
    tests/test_replay_layout.cpp
    tests/test_session_lifecycle.cpp
    tests/test_daily_challenge.cpp
    tests/test_daily_summary.cpp
    tests/test_hud_layout.cpp
    tests/test_profile_settings.cpp
    tests/test_sound_manager.cpp
    tests/test_strategy_trainer.cpp
    tests/test_tournament_mode.cpp
    tests/test_game_rules.cpp
    tests/test_max_split_hand_rules.cpp
    tests/test_menu_navigation.cpp
    tests/test_name_entry.cpp
    tests/test_input_return_to_main_menu.cpp
    # R5 (refactor1): the table-driven half of the felt's key block. The two group gates the
    # postchecks run (`ctest -R "Input:"`, `ctest -R "Menu:"`) match ZERO tests until this TU
    # exists, so it is registered here rather than left as coverage that is nothing. It lives at
    # tests/r5/ (depth 2) on purpose: the manifest's verbatim guard `tests/*.cpp` is a git pathspec
    # that matches only the flat TUs, and a depth-1 new file would trip that guard on the very
    # test this round is ordered to write.
    tests/r5/test_key_dispatch.cpp
    tests/test_rules_panel_editing.cpp
    tests/test_logger.cpp
    tests/test_banner_b11.cpp
    tests/test_summary_overlay_bounds.cpp
    tests/test_history_rollup.cpp
    tests/test_autosave_every_5_hands.cpp
    tests/test_betting_controls_hint.cpp
    tests/test_counting_box_label.cpp
    tests/test_side_bet_paytable.cpp
    tests/test_presentation_layout.cpp
    tests/test_state_resets.cpp
    tests/test_process_isolation.cpp
    tests/test_shoe_mode.cpp
    tests/test_history_browser.cpp
    tests/test_persists_progress.cpp
    tests/test_chart_primitives.cpp
    tests/test_progress_tab.cpp
    tests/test_layout_dump.cpp
    tests/test_shoe_code.cpp
    tests/test_shoe_import.cpp
    tests/test_shoe_share.cpp
    tests/test_hetero_smoke.cpp
    tests/test_action_ev.cpp
    tests/test_leak_report.cpp
    tests/test_decision_fork.cpp
    tests/test_replay_fork_mode.cpp
    # B2c: the Decision Fork strip's own TU (IDEAS.md #1: markers + two-line strip + study label).
    # The suite is an EXPLICIT source list, not a glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_fork_render.cpp
    # B3: the determinism harness's own TU. The suite is an EXPLICIT source list, not a glob —
    # an unregistered TU looks like coverage and is nothing.
    tests/test_determinism_harness.cpp
    # B4a: the BetPolicy seam's own TU. The suite is an EXPLICIT source list, not a glob --
    # an unregistered TU looks like coverage and is nothing.
    tests/test_bet_policy.cpp
    # B4b: the Simulator module's own TU (IDEAS.md #2: N headless Games behind the BetPolicy seam).
    # The suite is an EXPLICIT source list, not a glob -- an unregistered TU looks like coverage
    # and is nothing.
    tests/test_simulator.cpp
    # B5a: the Practice Tool chooser's own TU (IDEAS.md #8: the rename + the Counting|Basic-Strategy
    # chooser as a state inside StrategyTrainer's machine). The suite is an EXPLICIT source list, not a
    # glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_practice_chooser.cpp
    # B5b: the practice drill's own TUs (IDEAS.md #8: the bet-to-edge drill + the byte-identical
    # profile proof for BOTH branches). Explicit list, same rule as above.
    tests/test_drill_scorer.cpp
    tests/test_practice_drill.cpp
    # B4c: the Simulation Lab surface's own TU (IDEAS.md #2). The suite is an EXPLICIT source list, not a
    # glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_sim_lab_surface.cpp
    # C2a: the SimLab:layout: / SimLab:rerun: groups live in this TU (the world-units results-band model
    # and Enter re-running the same seeded run). No new TU -- the same file carries the new cases.
    # B6a: the challenge module's own TUs (IDEAS.md #7: the streak/tag/schema half). The suite is an
    # EXPLICIT source list, not a glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_challenge.cpp
    tests/test_challenge_streak.cpp
    # B6b: the toast queue's own TU and the challenge screen's wiring TU. Both are registered BEFORE
    # the module's production sources, so the first build names the missing symbols (see RESULT.md).
    tests/test_toast_queue.cpp
    tests/test_challenge_screen.cpp
    # D4a: the special-tier challenge cases (Challenges:special:) -- the eight appended one-shoe
    # feats, the record-side measures they read, and the ampersand-glyph proof for the menu label.
    # The suite is an EXPLICIT source list, not a glob -- an unregistered TU looks like coverage
    # and is nothing.
    tests/test_challenge_special.cpp
    # D0b: the shared on-screen editable-value control's own TU. catch_discover_tests then
    # turns each Stepper:basic: name into a ctest test.
    tests/test_value_control.cpp
    # D1a: the Profits tab's scroll/rescale/label surface. The suite is an explicit source
    # list, not a glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_dashboard_profits_scroll.cpp
    # D2c: the Lab run-history cases (tag SimLab:history:) -- the second file's contract.
    tests/test_lab_history.cpp
    # D3d: the DeviationRecord schema's own TU (isSplit + forcedAction appended, the save/load
    # round-trip, and the migration for records serialized before this item). The suite is an
    # explicit source list, not a glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_game_record_roundtrip.cpp
    # D8a: the text-overlap guard (cases named Layout:overlap:) -- it walks every section
    # include/LayoutDump.hpp emits, builds the rows' boxes from the renderer's OWN tables
    # with the measured line box (ascent + descent from the font metrics), and asserts no
    # two text rows in a co-drawn group intersect. The suite is an explicit source list,
    # not a glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_text_overlap_guard.cpp
    # D8b: the graph rubric -- every graph states five things, audited through
    # StatsDashboard::graphRubricTitle and the registry. The suite is an explicit
    # source list, not a glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_graph_rubric.cpp
    # E0a: the dealer stand RULE (cases Dealer:soft:) -- one pure predicate in a new
    # header, asserted both as a value and through a headless Game. The suite is an
    # explicit source list, not a glob -- an unregistered TU looks like coverage and is nothing.
    tests/test_dealer_soft_total.cpp
)

target_include_directories(Blackjack2Tests PRIVATE include)
# Test-only shared infrastructure (e.g. test_support.hpp). Kept off include/ so production headers stay clean; only the
# test target needs it, and each test_*.cpp already compiles as its own translation unit.
target_include_directories(Blackjack2Tests PRIVATE tests)

# test_achievements.cpp uses C++20 designated initializers (e.g. recordHand({ .isBlackjack = true })), which MSVC rejects
# under the project-wide C++17 standard with "C7555: use of designated initializers requires at least '/std:c++20'". Those
# constructs are test-only, so upgrade just this target to C++20 and leave the production app (Blackjack2) on C++17.
set_target_properties(Blackjack2Tests PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

# For tests, always use dynamic SFML (simpler with Catch2)
if(GITHUB_BUILD OR CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg")
    find_package(SFML 3.0 REQUIRED COMPONENTS Graphics)
    # Feature 7: SoundManager.cpp is now linked into the test binary (it uses sf::SoundBuffer/sf::Sound), so the tests
    # target needs SFML::Audio too. Loading buffers/decoding files needs no display or audio device, so headless ctest
    # stays safe. This is the one required deviation from "tests link only Graphics" for this feature.
    target_link_libraries(Blackjack2Tests PRIVATE Catch2::Catch2WithMain SFML::Graphics SFML::Audio)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_include_directories(Blackjack2Tests PRIVATE ${SFML_ROOT}/include)
    target_link_directories(Blackjack2Tests PRIVATE ${SFML_ROOT}/lib)
    target_link_libraries(Blackjack2Tests PRIVATE
        Catch2::Catch2WithMain
        sfml-graphics sfml-window sfml-system
    )
else()
    find_package(SFML 3.0 REQUIRED COMPONENTS Graphics)
    # Feature 7: SoundManager.cpp is now linked into the test binary (it uses sf::SoundBuffer/sf::Sound), so the tests
    # target needs SFML::Audio too. Loading buffers/decoding files needs no display or audio device, so headless ctest
    # stays safe. This is the one required deviation from "tests link only Graphics" for this feature.
    target_link_libraries(Blackjack2Tests PRIVATE Catch2::Catch2WithMain SFML::Graphics SFML::Audio)
endif()

include(CTest)
include(Catch)
catch_discover_tests(Blackjack2Tests)

