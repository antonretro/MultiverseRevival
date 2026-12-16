#pragma once
// A-86: read a key from theme / style data without throwing. json::value() throws type_error 306 on a non-object and 302
// when the stored type is wrong (a fan or hand-edited ThemeSettings with "true" as a string, a number for a name); a
// throw there stopped the level from opening (build 7: crashed). Missing, null or wrong-typed keys give the default.
#include <string>
#include <nlohmann/json.hpp>

namespace mvr {
template <class V>
V jsonGet(const nlohmann::json& j, const char* key, V def) {
    if (!j.is_object()) return def;
    const auto it = j.find(key);
    if (it == j.end() || it->is_null()) return def;
    try { return it->get<V>(); } catch (const nlohmann::json::exception&) { return def; }
}
inline std::string jsonGet(const nlohmann::json& j, const char* key, const char* def) { return jsonGet<std::string>(j, key, def); }
}  // namespace mvr
