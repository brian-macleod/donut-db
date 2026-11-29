// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>

namespace storage {

// Converts keys to and from the raw bytes stored in a node cell. Specialize
// this for key types that are not trivially copyable, or that need a different
// encoding.
template <typename T, typename Enable = void>
struct KeySerializer;

// Fixed-size keys (integers, floats, plain structs): stored as-is.
template <typename T>
struct KeySerializer<T, std::enable_if_t<std::is_trivially_copyable_v<T>>> {
    static size_t Size(const T&) {
        return sizeof(T);
    }

    static void Serialize(const T& key, uint8_t* dest) {
        std::memcpy(dest, &key, sizeof(T));
    }

    static T Deserialize(const uint8_t* src, size_t) {
        T key;
        std::memcpy(&key, src, sizeof(T));
        return key;
    }
};

// Variable-length keys: the raw characters, no terminator.
template <>
struct KeySerializer<std::string> {
    static size_t Size(const std::string& key) {
        return key.size();
    }

    static void Serialize(const std::string& key, uint8_t* dest) {
        if (!key.empty()) {
            std::memcpy(dest, key.data(), key.size());
        }
    }

    static std::string Deserialize(const uint8_t* src, size_t size) {
        return std::string(reinterpret_cast<const char*>(src), size);
    }
};

} // namespace storage
