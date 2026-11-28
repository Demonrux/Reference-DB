#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class FieldType : std::uint8_t {
    Integer = 1,
    Real = 2,
    Text = 3
};

struct Field {
    std::string name;
    FieldType type;
    std::uint32_t width = 0; // Для текста: максимальная длина в байтах.
};

using Record = std::vector<std::string>;
