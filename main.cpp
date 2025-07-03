#include "MVEFile.h"
#include "MVEOpcode.h"
#include "VideoBuffer.h"
#include <iostream>
#include <memory>

std::unique_ptr<VideoBuffer> videoBuffer;
void handleOpcode05(const MVEOpcode& op);

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <filename.mve>\n";
        return 1;
    }

    MVEFile mve(argv[1]);

    if (!mve.isValid()) {
        std::cerr << "Failed to open or validate MVE file.\n";
        return 1;
    }

    MVEChunk chunk;
    int count = 0;

    while (mve.readNextChunk(chunk)) {
        std::cout << "Chunk #" << count++
                  << ": type=" << std::hex << chunk.type
                  << ", length=" << std::dec << chunk.length << "\n";

        auto opcodes = parseOpcodes(chunk.data);
        std::cout << "  Opcodes in chunk: " << opcodes.size() << "\n";
        for (const auto& op : opcodes) {
            std::cout << "    Opcode type: 0x" << std::hex << (int)op.type
                    << ", version: " << std::dec << (int)op.version
                    << ", length: " << op.data.size() << "\n";
            if (op.type == 0x05) {
                handleOpcode05(op);
            }
        }
    }

    return 0;
}

void handleOpcode05(const MVEOpcode& op) {
    const auto& d = op.data;

    if (d.size() < 4) {
        std::cerr << "Invalid opcode 0x05 (too short)\n";
        return;
    }

    uint16_t width  = d[0] | (d[1] << 8);
    uint16_t height = d[2] | (d[3] << 8);

    std::cout << "Video buffer: " << width << "x" << height << "\n";

    videoBuffer = std::make_unique<VideoBuffer>(width, height);
}
