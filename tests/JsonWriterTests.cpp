#include "JsonWriter.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <limits>
#include <vector>
#include <iostream>
using namespace chronos;
int main() {
    std::ostringstream out;
    { JsonObject object(out); object.text("s", "a\n\"b\\c\t"); object.number("n", 2); object.boolean("b", true);
      object.raw("ids", [](std::ostream& stream) { jsonArray(stream, std::vector<int>{1,2}, [](std::ostream& item, int id) { item << id; }); }); }
    assert(out.str() == "{\"s\":\"a\\n\\\"b\\\\c\\t\",\"n\":2,\"b\":true,\"ids\":[1,2]}");
    std::ostringstream finite;
    {
        JsonObject object(finite);
        bool rejected = false;
        try { object.number("overflow", std::numeric_limits<double>::infinity()); }
        catch (const std::overflow_error&) { rejected = true; }
        assert(rejected);
        object.number("valid", 1.5);
    }
    assert(finite.str() == "{\"valid\":1.5}");
    std::ostringstream escaped;
    { JsonObject object(escaped); object.text("s", std::string("ab\0cd", 5)); }
    assert(escaped.str() == "{\"s\":\"ab\\u0000cd\"}");

    std::ostringstream roundTrip;
    const double exact = std::nextafter(1.0, 2.0);
    { JsonObject object(roundTrip); object.number("d", exact); object.number("i", UINT64_MAX); }
    const auto encoded = roundTrip.str();
    assert(std::stod(encoded.substr(5)) == exact);
    assert(encoded.ends_with("18446744073709551615}"));
    std::cout << "All JSON writer tests passed!\n";
}
