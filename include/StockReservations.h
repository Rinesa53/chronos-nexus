#pragma once

#include <map>
#include <string>
#include <utility>

namespace chronos {

using StockReservations =
    std::map<std::pair<int, std::string>, double>;

}