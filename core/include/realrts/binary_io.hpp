#pragma once

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <type_traits>
#include <vector>

namespace rts {

// 리틀 엔디언 플랫폼(x86-64/ARM64)을 전제로 한 단순 바이너리 직렬화
class BinaryWriter {
public:
    template <typename T>
    void write(const T& value)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto* bytes = reinterpret_cast<const char*>(&value);
        buffer_.insert(buffer_.end(), bytes, bytes + sizeof(T));
    }

    void writeString(const std::string& value)
    {
        write(static_cast<std::uint32_t>(value.size()));
        buffer_.insert(buffer_.end(), value.begin(), value.end());
    }

    template <typename T>
    void writeVector(const std::vector<T>& values)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        write(static_cast<std::uint64_t>(values.size()));
        if (!values.empty()) {
            const auto* bytes = reinterpret_cast<const char*>(values.data());
            buffer_.insert(buffer_.end(), bytes, bytes + sizeof(T) * values.size());
        }
    }

    void writeBytes(const std::vector<std::uint8_t>& bytes)
    {
        buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
    }

    void writeMagic(const char (&magic)[5]) { buffer_.insert(buffer_.end(), magic, magic + 4); }

    bool saveToFile(const std::filesystem::path& path) const
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file.write(buffer_.data(), static_cast<std::streamsize>(buffer_.size()));
        return static_cast<bool>(file);
    }

    const std::vector<char>& buffer() const { return buffer_; }

private:
    std::vector<char> buffer_;
};

class BinaryReader {
public:
    bool loadFromFile(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            ok_ = false;
            return false;
        }
        buffer_.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        pos_ = 0;
        ok_ = true;
        return true;
    }

    void assign(std::vector<char> data)
    {
        buffer_ = std::move(data);
        pos_ = 0;
        ok_ = true;
    }

    template <typename T>
    T read()
    {
        static_assert(std::is_trivially_copyable_v<T>);
        T value{};
        if (!require(sizeof(T))) {
            return value;
        }
        std::memcpy(&value, buffer_.data() + pos_, sizeof(T));
        pos_ += sizeof(T);
        return value;
    }

    std::string readString()
    {
        const auto size = read<std::uint32_t>();
        if (!require(size)) {
            return {};
        }
        std::string value(buffer_.data() + pos_, size);
        pos_ += size;
        return value;
    }

    template <typename T>
    std::vector<T> readVector()
    {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto count = read<std::uint64_t>();
        std::vector<T> values;
        if (!ok_ || count > (buffer_.size() - pos_) / sizeof(T)) {
            ok_ = false;
            return values;
        }
        values.resize(static_cast<std::size_t>(count));
        if (count > 0) {
            std::memcpy(values.data(), buffer_.data() + pos_, sizeof(T) * values.size());
            pos_ += sizeof(T) * values.size();
        }
        return values;
    }

    bool expectMagic(const char (&magic)[5])
    {
        if (!require(4) || std::memcmp(buffer_.data() + pos_, magic, 4) != 0) {
            ok_ = false;
            return false;
        }
        pos_ += 4;
        return true;
    }

    // 큰 원시 바이트 배열을 복사 없이 읽을 때 사용
    bool readBytes(std::vector<std::uint8_t>& out, std::size_t count)
    {
        if (!require(count)) {
            return false;
        }
        out.assign(buffer_.begin() + static_cast<std::ptrdiff_t>(pos_),
                   buffer_.begin() + static_cast<std::ptrdiff_t>(pos_ + count));
        pos_ += count;
        return true;
    }

    bool ok() const { return ok_; }

private:
    bool require(std::size_t bytes)
    {
        if (!ok_ || buffer_.size() - pos_ < bytes) {
            ok_ = false;
            return false;
        }
        return true;
    }

    std::vector<char> buffer_;
    std::size_t pos_ = 0;
    bool ok_ = false;
};

}  // namespace rts
