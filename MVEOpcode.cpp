#include "MVEOpcode.h"
#include <iostream>

std::vector<MVEOpcode> parseOpcodes(const std::vector<uint8_t>& chunkData) {
    std::vector<MVEOpcode> opcodes;
    size_t offset = 0;

    while (offset + 4 <= chunkData.size()) {
        uint16_t length = chunkData[offset] | (chunkData[offset + 1] << 8);
        uint8_t type = chunkData[offset + 2];
        uint8_t version = chunkData[offset + 3];

        if (offset + 4 + length > chunkData.size()) {
            std::cerr << "Malformed opcode: length exceeds chunk bounds.\n";
            break;
        }

        MVEOpcode opcode;
        opcode.type = type;
        opcode.version = version;
        opcode.data.insert(opcode.data.end(),
                           chunkData.begin() + offset + 4,
                           chunkData.begin() + offset + 4 + length);

        opcodes.push_back(opcode);
        offset += 4 + length;
    }

    return opcodes;
}
