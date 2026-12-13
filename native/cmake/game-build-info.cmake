file(READ "${repository}/package.json" package)
string(JSON version GET "${package}" version)
execute_process(COMMAND "${git}" -C "${repository}" rev-parse --verify HEAD
	RESULT_VARIABLE result OUTPUT_VARIABLE commit OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT result STREQUAL "0")
	if(require_commit)
		message(FATAL_ERROR "Build metadata needs a Git checkout with a readable HEAD: ${repository}")
	endif()
	set(commit "unknown")
endif()
string(SUBSTRING "${commit}" 0 12 short_commit)
execute_process(COMMAND "${git}" -C "${repository}" rev-parse --abbrev-ref HEAD
	OUTPUT_VARIABLE branch OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
string(REPLACE "\"" "\\\"" branch "${branch}")
file(CONFIGURE OUTPUT "${output}" CONTENT [=[
#pragma once

namespace waffle::connected {
inline constexpr char gameVersion[] = "@version@";
inline constexpr char buildCommit[] = "@commit@";
inline constexpr char shortBuildCommit[] = "@short_commit@";
inline constexpr char buildBranch[] = "@branch@";
}
]=] @ONLY)
