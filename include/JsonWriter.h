#pragma once
#include <ostream>
#include <string>
namespace chronos {
inline void jsonString(std::ostream& out, const std::string& text) {
    out << '"';
    const char* hex = "0123456789abcdef";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') out << '\\' << static_cast<char>(c);
        else if (c == '\n') out << "\\n";
        else if (c == '\r') out << "\\r";
        else if (c == '\t') out << "\\t";
        else if (c < 32) out << "\\u00" << hex[c >> 4] << hex[c & 15];
        else out << static_cast<char>(c);
    }
    out << '"';
}
class JsonObject {
    std::ostream& out;
    bool first = true;
    void key(const std::string& name) {
        if (!first) out << ',';
        first = false;
        jsonString(out, name); out << ':';
    }
public:
    explicit JsonObject(std::ostream& stream) : out(stream) { out << '{'; }
    ~JsonObject() { out << '}'; }
    template <typename T> void number(const std::string& name, T value) { key(name); out << value; }
    void boolean(const std::string& name, bool value) { key(name); out << (value ? "true" : "false"); }
    void text(const std::string& name, const std::string& value) { key(name); jsonString(out, value); }
    template <typename F> void raw(const std::string& name, F writer) { key(name); writer(out); }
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
