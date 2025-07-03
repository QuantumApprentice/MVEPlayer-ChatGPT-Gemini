#include "MVEFile.h"
#include "MVEOpcode.h"
#include <iostream>
#include <cstring>

MVEFile::MVEFile(const std::string& filename) {
    file.open(filename, std::ios::binary);
    if (file.is_open()) {
        valid = readHeader();
    }
}

bool MVEFile::isValid() const {
    return valid;
}

bool MVEFile::readHeader() {
    char header[20];
    file.read(header, 20);

    std::cout << "Read header bytes: ";
    for (int i = 0; i < 20; ++i) {
        std::printf("%02X ", static_cast<unsigned char>(header[i]));
    }
    std::cout << std::endl;

    static const char expected[20] = {
        'I', 'n', 't', 'e', 'r', 'p', 'l', 'a', 'y', ' ',
        'M', 'V', 'E', ' ', 'F', 'i', 'l', 'e', 0x1A, 0x00
    };

    if (memcmp(header, expected, 20) != 0) {
        std::cerr << "Header does not match expected.\n";
        return false;
    }

    file.ignore(6);  // skip the magic/version words
    return true;
}

uint16_t MVEFile::readWord() {
    uint8_t bytes[2];
    file.read(reinterpret_cast<char*>(bytes), 2);
    return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

bool MVEFile::readNextChunk(MVEChunk& chunk) {
    if (!file || file.eof()) return false;

    chunk.length = readWord();
    chunk.type = readWord();

    chunk.data.resize(chunk.length);
    file.read(reinterpret_cast<char*>(chunk.data.data()), chunk.length);

    return file.gcount() == chunk.length;
}
