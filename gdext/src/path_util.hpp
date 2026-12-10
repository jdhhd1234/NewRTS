#pragma once

#include <godot_cpp/variant/string.hpp>

#include <filesystem>

namespace realrts_gd {

// res:// · user:// 경로를 OS 경로로 바꾼 뒤 UTF-8 로 std::filesystem::path 를 만든다.
class PathUtil {
public:
    static std::filesystem::path toFsPath(const godot::String& path);
};

}  // namespace realrts_gd
