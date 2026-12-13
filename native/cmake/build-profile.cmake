set(profile_path "${CMAKE_CURRENT_SOURCE_DIR}/build-profile.json")
# Watch creation and removal as well as edits to an existing profile.
file(GLOB profile_files CONFIGURE_DEPENDS "${profile_path}")
set(profile_ruleset standard)
set(profile_title "")
set(profile_note "")
if(profile_files)
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${profile_path}")
	file(READ "${profile_path}" profile)
	# CMake's JSON reader accepts comments, trailing commas and trailing data.
	# Check the flat string-only JSON grammar before extracting its fields.
	set(controls "")
	foreach(code RANGE 1 31)
		string(ASCII "${code}" control)
		string(APPEND controls "${control}")
	endforeach()
	set(hex "[0-9A-Fa-f]")
	string(CONFIGURE [=[("[^"\\@controls@]*(\\(["\\/bfnrt]|u@hex@@hex@@hex@@hex@)[^"\\@controls@]*)*")]=] quoted @ONLY)
	set(ws "[ \t\r\n]*")
	set(member "${quoted}${ws}:${ws}${quoted}")
	if(NOT profile MATCHES "^${ws}\\{${ws}${member}(${ws},${ws}${member})*${ws}\\}${ws}$")
		message(FATAL_ERROR "Invalid build-profile.json: expected a JSON object with string fields")
	endif()
	string(JSON profile_title ERROR_VARIABLE title_error GET "${profile}" title)
	string(JSON profile_ruleset ERROR_VARIABLE ruleset_error GET "${profile}" newGame)
	if(title_error OR ruleset_error)
		message(FATAL_ERROR "Invalid build-profile.json: expected title and newGame strings (${title_error}; ${ruleset_error})")
	endif()
	string(JSON profile_note ERROR_VARIABLE note_error GET "${profile}" note)
	if(note_error)
		set(profile_note "")
	endif()
	string(JSON members LENGTH "${profile}")
	set(expected_members 3)
	if(note_error)
		set(expected_members 2)
	endif()
	if(NOT members EQUAL expected_members)
		message(FATAL_ERROR "Invalid build-profile.json: allowed fields are title, note and newGame")
	endif()
	if(NOT profile_ruleset STREQUAL "standard" AND NOT profile_ruleset STREQUAL "regional-stages")
		message(FATAL_ERROR "Invalid build-profile.json: newGame must be standard or regional-stages")
	endif()
endif()

function(profile_cpp_string value field max_chars)
	string(HEX "${value}" bytes)
	string(REGEX MATCHALL "[0-9a-f][0-9a-f]" code_points "${bytes}")
	# One code point per UTF-8 leading byte, including ASCII.
	list(FILTER code_points EXCLUDE REGEX "^[89ab]")
	list(LENGTH code_points char_count)
	if(char_count GREATER max_chars)
		message(FATAL_ERROR "Invalid build-profile.json: ${field} exceeds ${max_chars} characters")
	endif()
	string(REGEX REPLACE "([0-9a-f][0-9a-f])" [=[\\x\1]=] literal "${bytes}")
	string(LENGTH "${value}" byte_count)
	set(profile_${field}_cpp "\"${literal}\"" PARENT_SCOPE)
	set(profile_${field}_bytes "${byte_count}" PARENT_SCOPE)
endfunction()

profile_cpp_string("${profile_title}" title 40)
profile_cpp_string("${profile_note}" note 160)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/build_profile.hpp" CONTENT [=[
#pragma once
#include <string_view>

namespace waffle::buildProfile {
inline constexpr std::string_view title{@profile_title_cpp@, @profile_title_bytes@};
inline constexpr std::string_view note{@profile_note_cpp@, @profile_note_bytes@};
inline constexpr std::string_view newGame = "@profile_ruleset@";
}
]=] @ONLY)
