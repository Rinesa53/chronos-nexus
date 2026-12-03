#include "JsonWriter.h"
#include <cassert>
#include <sstream>
#include <vector>
#include <iostream>
using namespace chronos;
int main() {
    std::ostringstream out;
    { JsonObject object(out); object.text("s", "a\n\"b\\c\t"); object.number("n", 2); object.boolean("b", true);
      object.raw("ids", [](std::ostream& stream) { jsonArray(stream, std::vector<int>{1,2}, [](std::ostream& item, int id) { item << id; }); }); }
    assert(out.str() == "{\"s\":\"a\\n\\\"b\\\\c\\t\",\"n\":2,\"b\":true,\"ids\":[1,2]}");
    std::cout << "All JSON writer tests passed!\n";
}
