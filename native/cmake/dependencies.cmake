# Pinned from official release artifacts on 14 Nov 2026.
# SDL 3.4.20 source sha256 is the GitHub release asset digest.
# FreeType 2.15.0 sha1 a28dbab6c7dd2d49d2987cbd93f2d485ed888b34 is the
# checksum in the 12 Oct 2026 savannah announcement; sha256 below is of that tarball.
# RmlUi 6.3 tag commit ba95ffe8bfb6370efb2cdcca927eaad4710c5413.
# The GitHub tag archive sha256 was computed from that official URL.

include(FetchContent)

set(FETCHCONTENT_BASE_DIR "${CMAKE_BINARY_DIR}/_deps" CACHE PATH "Per-build fetched sources and objects" FORCE)

function(waffle_pinned_url out_var filename remote_url)
	set(local_path "${CMAKE_SOURCE_DIR}/.tools/cache/${filename}")
	if(EXISTS "${local_path}")
		file(TO_CMAKE_PATH "${local_path}" local_cmake)
		set(${out_var} "${local_cmake}" PARENT_SCOPE)
	else()
		set(${out_var} "${remote_url}" PARENT_SCOPE)
	endif()
endfunction()

waffle_pinned_url(WAFFLE_FREETYPE_URL "freetype-2.15.0.tar.gz" "https://download.savannah.gnu.org/releases/freetype/freetype-2.15.0.tar.gz")
waffle_pinned_url(WAFFLE_SDL_URL "SDL3-3.4.20.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz")
waffle_pinned_url(WAFFLE_RMLUI_URL "RmlUi-6.3.tar.gz" "https://github.com/mikke89/RmlUi/archive/refs/tags/6.3.tar.gz")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

set(FT_DISABLE_ZLIB TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_HVF TRUE CACHE BOOL "" FORCE)
set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
set(DISABLE_FORCE_DEBUG_POSTFIX ON CACHE BOOL "" FORCE)

FetchContent_Declare(freetype
	URL "${WAFFLE_FREETYPE_URL}"
	URL_HASH SHA256=9186627467a616d9a9e3e574748ac0c45fa77398e6364edef3041a8ba8d92f64
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(freetype)
if(NOT TARGET Freetype::Freetype)
	add_library(Freetype::Freetype ALIAS freetype)
endif()

if(ANDROID)
	# SDLActivity loads libSDL3.so, then libmain.so. A static SDL archive would
	# drop JNI_OnLoad unless the link wrapped it in --whole-archive.
	set(SDL_SHARED ON CACHE BOOL "" FORCE)
	set(SDL_STATIC OFF CACHE BOOL "" FORCE)
else()
	set(SDL_SHARED OFF CACHE BOOL "" FORCE)
	set(SDL_STATIC ON CACHE BOOL "" FORCE)
endif()
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SDL3
	URL "${WAFFLE_SDL_URL}"
	URL_HASH SHA256=f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(SDL3)
if(TARGET SDL3::SDL3-static)
	set(WAFFLE_SDL_TARGET SDL3::SDL3-static)
elseif(TARGET SDL3::SDL3)
	set(WAFFLE_SDL_TARGET SDL3::SDL3)
else()
	message(FATAL_ERROR "SDL 3.4.20 did not produce an SDL3 CMake target")
endif()

set(RMLUI_SAMPLES OFF CACHE BOOL "" FORCE)
set(RMLUI_LUA_BINDINGS OFF CACHE BOOL "" FORCE)
set(RMLUI_LOTTIE_PLUGIN OFF CACHE BOOL "" FORCE)
set(RMLUI_SVG_PLUGIN OFF CACHE BOOL "" FORCE)
set(RMLUI_HARFBUZZ_SAMPLE OFF CACHE BOOL "" FORCE)
set(RMLUI_PRECOMPILED_HEADERS OFF CACHE BOOL "" FORCE)
set(RMLUI_TRACY_PROFILING OFF CACHE BOOL "" FORCE)
set(RMLUI_FONT_ENGINE "freetype" CACHE STRING "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(RmlUi
	URL "${WAFFLE_RMLUI_URL}"
	URL_HASH SHA256=d977298bb6147610e5984d5db85ddf284020d655a8713913f6982074f1dbdede
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(RmlUi)

# RmlUi 6.3 drops fractional tracking per glyph. Keep the patch with the pin
# so Windows and Android use identical line measurement and glyph placement.
find_package(Git REQUIRED)
set(rmlui_tracking_patch "${CMAKE_CURRENT_LIST_DIR}/rmlui-fractional-tracking.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${rmlui_tracking_patch}")
get_filename_component(rmlui_source_parent "${rmlui_SOURCE_DIR}" DIRECTORY)
set(rmlui_apply ${CMAKE_COMMAND} -E env "GIT_CEILING_DIRECTORIES=${rmlui_source_parent}"
	"${GIT_EXECUTABLE}" -C "${rmlui_SOURCE_DIR}" apply)
execute_process(COMMAND ${rmlui_apply} --reverse --check "${rmlui_tracking_patch}"
	RESULT_VARIABLE rmlui_patch_applied ERROR_QUIET)
if(NOT rmlui_patch_applied EQUAL 0)
	execute_process(COMMAND ${rmlui_apply} "${rmlui_tracking_patch}" COMMAND_ERROR_IS_FATAL ANY)
endif()

# stb_image 2.30, compiled with only the PNG decoder enabled.
waffle_pinned_url(WAFFLE_STB_URL "stb-013ac3be.tar.gz" "https://codeload.github.com/nothings/stb/tar.gz/013ac3beddff3dbffafd5177e7972067cd2b5083")
FetchContent_Declare(stb
	URL "${WAFFLE_STB_URL}"
	URL_HASH SHA256=b01aa93e1a968aed55f43e072c98ee401d2f20e897aabdb1a166c7166886ed11
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(stb)
add_library(waffle_png_headers INTERFACE)
target_include_directories(waffle_png_headers SYSTEM INTERFACE "${stb_SOURCE_DIR}")

# The connected atlas reads the browser's approved WebP sheets directly.
waffle_pinned_url(WAFFLE_WEBP_URL "libwebp-1.6.0.tar.gz" "https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz")
foreach(component ANIM_UTILS EXTRAS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO WEBPMUX)
	set(WEBP_BUILD_${component} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(webp URL "${WAFFLE_WEBP_URL}"
	URL_HASH SHA256=e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564)
FetchContent_MakeAvailable(webp)

set(WAFFLE_LATO_PATH "${rmlui_SOURCE_DIR}/Samples/assets/LatoLatin-Regular.ttf")
set(WAFFLE_FONT_LICENSE "${rmlui_SOURCE_DIR}/Samples/assets/LICENSE.txt")
if(NOT EXISTS "${WAFFLE_LATO_PATH}")
	message(FATAL_ERROR "Pinned RmlUi 6.3 archive is missing Samples/assets/LatoLatin-Regular.ttf")
endif()
file(TO_CMAKE_PATH "${WAFFLE_LATO_PATH}" WAFFLE_FONT_PATH)
file(TO_CMAKE_PATH "${CMAKE_SOURCE_DIR}/assets/ui/demo.rml" WAFFLE_RML_PATH)
