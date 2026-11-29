# Stage the executable-relative assets used by optimized and installed builds.
set(game_asset_root "${CMAKE_CURRENT_BINARY_DIR}/assets")
set(browser_art_list "${CMAKE_CURRENT_SOURCE_DIR}/assets/browser-art.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${browser_art_list}")
file(STRINGS "${browser_art_list}" browser_art)

set(required_assets "")
set(staged_assets "")
function(waffle_stage_game_asset source path)
	set(output "${game_asset_root}/${path}")
	get_filename_component(directory "${output}" DIRECTORY)
	get_filename_component(install_dir "${path}" DIRECTORY)
	add_custom_command(OUTPUT "${output}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${directory}"
		COMMAND "${CMAKE_COMMAND}" -E copy "${source}" "${output}"
		DEPENDS "${source}"
		VERBATIM)
	list(APPEND staged_assets "${output}")
	set(staged_assets "${staged_assets}" PARENT_SCOPE)
	string(APPEND required_assets "    \"${path}\",\n")
	set(required_assets "${required_assets}" PARENT_SCOPE)
	install(FILES "${output}" DESTINATION "assets/${install_dir}" COMPONENT waffle-full-game)
endfunction()

foreach(asset connected.rml presentation.json interaction.rcss connected-layout.rcss connected-settlement.rcss
		connected-vassal.rcss connected-cards.rcss)
	waffle_stage_game_asset("${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/${asset}" "ui/${asset}")
endforeach()
waffle_stage_game_asset("${WAFFLE_LATO_PATH}" "ui/LatoLatin-Regular.ttf")
waffle_stage_game_asset("${WAFFLE_FONT_LICENSE}" "ui/FONT-LICENSE.txt")
waffle_stage_game_asset("${CMAKE_CURRENT_SOURCE_DIR}/reference/fixtures/seed-1/state-0.json" "game/opening.json")
foreach(asset IN LISTS browser_art)
	waffle_stage_game_asset("${repository}/${asset}" "${asset}")
endforeach()

file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/required_assets.hpp" CONTENT [=[
#pragma once

namespace waffle {
inline constexpr const char* requiredGameAssets[]{
@required_assets@};
}
]=] @ONLY)
add_custom_target(waffle_game_assets DEPENDS ${staged_assets})
add_dependencies(waffle_native_game waffle_game_assets)

install(TARGETS waffle_native_game RUNTIME DESTINATION . COMPONENT waffle-full-game)
# SDL3, RmlUi, FreeType and WebP are currently static. Include any DLLs from
# those CMake targets if a build switches them to shared libraries.
install(FILES $<TARGET_RUNTIME_DLLS:waffle_native_game> DESTINATION . COMPONENT waffle-full-game)
if(MSVC)
	set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
	include(InstallRequiredSystemLibraries)
	if(NOT CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
		message(FATAL_ERROR "Could not locate the app-local Microsoft Visual C++ redistributable DLLs")
	endif()
	install(FILES ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION . COMPONENT waffle-full-game)
endif()

install(FILES "${sdl3_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses
	RENAME SDL3.txt COMPONENT waffle-full-game)
install(FILES "${rmlui_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses
	RENAME RmlUi.txt COMPONENT waffle-full-game)
install(FILES "${freetype_SOURCE_DIR}/docs/FTL.TXT" DESTINATION licenses
	RENAME FreeType.txt COMPONENT waffle-full-game)
install(FILES "${webp_SOURCE_DIR}/COPYING" "${webp_SOURCE_DIR}/PATENTS"
	DESTINATION licenses COMPONENT waffle-full-game)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY.md" DESTINATION licenses
	COMPONENT waffle-full-game)

add_custom_target(waffle_full_game
	COMMAND "${CMAKE_COMMAND}" "-Dbuild=${CMAKE_CURRENT_BINARY_DIR}" "-Dconfig=$<CONFIG>"
		-P "${CMAKE_CURRENT_LIST_DIR}/make-windows-package.cmake"
	DEPENDS waffle_native_game
	USES_TERMINAL VERBATIM)
