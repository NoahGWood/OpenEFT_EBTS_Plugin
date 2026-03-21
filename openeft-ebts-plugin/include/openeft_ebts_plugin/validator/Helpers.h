#pragma once
#include <vector>
#include <string>
#include <algorithm>

namespace OpenEFT::validator
{
    inline static uint16_t ParseFieldId(const std::vector<uint8_t>& tag) {
        // Expect something like "2.001"
        // We only care about numeric portion after '.'
        auto dot = std::find(tag.begin(), tag.end(), '.');
        if (dot == tag.end())
            return 0;

        std::string num(dot + 1, tag.end());
        return static_cast<uint16_t>(std::stoi(num));
    }

} // namespace OpenEFT::validator
