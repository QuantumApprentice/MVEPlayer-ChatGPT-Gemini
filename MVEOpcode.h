#pragma once

#include <cstdint>
#include <vector>

struct MVEOpcode {
    uint8_t type;
    uint8_t version;
    std::vector<uint8_t> data;
};

std::vector<MVEOpcode> parseOpcodes(const std::vector<uint8_t>& chunkData);
