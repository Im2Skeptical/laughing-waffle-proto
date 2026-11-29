# Inject only into the requested native checkout to exercise its actual save codec and replay.
function(waffle_add_save_portability_probe)
    set(native "${CMAKE_SOURCE_DIR}")
    add_executable(waffle_save_portability_probe
        "${WAFFLE_SAVE_PORTABILITY_SOURCE}"
        "${native}/src/app/connected_save.cpp")
    target_include_directories(waffle_save_portability_probe PRIVATE "${native}/src")
    target_compile_features(waffle_save_portability_probe PRIVATE cxx_std_20)
    target_link_libraries(waffle_save_portability_probe PRIVATE waffle_sim SDL3::SDL3-static)
    if(TARGET waffle_diagnostics)
        target_link_libraries(waffle_save_portability_probe PRIVATE waffle_diagnostics)
        target_compile_definitions(waffle_save_portability_probe PRIVATE WAFFLE_TEST_PORTABLE_IMPORT)
    endif()
    if(MINGW)
        target_link_options(waffle_save_portability_probe PRIVATE -static)
    endif()
endfunction()

cmake_language(DEFER CALL waffle_add_save_portability_probe)
