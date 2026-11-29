set(package "${build}/package")
set(folder "${package}/Laughing-Waffle")
set(zip "${package}/Laughing-Waffle-win64.zip")
file(REAL_PATH "${build}" build_root)
file(REAL_PATH "${folder}" destination)
if(NOT destination STREQUAL "${build_root}/package/Laughing-Waffle")
	message(FATAL_ERROR "Package destination must be inside the build directory: ${destination}")
endif()
# Clear an old install so removed assets cannot leak into the ZIP.
file(REMOVE_RECURSE "${folder}")
execute_process(COMMAND "${CMAKE_COMMAND}" --install "${build}" --config "${config}"
	--prefix "${folder}" --component waffle-full-game COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${zip}.tmp" --format=zip -- Laughing-Waffle
	WORKING_DIRECTORY "${package}" COMMAND_ERROR_IS_FATAL ANY)
file(RENAME "${zip}.tmp" "${zip}")
message(STATUS "Windows Full game: ${folder}\nPortable ZIP: ${zip}")
