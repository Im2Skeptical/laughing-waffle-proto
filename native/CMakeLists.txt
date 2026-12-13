cmake_minimum_required(VERSION 3.28)

# llvm-mingw is opt-in. MSVC (or any compiler already on PATH) stays the default.
if(NOT CMAKE_CXX_COMPILER AND "$ENV{WAFFLE_TOOLCHAIN}" STREQUAL "llvm-mingw" AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/.tools/llvm-mingw/bin/clang++.exe")
	set(CMAKE_C_COMPILER "${CMAKE_CURRENT_LIST_DIR}/.tools/llvm-mingw/bin/clang.exe" CACHE FILEPATH "C compiler" FORCE)
	set(CMAKE_CXX_COMPILER "${CMAKE_CURRENT_LIST_DIR}/.tools/llvm-mingw/bin/clang++.exe" CACHE FILEPATH "C++ compiler" FORCE)
	if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/.tools/llvm-mingw/bin/windres.exe")
		set(CMAKE_RC_COMPILER "${CMAKE_CURRENT_LIST_DIR}/.tools/llvm-mingw/bin/windres.exe" CACHE FILEPATH "Resource compiler" FORCE)
	elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/.tools/llvm-mingw/bin/llvm-windres.exe")
		set(CMAKE_RC_COMPILER "${CMAKE_CURRENT_LIST_DIR}/.tools/llvm-mingw/bin/llvm-windres.exe" CACHE FILEPATH "Resource compiler" FORCE)
	endif()
endif()

project(waffle_native LANGUAGES C CXX)

include(cmake/build-profile.cmake)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
	add_compile_options(/utf-8)
endif()

if(POLICY CMP0135)
	cmake_policy(SET CMP0135 NEW)
endif()

if(ANDROID)
	# Static FreeType/RmlUi are archived into libmain.so.
	set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

if(NOT ANDROID)
	enable_testing()
endif()
add_subdirectory(src/core)
add_subdirectory(src/sim)
add_subdirectory(src/timegraph)
add_subdirectory(src/bench)

if(NOT ANDROID)
	add_executable(waffle_forecast_chart_test src/tests/forecast_chart_test.cpp src/ui/forecast_chart.cpp)
	target_link_libraries(waffle_forecast_chart_test PRIVATE waffle_timegraph)
	target_include_directories(waffle_forecast_chart_test PRIVATE src)
	target_compile_features(waffle_forecast_chart_test PRIVATE cxx_std_20)
	if(MINGW)
		target_link_options(waffle_forecast_chart_test PRIVATE -static)
	endif()
	add_test(NAME forecast_chart_envelopes COMMAND waffle_forecast_chart_test envelopes)
	add_test(NAME forecast_chart_chronicle COMMAND waffle_forecast_chart_test chronicle)
	add_test(NAME stage_parity COMMAND "${CMAKE_COMMAND}"
		"-Dparity=$<TARGET_FILE:waffle_parity>"
		"-Dfixture=${CMAKE_CURRENT_SOURCE_DIR}/reference/fixtures/stages/seed-1/1"
		"-Doutput_dir=${CMAKE_CURRENT_BINARY_DIR}"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/src/tests/check_stage_cli.cmake")
	set_tests_properties(stage_parity PROPERTIES TIMEOUT 60)
	# The seed-1/1 manifest deduplicates both prelude endpoints with the clock's after file.
	set(prelude_fixture "${CMAKE_CURRENT_SOURCE_DIR}/reference/fixtures/stages/seed-1/1/after-advance_clock.json")
	add_test(NAME stage_parity_prelude COMMAND waffle_parity stage
		--stage prelude --before "${prelude_fixture}" --after "${prelude_fixture}")
	set_tests_properties(stage_parity_prelude PROPERTIES TIMEOUT 60)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/cmake/dependencies.cmake")

add_library(waffle_demo_probe STATIC
	src/ui/demo_probe.cpp
	src/ui/demo_probe.hpp
)
target_link_libraries(waffle_demo_probe PUBLIC RmlUi::RmlUi)
target_include_directories(waffle_demo_probe PUBLIC src/ui)

set(WAFFLE_DEMO_SOURCES
	src/app/main.cpp
	src/app/demo_benchmark.cpp
	src/app/asset_overlay.cpp
	src/app/sdl_rml_renderer.cpp
)

# Title-screen channel and deploy record (build_identity.cpp). The Android
# flavors set the channel and the dev asset overlay; game_build_info.hpp
# supplies the version and commit.
set(WAFFLE_BUILD_CHANNEL "desktop" CACHE STRING "Build channel label shown on the title: desktop and player show none, dev shows dev")
option(WAFFLE_ASSET_OVERLAY "Android dev builds read assets from the external files overlay first" OFF)
set_source_files_properties(src/app/build_identity.cpp PROPERTIES COMPILE_DEFINITIONS
	"WAFFLE_BUILD_CHANNEL=\"${WAFFLE_BUILD_CHANNEL}\"")

set(WAFFLE_CONNECTED_SOURCES
	src/app/asset_overlay.cpp
	src/app/build_identity.cpp
	src/app/connected_art.cpp
	src/app/connected_audio.cpp
	src/app/connected_calendar.cpp
	src/app/connected_controls.cpp
	src/app/connected_crest_art.cpp
	src/app/connected_crests.cpp
	src/app/connected_graph.cpp
	src/app/connected_graph_series.cpp
	src/app/connected_run_view.cpp
	src/app/connected_life_view.cpp
	src/app/connected_vassal_view.cpp
	src/app/connected_map.cpp
	src/app/connected_map_art.cpp
	src/app/connected_atmosphere.cpp
	src/app/connected_map_roads.cpp
	src/app/connected_map_sites.cpp
	src/app/connected_terrain.cpp
	src/app/connected_tenure.cpp
	src/app/connected_main.cpp
	src/app/connected_latency.cpp
	src/app/connected_save.cpp
	src/app/connected_session.cpp
	src/app/connected_settlement_view.cpp
	src/app/connected_shop_view.cpp
	src/app/connected_card_view.cpp
	src/app/connected_piece_face.cpp
	src/app/connected_choice_view.cpp
	src/app/connected_stone.cpp
	src/app/connected_shell.cpp
	src/app/connected_shell_view.cpp
	src/app/connected_smoke.cpp
	src/app/connected_view.cpp
	src/app/sdl_asset_file.cpp
	src/app/sdl_rml_renderer.cpp
	src/ui/connected_model.cpp
	src/ui/crest_model.cpp
	src/ui/forecast_chart.cpp
	src/ui/life_map.cpp
	src/ui/card_model.cpp
	src/ui/card_rules.cpp
	src/ui/settlement_model.cpp
	src/ui/time_inspection.cpp
)

if(ANDROID)
	# SDL's Android activity dlsyms SDL_main from libmain.so. The desktop
	# executables are host programs and are not part of the APK.
	add_library(waffle_native_game SHARED ${WAFFLE_CONNECTED_SOURCES})
	if(WAFFLE_ANDROID_DEV)
		target_sources(waffle_native_game PRIVATE src/app/connected_cases.cpp
			src/app/connected_case_tools.cpp src/app/connected_android_cases.cpp)
		target_compile_definitions(waffle_native_game PRIVATE WAFFLE_DEV_CASES=1)
	endif()
	set_target_properties(waffle_native_game PROPERTIES
		OUTPUT_NAME main
		CXX_VISIBILITY_PRESET default
		VISIBILITY_INLINES_HIDDEN OFF
	)
	# Dev APKs read UI and art from the external files overlay first (phone.ps1
	# and the in-app updater put them there). See asset_overlay.cpp.
	if(WAFFLE_ASSET_OVERLAY)
		target_compile_definitions(waffle_native_game PRIVATE WAFFLE_ASSET_OVERLAY)
	endif()
else()
	add_executable(waffle_native_headless
		src/tests/headless_rmlui_test.cpp
	)
	target_link_libraries(waffle_native_headless PRIVATE waffle_demo_probe)
	target_compile_definitions(waffle_native_headless PRIVATE
		"WAFFLE_DEMO_RML=\"${WAFFLE_RML_PATH}\""
		"WAFFLE_FONT_PATH=\"${WAFFLE_FONT_PATH}\""
	)

	add_executable(waffle_native_demo ${WAFFLE_DEMO_SOURCES})
	target_link_libraries(waffle_native_demo PRIVATE waffle_demo_probe ${WAFFLE_SDL_TARGET} waffle_png_headers)
	target_compile_definitions(waffle_native_demo PRIVATE "WAFFLE_ART_ROOT=\"${CMAKE_CURRENT_LIST_DIR}/../\"")
	target_include_directories(waffle_native_demo PRIVATE src/app)

	if(WIN32)
		target_sources(waffle_native_demo PRIVATE src/app/demo_metrics_windows.cpp)
		target_link_libraries(waffle_native_demo PRIVATE psapi)
	endif()

	if(MINGW)
		target_link_options(waffle_native_headless PRIVATE -static)
		target_link_options(waffle_native_demo PRIVATE -static)
	endif()

	add_custom_command(TARGET waffle_native_demo POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:waffle_native_demo>/assets/ui"
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"${CMAKE_SOURCE_DIR}/assets/ui/demo.rml"
			"$<TARGET_FILE_DIR:waffle_native_demo>/assets/ui/demo.rml"
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"${WAFFLE_LATO_PATH}"
			"$<TARGET_FILE_DIR:waffle_native_demo>/assets/ui/LatoLatin-Regular.ttf"
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"${WAFFLE_FONT_LICENSE}"
			"$<TARGET_FILE_DIR:waffle_native_demo>/assets/ui/FONT-LICENSE.txt"
		VERBATIM
	)
	set_property(TARGET waffle_native_demo APPEND PROPERTY LINK_DEPENDS "${WAFFLE_RML_PATH}")

	add_test(NAME headless_rmlui COMMAND waffle_native_headless)
	set_tests_properties(headless_rmlui PROPERTIES TIMEOUT 60)
	add_test(NAME headless_utf8_assets COMMAND waffle_native_headless --utf8-assets)
	set_tests_properties(headless_utf8_assets PROPERTIES TIMEOUT 60)
	add_test(NAME headless_presentation_math COMMAND waffle_native_headless --math)
	set_tests_properties(headless_presentation_math PROPERTIES TIMEOUT 60)

	if(WIN32)
		add_executable(waffle_native_game ${WAFFLE_CONNECTED_SOURCES} src/app/demo_metrics_windows.cpp)
		if(CMAKE_BUILD_TYPE STREQUAL "Debug")
			target_sources(waffle_native_game PRIVATE src/app/connected_dev.cpp
				src/app/connected_cases.cpp src/app/connected_case_tools.cpp)
			target_compile_definitions(waffle_native_game PRIVATE WAFFLE_DEVELOPMENT=1 WAFFLE_DEV_CASES=1
				"WAFFLE_DEV_NATIVE_ROOT=\"${CMAKE_CURRENT_SOURCE_DIR}/\""
				"WAFFLE_DEV_FONT=\"${WAFFLE_LATO_PATH}\""
				"WAFFLE_DEV_FONT_LICENSE=\"${WAFFLE_FONT_LICENSE}\"")
			add_test(NAME connected_dev_reload COMMAND waffle_native_game --reload-smoke --seed 42)
			set_tests_properties(connected_dev_reload PROPERTIES TIMEOUT 90
				ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")
		endif()
		target_link_libraries(waffle_native_game PRIVATE psapi)
		if(MINGW)
			target_link_options(waffle_native_game PRIVATE -static)
		endif()
		add_test(NAME connected_slice_smoke COMMAND waffle_native_game --smoke --seed 42)
		add_test(NAME connected_interaction_smoke COMMAND waffle_native_game --interaction-smoke --seed 42)
		add_test(NAME connected_interaction_compact COMMAND waffle_native_game --interaction-smoke --seed 42 --size 640 360)
		add_test(NAME connected_shell_desktop COMMAND waffle_native_game --shell-smoke --new-game-ruleset standard --seed 42 --size 1120 640)
		add_test(NAME connected_shell_compact COMMAND waffle_native_game --shell-smoke --new-game-ruleset standard --seed 42 --size 640 360)
		if(profile_ruleset STREQUAL "regional-stages")
			add_test(NAME connected_profile_new_game COMMAND waffle_native_game --profile-new-game-smoke --device pixel6pro)
			set_tests_properties(connected_profile_new_game PROPERTIES TIMEOUT 60
				ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_AUDIO_DRIVER=dummy")
		endif()
		add_test(NAME connected_settlement_desktop COMMAND waffle_native_game --settlement-smoke --seed 42)
		add_test(NAME connected_settlement_compact COMMAND waffle_native_game --settlement-smoke --seed 42 --size 640 360)
		add_test(NAME connected_chaos_desktop COMMAND waffle_native_game --chaos-smoke --seed 42)
		add_test(NAME connected_chaos_compact COMMAND waffle_native_game --chaos-smoke --seed 42 --size 640 360)
		add_test(NAME connected_research_desktop COMMAND waffle_native_game --research-smoke --seed 42 --size 1120 640)
		add_test(NAME connected_research_compact COMMAND waffle_native_game --research-smoke --seed 42 --size 640 360)
		set_property(TEST connected_research_desktop connected_research_compact
			APPEND PROPERTY ENVIRONMENT "WAFFLE_TEST_WINDOW=hidden")
		add_test(NAME connected_crests_desktop COMMAND waffle_native_game --crest-smoke --seed 42)
		add_test(NAME connected_crests_compact COMMAND waffle_native_game --crest-smoke --seed 42 --size 640 360)
		set_tests_properties(connected_interaction_smoke connected_interaction_compact connected_shell_desktop connected_shell_compact
			connected_settlement_desktop connected_settlement_compact connected_chaos_desktop connected_chaos_compact
			connected_crests_desktop connected_crests_compact PROPERTIES TIMEOUT 60
			ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")
		find_program(WAFFLE_LIFE_TEST_NODE NAMES node)
		if(WAFFLE_LIFE_TEST_NODE AND CMAKE_BUILD_TYPE STREQUAL "Debug")
			# Card rules text must match the browser's readings for every gamepiece.
			set(card_rules_json "${CMAKE_CURRENT_BINARY_DIR}/card-rules.json")
			add_test(NAME card_rules_dump COMMAND waffle_native_game --seed 42 --card-rules-json "${card_rules_json}")
			set_tests_properties(card_rules_dump PROPERTIES FIXTURES_SETUP card_rules TIMEOUT 60
				ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")
			add_test(NAME card_rules_parity COMMAND "${WAFFLE_LIFE_TEST_NODE}"
				"${CMAKE_CURRENT_LIST_DIR}/tools/check-card-rules.mjs" "${card_rules_json}")
			set_tests_properties(card_rules_parity PROPERTIES FIXTURES_REQUIRED card_rules TIMEOUT 60)
		endif()
		if(WAFFLE_LIFE_TEST_NODE)
			set(inspection_fixture "${CMAKE_CURRENT_BINARY_DIR}/time-inspection.json")
			add_test(NAME time_inspection_fixture COMMAND "${WAFFLE_LIFE_TEST_NODE}"
				"${CMAKE_CURRENT_LIST_DIR}/reference/time-inspection-fixture.mjs" "${inspection_fixture}")
			set_tests_properties(time_inspection_fixture PROPERTIES FIXTURES_SETUP time_inspection TIMEOUT 60)
			foreach(width IN ITEMS 1120 640)
				if(width EQUAL 1120)
					set(height 640)
				else()
					set(height 360)
				endif()
				foreach(flow IN ITEMS life vassal)
					set(flow_test "connected_${flow}_${width}")
					set(flow_timeout 120)
					if(flow STREQUAL "life")
						set(flow_test "connected_life_map_${width}")
						set(flow_timeout 60)
					endif()
					add_test(NAME "${flow_test}" COMMAND "${CMAKE_COMMAND}"
						"-Dnode=${WAFFLE_LIFE_TEST_NODE}"
						"-Dgame=$<TARGET_FILE:waffle_native_game>"
						"-Dgenerator=${CMAKE_CURRENT_LIST_DIR}/src/tests/${flow}_ui_fixture.mjs"
						"-Dfixture=${CMAKE_CURRENT_BINARY_DIR}/${flow}-exhibits-${width}"
						"-Dsmoke=--${flow}-smoke" "-Dwidth=${width}" "-Dheight=${height}"
						-P "${CMAKE_CURRENT_LIST_DIR}/src/tests/check_life_ui.cmake")
					set_tests_properties("${flow_test}" PROPERTIES TIMEOUT "${flow_timeout}"
						ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")
				endforeach()
				add_test(NAME connected_time_inspection_${width} COMMAND waffle_native_game
					--time-inspection-smoke --load "${inspection_fixture}" --size "${width}" "${height}")
				set_tests_properties(connected_time_inspection_${width} PROPERTIES
					FIXTURES_REQUIRED time_inspection TIMEOUT 60
					ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")
			endforeach()
		endif()
		add_test(NAME connected_slice_import COMMAND waffle_native_game --smoke
			--load "${CMAKE_CURRENT_LIST_DIR}/reference/fixtures/seed-1/state-0.json")
		add_test(NAME connected_slice_runner_save COMMAND "${CMAKE_COMMAND}"
			"-Dgame=$<TARGET_FILE:waffle_native_game>"
			"-Dstate=${CMAKE_CURRENT_LIST_DIR}/reference/fixtures/seed-1/state-0.json"
			"-Doutput=${CMAKE_CURRENT_BINARY_DIR}/connected-runner-test.json"
			-P "${CMAKE_CURRENT_LIST_DIR}/src/tests/check_connected_save.cmake")
		add_test(NAME connected_save_slots COMMAND waffle_native_game --save-smoke
			"${CMAKE_CURRENT_BINARY_DIR}/connected-native-test" --seed 42)
		set_tests_properties(connected_slice_smoke connected_slice_import connected_slice_runner_save
			connected_save_slots PROPERTIES TIMEOUT 60)
		if(CMAKE_BUILD_TYPE STREQUAL "Debug")
			# These smokes exercise multiple forecasts and renders with an unoptimized sim.
			get_property(connected_tests DIRECTORY PROPERTY TESTS)
			list(FILTER connected_tests INCLUDE REGEX "^connected_")
			set_tests_properties(${connected_tests} PROPERTIES TIMEOUT 300)
		endif()
	endif()
endif()

if(TARGET waffle_native_game)
	target_compile_features(waffle_native_game PRIVATE cxx_std_20)
	target_include_directories(waffle_native_game PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}/generated")
	target_link_libraries(waffle_native_game PRIVATE waffle_timegraph waffle_demo_probe
		${WAFFLE_SDL_TARGET} waffle_png_headers webp Freetype::Freetype)
	get_filename_component(repository "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
	find_package(Git QUIET)
	set(build_info "${CMAKE_CURRENT_BINARY_DIR}/generated/game_build_info.hpp")
	add_custom_target(waffle_game_build_info
		COMMAND "${CMAKE_COMMAND}" "-Drepository=${repository}" "-Dgit=${GIT_EXECUTABLE}"
			"-Doutput=${build_info}" "-Drequire_commit=ON"
			-P "${CMAKE_CURRENT_LIST_DIR}/cmake/game-build-info.cmake"
		BYPRODUCTS "${build_info}" VERBATIM)
	add_dependencies(waffle_native_game waffle_game_build_info)
	add_library(waffle_diagnostics STATIC
		src/app/diagnostics.cpp
		src/app/diagnostics_platform.cpp
		src/app/diagnostics_zip.cpp)
	add_dependencies(waffle_diagnostics waffle_game_build_info)
	target_compile_features(waffle_diagnostics PUBLIC cxx_std_20)
	target_include_directories(waffle_diagnostics PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
	target_link_libraries(waffle_diagnostics PUBLIC ${WAFFLE_SDL_TARGET})
	target_link_libraries(waffle_native_game PRIVATE waffle_diagnostics)
	if(ANDROID)
		target_link_libraries(waffle_diagnostics PRIVATE log)
	endif()
	if(WIN32)
		target_link_libraries(waffle_diagnostics PRIVATE dbghelp dxgi shell32)
		add_executable(waffle_diagnostics_test src/tests/diagnostics_test.cpp)
		target_include_directories(waffle_diagnostics_test PRIVATE src)
		target_link_libraries(waffle_diagnostics_test PRIVATE waffle_diagnostics)
		if(MINGW)
			target_link_options(waffle_diagnostics_test PRIVATE -static)
		endif()
		add_test(NAME local_diagnostics COMMAND "${CMAKE_COMMAND}"
			"-Dprobe=$<TARGET_FILE:waffle_diagnostics_test>"
			"-Droot=${CMAKE_CURRENT_BINARY_DIR}/diagnostics-test"
			-P "${CMAKE_CURRENT_LIST_DIR}/src/tests/check_diagnostics.cmake")
		set_tests_properties(local_diagnostics PROPERTIES TIMEOUT 30)
		include("${CMAKE_CURRENT_LIST_DIR}/cmake/windows-game-package.cmake")
	endif()
endif()
