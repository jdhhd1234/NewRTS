add_library(realrts_core STATIC
    src/active_table.cpp
    src/aggregation.cpp
    src/command.cpp
    src/entity_registry.cpp
    src/lod_system.cpp
    src/map_mesh.cpp
    src/orbat.cpp
    src/save_game.cpp
    src/scenario.cpp
    src/sim_clock.cpp
    src/simulation.cpp
    src/snapshot.cpp
    src/spatial_grid.cpp
    src/systems.cpp
    src/terrain_grid.cpp
    src/world_state.cpp
)
target_include_directories(realrts_core PUBLIC include)
target_compile_features(realrts_core PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(realrts_core PRIVATE /W4 /permissive-)
endif()
