#pragma once
#include <charconv>
#include <cmath>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
namespace chronos {
inline void jsonString(std::ostream& out, std::string_view text) {
    out.put('"');
    const char* hex = "0123456789abcdef";
    const char* start = text.data();
    const char* end = start;
    if (!text.empty()) end += text.size();
    for (const char* at = start; at != end; ++at) {
        const auto c = static_cast<unsigned char>(*at);
        if (c >= 32 && c != '"' && c != '\\') continue;
        if (at != start) out.write(start, at - start);
        if (c == '"' || c == '\\') out << '\\' << static_cast<char>(c);
        else if (c == '\n') out << "\\n";
        else if (c == '\r') out << "\\r";
        else if (c == '\t') out << "\\t";
        else out << "\\u00" << hex[c >> 4] << hex[c & 15];
        start = at + 1;
    }
    if (start != end) out.write(start, end - start);
    out.put('"');
}
class JsonObject {
    std::ostream& out;
    bool first = true;
    void key(std::string_view name) {
        if (!first) out << ',';
        first = false;
        jsonString(out, name); out << ':';
    }
public:
    explicit JsonObject(std::ostream& stream) : out(stream) { out << '{'; }
    ~JsonObject() { out << '}'; }
    template <typename T> void number(std::string_view name, T value) {
        if constexpr (std::is_floating_point_v<T>) {
            if (!std::isfinite(value)) throw std::overflow_error("Non-finite JSON number: " + std::string(name));
        }
        using Numeric = std::conditional_t<std::is_same_v<T, bool>, int, T>;
        char digits[128];
        const auto conversion = std::to_chars(digits, digits + sizeof(digits), static_cast<Numeric>(value));
        if (conversion.ec != std::errc{})
            throw std::overflow_error("Cannot encode JSON number: " + std::string(name));
        key(name);
        out.write(digits, conversion.ptr - digits);
    }
    void boolean(std::string_view name, bool value) { key(name); out << (value ? "true" : "false"); }
    void text(std::string_view name, std::string_view value) { key(name); jsonString(out, value); }
    template <typename F> void raw(std::string_view name, F writer) { key(name); writer(out); }
};
template <typename Range, typename Writer>
inline void jsonArray(std::ostream& out, const Range& values, Writer writer) {
    out << '['; bool first = true;
    for (const auto& value : values) {
        if (!first) out << ',';
        first = false; writer(out, value);
    }
    out << ']';
}
}
