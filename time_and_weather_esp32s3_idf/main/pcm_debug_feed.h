#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace app {

bool decodePcm16LeHex(std::string_view hex, std::vector<int16_t>& out, std::string* error = nullptr);

}  // namespace app
