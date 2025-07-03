#include "MVEFile.h"
#include "MVEOpcode.h"
#include "VideoBuffer.h"
#include <iostream>
#include <memory>
#include <vector> // Required for std::vector

// Global unique pointer to the VideoBuffer. This will hold the current video frame.
std::unique_ptr<VideoBuffer> videoBuffer;

// Global vector to store the video decoding map (from Opcode 0x0F).
// This map dictates how 8x8 blocks in Opcode 0x11 are decoded.
std::vector<uint8_t> videoDecodingMap;

// Forward declarations for opcode handlers.
void handleOpcode05(const MVEOpcode& op);
void handleOpcode0C(const MVEOpcode& op);
void handleOpcode0F(const MVEOpcode& op); // New handler for decoding map

int main(int argc, char** argv) {
    // Check if a filename was provided as a command-line argument.
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <filename.mve>\n";
        return 1; // Exit with an error code.
    }

    // Create an MVEFile object to open and parse the specified file.
    MVEFile mve(argv[1]);

    // Check if the MVE file was opened successfully and its header is valid.
    if (!mve.isValid()) {
        std::cerr << "Failed to open or validate MVE file.\n";
        return 1; // Exit with an error code.
    }

    MVEChunk chunk;
    int chunk_count = 0; // Counter for the number of processed chunks.

    // Loop through each chunk in the MVE file.
    while (mve.readNextChunk(chunk)) {
        std::cout << "Chunk #" << chunk_count++
                  << ": type=0x" << std::hex << chunk.type // Display chunk type in hex.
                  << ", length=" << std::dec << chunk.length << "\n"; // Display chunk length in decimal.

        // Parse the opcodes contained within the current chunk's data.
        auto opcodes = parseOpcodes(chunk.data);
        std::cout << "  Opcodes in chunk: " << opcodes.size() << "\n";

        // Iterate through each opcode found in the chunk.
        for (const auto& op : opcodes) {
            std::cout << "    Opcode type: 0x" << std::hex << (int)op.type
                    << ", version: " << std::dec << (int)op.version
                    << ", length: " << op.data.size() << "\n";

            // Handle different opcode types.
            if (op.type == 0x05) {
                // Opcode 0x05: Initialize Video Buffer(s)
                // This opcode sets up the dimensions of the video frame.
                handleOpcode05(op);
            } else if (op.type == 0x0C) {
                // Opcode 0x0C: Set Palette
                // This opcode loads color palette data.
                handleOpcode0C(op);
            } else if (op.type == 0x0F) {
                // Opcode 0x0F: Set Decoding Map
                // This opcode provides the map used for decoding video frames (0x11).
                handleOpcode0F(op);
            }
            // Add more opcode handlers here as you implement them.
        }
    }

    std::cout << "Finished processing MVE file.\n";
    return 0; // Indicate successful execution.
}

// Handler for Opcode 0x05: Initialize Video Buffer(s).
// This function extracts width and height from the opcode data and
// initializes the global videoBuffer unique_ptr.
void handleOpcode05(const MVEOpcode& op) {
    const auto& d = op.data;

    // Ensure the data has enough bytes for width and height (2 bytes each).
    if (d.size() < 4) {
        std::cerr << "Invalid opcode 0x05 (data too short).\n";
        return;
    }

    // Extract width (little-endian: d[0] is LSB, d[1] is MSB).
    uint16_t width  = d[0] | (d[1] << 8);
    // Extract height (little-endian: d[2] is LSB, d[3] is MSB).
    uint16_t height = d[2] | (d[3] << 8);

    std::cout << "  Video buffer initialized to: " << width << "x" << height << " pixels.\n";

    // Create a new VideoBuffer with the determined dimensions.
    // std::make_unique handles memory allocation and ensures proper destruction.
    videoBuffer = std::make_unique<VideoBuffer>(width, height);
}

// Handler for Opcode 0x0C: Set Palette.
// This function parses the palette data from the opcode and updates the
// VideoBuffer's internal palette.
void handleOpcode0C(const MVEOpcode& op) {
    const auto& d = op.data;

    // A palette opcode must have at least 4 bytes for pal-start and pal-count.
    if (d.size() < 4) {
        std::cerr << "Invalid opcode 0x0C (data too short for start/count).\n";
        return;
    }

    // Extract pal-start (little-endian WORD).
    uint16_t pal_start = d[0] | (d[1] << 8);
    // Extract pal-count (little-endian WORD).
    uint16_t pal_count = d[2] | (d[3] << 8);

    // Calculate the expected size of the palette data (3 bytes per entry).
    size_t expected_data_size = pal_count * 3;

    // Check if the opcode data contains enough bytes for the declared palette entries.
    // The actual palette data starts at offset 4 (after pal_start and pal_count).
    if (d.size() < 4 + expected_data_size) {
        std::cerr << "Invalid opcode 0x0C: declared palette data length ("
                  << expected_data_size << " bytes) exceeds actual data size ("
                  << (d.size() - 4) << " bytes).\n";
        return;
    }

    std::cout << "  Setting palette: start=" << pal_start << ", count=" << pal_count << "\n";

    // Ensure videoBuffer is initialized before attempting to set its palette.
    if (!videoBuffer) {
        std::cerr << "  Error: VideoBuffer not initialized before Opcode 0x0C.\n";
        return;
    }

    // Iterate through the palette data and set entries in the VideoBuffer.
    // The palette data starts at index 4 in the opcode's data vector.
    for (uint16_t i = 0; i < pal_count; ++i) {
        size_t data_offset = 4 + (i * 3); // 4 bytes for start/count, then 3 bytes per RGB
        uint8_t r = d[data_offset];
        uint8_t g = d[data_offset + 1];
        uint8_t b = d[data_offset + 2];

        // Set the palette entry in the VideoBuffer.
        // The index in the palette is pal_start + i.
        videoBuffer->setPaletteEntry(pal_start + i, r, g, b);
    }
}

// Handler for Opcode 0x0F: Set Decoding Map.
// This function takes the opcode's data and stores it as the global videoDecodingMap.
// This map is crucial for interpreting the pixel data in Opcode 0x11.
void handleOpcode0F(const MVEOpcode& op) {
    const auto& d = op.data;

    if (d.empty()) {
        std::cerr << "Invalid opcode 0x0F: data is empty.\n";
        return;
    }

    // Copy the entire data payload of the opcode into the global videoDecodingMap.
    videoDecodingMap = d;

    std::cout << "  Video decoding map (Opcode 0x0F) loaded with "
              << videoDecodingMap.size() << " bytes.\n";
}

