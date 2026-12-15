#pragma once
// Type-checked JSON field reads (Beta 7 review): nlohmann's j.value(key, def) throws type_error when the field exists with
// another type (a server or a hand-edited file sending "levels": "3"), and inside a detached worker thread that is
// std::terminate. jget returns `def` for a missing field, a wrong type, or a `j` that is not an object.
#include <string>
#include <type_traits>
#include <nlohmann/json.hpp>

namespace mvr {

template <class T>
T jget(const nlohmann::json& j, const std::string& key, T def) {
    if (!j.is_object()) return def;
    const auto it = j.find(key);
    if (it == j.end()) return def;
    if constexpr (std::is_same_v<T, nlohmann::json>) return *it;
    else if constexpr (std::is_same_v<T, bool>) return it->is_boolean() ? it->template get<bool>() : def;
    else if constexpr (std::is_arithmetic_v<T>) return it->is_number() ? it->template get<T>() : def;
    else return it->is_string() ? it->template get<std::string>() : def;
}

}  // namespace mvr
