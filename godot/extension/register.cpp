#include <gdextension_interface.h>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

#include "flight.hpp"
#include "screens.hpp"
#include "sound.hpp"

namespace {

void start(godot::ModuleInitializationLevel level) {
    if (level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(ShooterSound);
        GDREGISTER_CLASS(ShooterSoundPlayback);
        GDREGISTER_CLASS(ShooterFlight);
        GDREGISTER_CLASS(ShooterScreens);
    }
}

void stop(godot::ModuleInitializationLevel) {}

}  // namespace

extern "C" GDExtensionBool GDE_EXPORT shooter_init(GDExtensionInterfaceGetProcAddress get, GDExtensionClassLibraryPtr library,
                                                    GDExtensionInitialization* out) {
    const godot::GDExtensionBinding::InitObject init(get, library, out);
    init.register_initializer(start);
    init.register_terminator(stop);
    init.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
