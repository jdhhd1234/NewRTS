#include "path_util.hpp"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/variant/char_string.hpp>

#include <string>

namespace realrts_gd {

std::filesystem::path PathUtil::toFsPath(const godot::String& path)
{
    const godot::String global = godot::ProjectSettings::get_singleton()->globalize_path(path);
    const godot::CharString utf8 = global.utf8();
    const auto* begin = reinterpret_cast<const char8_t*>(utf8.get_data());
    return std::filesystem::path(std::u8string(begin, begin + utf8.length()));
}

}  // namespace realrts_gd
