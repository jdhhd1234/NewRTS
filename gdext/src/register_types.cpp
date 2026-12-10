#include "rts_map.hpp"
#include "rts_sim.hpp"

#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

namespace {

void initializeRealRts(ModuleInitializationLevel level)
{
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }
    GDREGISTER_CLASS(realrts_gd::RtsMap);
    GDREGISTER_CLASS(realrts_gd::RtsSim);
}

void uninitializeRealRts(ModuleInitializationLevel level)
{
    (void)level;
}

}  // namespace

extern "C" {
GDExtensionBool GDE_EXPORT realrts_library_init(GDExtensionInterfaceGetProcAddress get_proc_address,
                                                GDExtensionClassLibraryPtr library,
                                                GDExtensionInitialization* initialization)
{
    GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
    init.register_initializer(initializeRealRts);
    init.register_terminator(uninitializeRealRts);
    init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
}
