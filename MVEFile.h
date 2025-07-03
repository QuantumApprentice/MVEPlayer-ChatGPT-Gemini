#pragma once

#include <string>
#include <fstream>
#include <vector>
#include <cstdint>

struct MVEChunk {
    uint16_t length;
    uint16_t type;
    std::vector<uint8_t> data;
};

class MVEFile {
public:
    explicit MVEFile(const std::string& filename);
    bool isValid() const;
    bool readNextChunk(MVEChunk& chunk);

private:
    std::ifstream file;
    bool valid = false;

    bool readHeader();
    uint16_t readWord();
};
