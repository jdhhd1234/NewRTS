add_library(realrts_gdext SHARED
    src/register_types.cpp
    src/rts_map.cpp
    src/rts_sim.cpp
    src/path_util.cpp
)
target_link_libraries(realrts_gdext PRIVATE realrts_core godot-cpp)
if(MSVC)
    target_compile_options(realrts_gdext PRIVATE /W4 /permissive-)
endif()

get_target_property(GODOTCPP_SUFFIX godot-cpp GODOTCPP_SUFFIX)
set(REALRTS_GAME_BIN "${CMAKE_SOURCE_DIR}/game/bin")
set_target_properties(realrts_gdext PROPERTIES
    PREFIX ""
    OUTPUT_NAME "realrts${GODOTCPP_SUFFIX}"
    LIBRARY_OUTPUT_DIRECTORY "$<1:${REALRTS_GAME_BIN}>"
    RUNTIME_OUTPUT_DIRECTORY "$<1:${REALRTS_GAME_BIN}>"
    PDB_OUTPUT_DIRECTORY "$<1:${REALRTS_GAME_BIN}>"
)
