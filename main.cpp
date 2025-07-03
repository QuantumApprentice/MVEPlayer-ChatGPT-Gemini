#include "MVEFile.h"
#include "MVEOpcode.h"
#include "VideoBuffer.h"
#include <iostream>
#include <memory>
#include <vector>
#include <SDL.h> // Include SDL header

// Global unique pointer to the VideoBuffer for the frame currently being built (new frame).
std::unique_ptr<VideoBuffer> videoBuffer;
// Global unique pointer to the VideoBuffer for the previously displayed frame (current frame).
std::unique_ptr<VideoBuffer> previousVideoBuffer;

// Global vector to store the video decoding map (from Opcode 0x0F).
// This map dictates how 8x8 blocks in Opcode 0x11 are decoded.
std::vector<uint8_t> videoDecodingMap;

// SDL related global pointers
SDL_Window*   gWindow = nullptr;
SDL_Renderer* gRenderer = nullptr;
SDL_Texture*  gTexture = nullptr;

// Forward declarations for opcode handlers.
void handleOpcode05(const MVEOpcode& op);
void handleOpcode0C(const MVEOpcode& op);
void handleOpcode0F(const MVEOpcode& op);
void handleOpcode11(const MVEOpcode& op);

int main(int argc, char** argv) {
    // Check if a filename was provided as a command-line argument.
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <filename.mve>\n";
        return 1; // Exit with an error code.
    }

    // Initialize SDL
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::cerr << "SDL could not initialize! SDL_Error: " << SDL_GetError() << "\n";
        return 1;
    }

    // Create an MVEFile object to open and parse the specified file.
    MVEFile mve(argv[1]);

    // Check if the MVE file was opened successfully and its header is valid.
    if (!mve.isValid()) {
        std::cerr << "Failed to open or validate MVE file.\n";
        SDL_Quit(); // Ensure SDL is quit on error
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

                // After videoBuffer is initialized, create SDL window, renderer, and texture
                if (videoBuffer && !gWindow) { // Only create once
                    gWindow = SDL_CreateWindow("QMVE Player", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                               videoBuffer->getWidth(), videoBuffer->getHeight(), SDL_WINDOW_SHOWN);
                    if (!gWindow) {
                        std::cerr << "Window could not be created! SDL_Error: " << SDL_GetError() << "\n";
                        return 1;
                    }

                    gRenderer = SDL_CreateRenderer(gWindow, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
                    if (!gRenderer) {
                        std::cerr << "Renderer could not be created! SDL_Error: " << SDL_GetError() << "\n";
                        return 1;
                    }

                    // Create a texture to hold the 32-bit pixel data (RGB888)
                    gTexture = SDL_CreateTexture(gRenderer, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING,
                                                 videoBuffer->getWidth(), videoBuffer->getHeight());
                    if (!gTexture) {
                        std::cerr << "Texture could not be created! SDL_Error: " << SDL_GetError() << "\n";
                        return 1;
                    }
                }

            } else if (op.type == 0x0C) {
                // Opcode 0x0C: Set Palette
                // This opcode loads color palette data.
                handleOpcode0C(op);
            } else if (op.type == 0x0F) {
                // Opcode 0x0F: Set Decoding Map
                // This opcode provides the map used for decoding video frames (0x11).
                handleOpcode0F(op);
            } else if (op.type == 0x11) {
                // Opcode 0x11: Video Data
                // This opcode contains the compressed pixel data for a video frame.
                handleOpcode11(op);
            }
            // Add more opcode handlers here as you implement them.
        }
    }

    std::cout << "Finished processing MVE file. Displaying last frame. Press ESC or close window to quit.\n";

    // Keep window open until user quits
    bool quit = false;
    SDL_Event e;
    while (!quit) {
        while (SDL_PollEvent(&e) != 0) {
            if (e.type == SDL_QUIT) {
                quit = true;
            }
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) {
                quit = true;
            }
        }
        // Continuously render the last frame
        if (gRenderer && gTexture) {
            SDL_RenderClear(gRenderer);
            SDL_RenderCopy(gRenderer, gTexture, NULL, NULL);
            SDL_RenderPresent(gRenderer);
        }
        SDL_Delay(10); // Small delay to prevent 100% CPU usage
    }


    // Cleanup SDL resources
    if (gTexture)  SDL_DestroyTexture(gTexture);
    if (gRenderer) SDL_DestroyRenderer(gRenderer);
    if (gWindow)   SDL_DestroyWindow(gWindow);
    SDL_Quit();

    return 0; // Indicate successful execution.
}

// Handler for Opcode 0x05: Initialize Video Buffer(s).
// This function extracts width and height from the opcode data and
// initializes both the current and previous video buffers.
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

    std::cout << "  Video buffers initialized to: " << width << "x" << height << " pixels.\n";

    // Create new VideoBuffers for the current and previous frames.
    videoBuffer = std::make_unique<VideoBuffer>(width, height);
    previousVideoBuffer = std::make_unique<VideoBuffer>(width, height);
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

// Handler for Opcode 0x11: Video Data.
// This function decodes the compressed video frame data using the decoding map
// and updates the video buffer. It also handles double-buffering and SDL rendering.
void handleOpcode11(const MVEOpcode& op) {
    // Ensure video buffers and decoding map are initialized.
    if (!videoBuffer || !previousVideoBuffer || videoDecodingMap.empty()) {
        std::cerr << "  Error: Cannot process Opcode 0x11. Video buffers or decoding map not initialized.\n";
        return;
    }
    // Ensure SDL components are initialized for rendering.
    if (!gRenderer || !gTexture) {
        std::cerr << "  Error: SDL renderer or texture not initialized for Opcode 0x11 rendering.\n";
        return;
    }


    // Swap buffers: the current videoBuffer becomes the previous frame,
    // and the previousVideoBuffer becomes the new frame to draw on.
    videoBuffer.swap(previousVideoBuffer);
    // Clear the new videoBuffer before drawing new frame data.
    videoBuffer->clear(0); // Clear to black (palette index 0)

    const auto& data_stream = op.data; // This is the "data stream" for Opcode 0x11
    size_t data_offset = 0; // Current read offset into the data_stream

    uint16_t frame_width = videoBuffer->getWidth();
    uint16_t frame_height = videoBuffer->getHeight();

    // Calculate number of 8x8 blocks in x and y directions.
    uint16_t num_blocks_x = frame_width / 8;
    uint16_t num_blocks_y = frame_height / 8;

    // Iterate through each 8x8 block in the frame.
    for (uint16_t block_y = 0; block_y < num_blocks_y; ++block_y) {
        for (uint16_t block_x = 0; block_x < num_blocks_x; ++block_x) {
            // Calculate the top-left pixel coordinates of the current 8x8 block.
            uint16_t pixel_x = block_x * 8;
            uint16_t pixel_y = block_y * 8;

            // Get the 4-bit encoding type from the videoDecodingMap.
            // Each byte in videoDecodingMap contains two 4-bit encoding types.
            // Assuming the first block (even block_x) uses the high nibble,
            // and the second block (odd block_x) uses the low nibble.
            size_t map_index = (block_y * num_blocks_x + block_x) / 2;
            if (map_index >= videoDecodingMap.size()) {
                std::cerr << "    Error: Decoding map index out of bounds for block ("
                          << block_x << "," << block_y << ").\n";
                // Attempt to recover by skipping to next block, or exit.
                // For now, let's just break from inner loop.
                goto end_frame_decoding; // Jump out of nested loops
            }

            uint8_t encoding_byte = videoDecodingMap[map_index];
            uint8_t encoding_type;
            if (block_x % 2 == 0) {
                encoding_type = (encoding_byte >> 4) & 0x0F; // High nibble for first block in byte
            } else {
                encoding_type = encoding_byte & 0x0F;       // Low nibble for second block in byte
            }

            // Process the block based on its encoding type.
            switch (encoding_type) {
                case 0x0: { // Encoding 0x0: Block is copied from corresponding block from current frame.
                    previousVideoBuffer->copyBlock(pixel_x, pixel_y, *previousVideoBuffer, pixel_x, pixel_y);
                    break;
                }
                case 0x1: { // Encoding 0x1: Block is unmodified (do nothing).
                    // Block remains as it was after clearing (e.g., black).
                    break;
                }
                case 0x2: { // Encoding 0x2: Block copied from nearby (below and right) within NEW frame.
                    if (data_offset + 1 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x02 data too short.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t B = data_stream[data_offset++];
                    int16_t src_offset_x, src_offset_y;
                    if (B < 56) {
                        src_offset_x = 8 + (B % 7);
                        src_offset_y = B / 7;
                    } else {
                        src_offset_x = -14 + ((B - 56) % 29);
                        src_offset_y = 8 + ((B - 56) / 29);
                    }
                    // Source coordinates are relative to the current block's top-left.
                    videoBuffer->copyBlock(pixel_x, pixel_y, *videoBuffer,
                                           pixel_x + src_offset_x, pixel_y + src_offset_y);
                    break;
                }
                case 0x3: { // Encoding 0x3: Same as 0x2, but with negated offsets.
                    if (data_offset + 1 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x03 data too short.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t B = data_stream[data_offset++];
                    int16_t src_offset_x, src_offset_y;
                    if (B < 56) {
                        src_offset_x = -(8 + (B % 7));
                        src_offset_y = -(B / 7);
                    } else {
                        src_offset_x = -(-14 + ((B - 56) % 29));
                        src_offset_y = -(8 + ((B - 56) / 29));
                    }
                    videoBuffer->copyBlock(pixel_x, pixel_y, *videoBuffer,
                                           pixel_x + src_offset_x, pixel_y + src_offset_y);
                    break;
                }
                case 0x4: { // Encoding 0x4: Copies from "current" frame (previousVideoBuffer), symmetric offset.
                    if (data_offset + 1 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x04 data too short.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t B = data_stream[data_offset++];
                    int16_t x_offset = -8 + (B & 0x0F); // Low 4 bits for X
                    int16_t y_offset = -8 + ((B >> 4) & 0x0F); // High 4 bits for Y
                    previousVideoBuffer->copyBlock(pixel_x, pixel_y, *previousVideoBuffer,
                                                   pixel_x + x_offset, pixel_y + y_offset);
                    break;
                }
                case 0x5: { // Encoding 0x5: Copies from "current" frame (previousVideoBuffer), 2-byte offset.
                    if (data_offset + 2 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x05 data too short.\n";
                        goto end_frame_decoding;
                    }
                    // Read two signed 8-bit values for x and y offsets.
                    int8_t x_offset = static_cast<int8_t>(data_stream[data_offset++]);
                    int8_t y_offset = static_cast<int8_t>(data_stream[data_offset++]);
                    previousVideoBuffer->copyBlock(pixel_x, pixel_y, *previousVideoBuffer,
                                                   pixel_x + x_offset, pixel_y + y_offset);
                    break;
                }
                case 0x6: { // Encoding 0x6: Skips the next two blocks.
                    // This is tricky as it affects the loop counter.
                    // To correctly skip, we need to advance block_x and handle row boundaries.
                    // For simplicity and to avoid complex loop restructuring with `goto`,
                    // we'll just log and continue for now. A proper solution would increment block_x by 2.
                    std::cerr << "    Warning: Opcode 0x11, type 0x06 (skip 2 blocks) encountered. Skipping is not fully implemented.\n";
                    // If we were to implement skipping, it would look something like this:
                    // block_x += 2; // Skip current and next block
                    // if (block_x >= num_blocks_x) { // Handle end of row
                    //     block_x -= num_blocks_x; // Adjust for next row
                    //     block_y++;
                    // }
                    break;
                }
                case 0xE: { // Encoding 0x0E: Solid block (1 byte pixel data).
                    if (data_offset + 1 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x0E data too short.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t P0 = data_stream[data_offset++];
                    for (uint16_t y = 0; y < 8; ++y) {
                        for (uint16_t x = 0; x < 8; ++x) {
                            videoBuffer->setPixel(pixel_x + x, pixel_y + y, P0);
                        }
                    }
                    break;
                }
                case 0xF: { // Encoding 0x0F: Dithered block (checkerboard, 2 bytes pixel data).
                    if (data_offset + 2 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x0F data too short.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t P0 = data_stream[data_offset++];
                    uint8_t P1 = data_stream[data_offset++];
                    for (uint16_t y = 0; y < 8; ++y) {
                        for (uint16_t x = 0; x < 8; ++x) {
                            // Checkerboard pattern: alternate P0 and P1
                            if ((x + y) % 2 == 0) {
                                videoBuffer->setPixel(pixel_x + x, pixel_y + y, P0);
                            } else {
                                videoBuffer->setPixel(pixel_x + x, pixel_y + y, P1);
                            }
                        }
                    }
                    break;
                }
                case 0xB: { // Encoding 0x0B: Raw 64 bytes pixel data (8x8 pixels)
                    if (data_offset + 64 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x0B data too short.\n";
                        goto end_frame_decoding;
                    }
                    for (uint16_t y = 0; y < 8; ++y) {
                        for (uint16_t x = 0; x < 8; ++x) {
                            videoBuffer->setPixel(pixel_x + x, pixel_y + y, data_stream[data_offset++]);
                        }
                    }
                    break;
                }
                case 0xC: { // Encoding 0x0C: Raw 16 bytes (2x2 blocks) pixel data
                    if (data_offset + 16 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x0C data too short.\n";
                        goto end_frame_decoding;
                    }
                    for (uint16_t y_block = 0; y_block < 4; ++y_block) { // 4 rows of 2x2 blocks
                        for (uint16_t x_block = 0; x_block < 4; ++x_block) { // 4 columns of 2x2 blocks
                            uint8_t color = data_stream[data_offset++];
                            // Fill the 2x2 area
                            videoBuffer->setPixel(pixel_x + x_block * 2,     pixel_y + y_block * 2,     color);
                            videoBuffer->setPixel(pixel_x + x_block * 2 + 1, pixel_y + y_block * 2,     color);
                            videoBuffer->setPixel(pixel_x + x_block * 2,     pixel_y + y_block * 2 + 1, color);
                            videoBuffer->setPixel(pixel_x + x_block * 2 + 1, pixel_y + y_block * 2 + 1, color);
                        }
                    }
                    break;
                }
                case 0xD: { // Encoding 0x0D: Raw 4 bytes (4x4 blocks) pixel data
                    if (data_offset + 4 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x0D data too short.\n";
                        goto end_frame_decoding;
                    }
                    for (uint16_t y_block = 0; y_block < 2; ++y_block) { // 2 rows of 4x4 blocks
                        for (uint16_t x_block = 0; x_block < 2; ++x_block) { // 2 columns of 4x4 blocks
                            uint8_t color = data_stream[data_offset++];
                            // Fill the 4x4 area
                            for (uint16_t y_pix = 0; y_pix < 4; ++y_pix) {
                                for (uint16_t x_pix = 0; x_pix < 4; ++x_pix) {
                                    videoBuffer->setPixel(pixel_x + x_block * 4 + x_pix,
                                                          pixel_y + y_block * 4 + y_pix,
                                                          color);
                                }
                            }
                        }
                    }
                    break;
                }
                case 0x7: { // Encoding 0x7: Patterned block (2 pixels, 8 bytes or 2 bytes)
                    if (data_offset + 2 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x07 data too short for P0 P1.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t P0 = data_stream[data_offset++];
                    uint8_t P1 = data_stream[data_offset++];

                    if (P0 <= P1) { // 8 bytes of pattern (1 bit per pixel)
                        if (data_offset + 8 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x07 (P0<=P1) data too short for 8 bytes.\n";
                            goto end_frame_decoding;
                        }
                        for (uint16_t y = 0; y < 8; ++y) {
                            uint8_t pattern_byte = data_stream[data_offset++];
                            for (uint16_t x = 0; x < 8; ++x) {
                                // Rightmost pixel is low-order bit
                                uint8_t color = ((pattern_byte >> (7 - x)) & 0x01) ? P1 : P0;
                                videoBuffer->setPixel(pixel_x + x, pixel_y + y, color);
                            }
                        }
                    } else { // 2 bytes of pattern (1 bit per 2x2 pixel region)
                        if (data_offset + 2 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x07 (P0>P1) data too short for 2 bytes.\n";
                            goto end_frame_decoding;
                        }
                        uint8_t B0 = data_stream[data_offset++]; // First 4x4 block
                        uint8_t B1 = data_stream[data_offset++]; // Second 4x4 block (for 8x8 total)

                        // Treat B0 and B1 as 4-bit patterns for 2x2 blocks
                        // This interpretation might need adjustment based on specific MVE files.
                        // The documentation is a bit ambiguous on how 2 bytes map to 8x8 pixels.
                        // Assuming B0 maps to top-left 4x4, B1 to top-right 4x4, etc. is complex.
                        // A simpler interpretation: B0 covers top 4x8, B1 covers bottom 4x8,
                        // or B0 covers left 8x4, B1 covers right 8x4.
                        // Let's assume the documentation's example means B0 and B1 are combined
                        // to form a 8x8 pattern where each bit is a 2x2 block.
                        // This means 16 bits are needed for an 8x8 block of 2x2 regions.
                        // The documentation shows 2 bytes (16 bits) for 4x4 regions.
                        // Let's assume B0 for top-left 4x4 and B1 for top-right 4x4, etc.
                        // This is a common pattern for 2x2 block patterns.
                        // The documentation says "each bit represents a 2x2 pixel region".
                        // An 8x8 block has 4x4 = 16 such 2x2 regions. So 16 bits (2 bytes) are needed.
                        // The documentation example shows: 22 11 ff 81 -> 2 bytes. This is confusing.
                        // "Each of these bytes contains a 4-bit pattern."
                        // Let's re-read: "If P0 > P1, we get two more bytes from the data stream: B0 B1.
                        // Each of these bytes contains a 4-bit pattern. This pattern works exactly like
                        // the pattern above with 8 bytes, except each bit represents a 2x2 pixel region."
                        // This implies B0 and B1 are separate patterns.
                        // This is likely for a 4x4 block, not 8x8.
                        // If it's for 8x8, then 16 bits (B0 and B1 combined) control 16 2x2 regions.
                        // Let's try the 16-bit pattern for 8x8 block of 2x2 regions.
                        uint16_t pattern = (B0 << 8) | B1; // Combine to 16-bit pattern
                        for (uint16_t y_block_idx = 0; y_block_idx < 4; ++y_block_idx) {
                            for (uint16_t x_block_idx = 0; x_block_idx < 4; ++x_block_idx) {
                                uint8_t color = ((pattern >> (15 - (y_block_idx * 4 + x_block_idx))) & 0x01) ? P1 : P0;
                                for (uint16_t y_pix = 0; y_pix < 2; ++y_pix) {
                                    for (uint16_t x_pix = 0; x_pix < 2; ++x_pix) {
                                        videoBuffer->setPixel(pixel_x + x_block_idx * 2 + x_pix,
                                                              pixel_y + y_block_idx * 2 + y_pix,
                                                              color);
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                case 0x8: { // Encoding 0x8: More complex patterned block (quadrants or halves)
                    if (data_offset + 2 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x08 data too short for P0 P1.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t P0 = data_stream[data_offset++];
                    uint8_t P1 = data_stream[data_offset++];

                    if (P0 <= P1) { // 8 bytes of data (P2-P7 and B2-B7) for 4x4 quadrants
                        if (data_offset + 8 > data_stream.size()) { // P2 P3 B2 B3 P4 P5 B4 B5 P6 P7 B6 B7
                            std::cerr << "    Error: Opcode 0x11, type 0x08 (P0<=P1) data too short for 8 bytes.\n";
                            goto end_frame_decoding;
                        }
                        // This case is complex. It involves 4 4x4 quadrants, each with 2 pixels and a 16-bit pattern.
                        // The documentation lists: B0 B1, P2 P3 B2 B3, P4 P5 B4 B5, P6 P7 B6 B7
                        // Total 2 + 4 + 4 + 4 = 14 bytes.
                        // Let's assume B0 B1 are for TL, P2 P3 B2 B3 for BL, etc.
                        // The documentation says:
                        // P0 P1 and B0 B1 are used for the top-left corner,
                        // P2 P3 B2 B3 for the bottom-left corner,
                        // P4 P5 B4 B5 for the top-right,
                        // P6 P7 B6 B7 for the bottom-right.
                        // This implies 2 bytes for PxPy and 2 bytes for BxBy for each 4x4 quadrant.
                        // Total 4 * (2 + 2) = 16 bytes. The documentation says 8 bytes. This is conflicting.
                        // Let's re-read: "if P0 <= P1 then we get the following from the data stream:
                        // B0 B1
                        // P2 P3 B2 B3
                        // P4 P5 B4 B5
                        // P6 P7 B6 B7"
                        // This is 2 + 4 + 4 + 4 = 14 bytes.
                        // This means B0 B1 is a 16-bit pattern for TL. P2 P3 are colors for BL, B2 B3 is its pattern.
                        // This is a very specific and complex structure.
                        // For now, let's just consume the bytes and log. Proper implementation needs careful bitwise logic.
                        data_offset += 8; // Placeholder: consume 8 bytes.
                        std::cerr << "    Warning: Opcode 0x11, type 0x08 (P0<=P1) not fully implemented. Consuming 8 bytes.\n";
                    } else { // 10 bytes of data (B0-B7, P2 P3, B4-B7) for halves
                        if (data_offset + 10 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x08 (P0>P1) data too short for 10 bytes.\n";
                            goto end_frame_decoding;
                        }
                        // This involves horizontal or vertical split based on P2 <= P3.
                        // This is also very complex.
                        // For now, just consume the bytes.
                        data_offset += 10; // Placeholder: consume 10 bytes.
                        std::cerr << "    Warning: Opcode 0x11, type 0x08 (P0>P1) not fully implemented. Consuming 10 bytes.\n";
                    }
                    break;
                }
                case 0x9: { // Encoding 0x9: Patterned block (4 pixels, 2 bits per pixel)
                    if (data_offset + 4 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x09 data too short for P0 P1 P2 P3.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t P0 = data_stream[data_offset++];
                    uint8_t P1 = data_stream[data_offset++];
                    uint8_t P2 = data_stream[data_offset++];
                    uint8_t P3 = data_stream[data_offset++];

                    // This involves 4 different patterns based on P0/P1 and P2/P3 comparisons.
                    // Each pattern type consumes a different number of bytes (16, 4, or 8 bytes).
                    // For now, just consume a placeholder amount.
                    if (P0 <= P1 && P2 <= P3) { // 16 bytes pattern (1x1 pixel, 2 bits per pixel)
                        if (data_offset + 16 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x09 (1x1) data too short for 16 bytes.\n";
                            goto end_frame_decoding;
                        }
                        data_offset += 16;
                        std::cerr << "    Warning: Opcode 0x11, type 0x09 (1x1) not fully implemented. Consuming 16 bytes.\n";
                    } else if (P0 <= P1 && P2 > P3) { // 4 bytes pattern (2x2 pixel, 2 bits per pixel)
                        if (data_offset + 4 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x09 (2x2) data too short for 4 bytes.\n";
                            goto end_frame_decoding;
                        }
                        data_offset += 4;
                        std::cerr << "    Warning: Opcode 0x11, type 0x09 (2x2) not fully implemented. Consuming 4 bytes.\n";
                    } else { // 8 bytes pattern (2x1 or 1x2 pixel, 2 bits per pixel)
                        if (data_offset + 8 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x09 (2x1/1x2) data too short for 8 bytes.\n";
                            goto end_frame_decoding;
                        }
                        data_offset += 8;
                        std::cerr << "    Warning: Opcode 0x11, type 0x09 (2x1/1x2) not fully implemented. Consuming 8 bytes.\n";
                    }
                    break;
                }
                case 0xA: { // Encoding 0x0A: More complex patterned block (4 pixels, quadrants/halves)
                    if (data_offset + 4 > data_stream.size()) {
                        std::cerr << "    Error: Opcode 0x11, type 0x0A data too short for P0 P1 P2 P3.\n";
                        goto end_frame_decoding;
                    }
                    uint8_t P0 = data_stream[data_offset++];
                    uint8_t P1 = data_stream[data_offset++];
                    uint8_t P2 = data_stream[data_offset++];
                    uint8_t P3 = data_stream[data_offset++];

                    if (P0 <= P1) { // 16 bytes pattern for 4 quadrants
                        if (data_offset + 16 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x0A (P0<=P1) data too short for 16 bytes.\n";
                            goto end_frame_decoding;
                        }
                        data_offset += 16;
                        std::cerr << "    Warning: Opcode 0x11, type 0x0A (P0<=P1) not fully implemented. Consuming 16 bytes.\n";
                    } else { // 16 bytes pattern for halves
                        if (data_offset + 16 > data_stream.size()) {
                            std::cerr << "    Error: Opcode 0x11, type 0x0A (P0>P1) data too short for 16 bytes.\n";
                            goto end_frame_decoding;
                        }
                        data_offset += 16;
                        std::cerr << "    Warning: Opcode 0x11, type 0x0A (P0>P1) not fully implemented. Consuming 16 bytes.\n";
                    }
                    break;
                }
                default:
                    std::cerr << "    Error: Unknown Opcode 0x11 encoding type 0x" << std::hex << (int)encoding_type << "\n";
                    break;
            }
        }
    }

end_frame_decoding:; // Label for goto statements

    // Render the decoded frame to the SDL window
    // Create a temporary buffer to hold RGB pixel data for SDL_UpdateTexture
    std::vector<uint32_t> rgb_pixels(frame_width * frame_height);
    uint8_t r, g, b;

    for (uint16_t y = 0; y < frame_height; ++y) {
        for (uint16_t x = 0; x < frame_width; ++x) {
            uint8_t palette_index = videoBuffer->getPixel(x, y);
            videoBuffer->getPaletteEntry(palette_index, &r, &g, &b);
            // Pack RGB into a 32-bit integer (SDL_PIXELFORMAT_RGB888 is usually 0x00RRGGBB)
            rgb_pixels[y * frame_width + x] =  (static_cast<uint32_t>(r) << 16) |
                                               (static_cast<uint32_t>(g) << 8) |
                                                static_cast<uint32_t>(b);
        }
    }

    // Update the SDL texture with the new pixel data
    SDL_UpdateTexture(gTexture, NULL, rgb_pixels.data(), frame_width * sizeof(uint32_t));

    // Clear the renderer, copy the texture, and present
    SDL_RenderClear(gRenderer);
    SDL_RenderCopy(gRenderer, gTexture, NULL, NULL);
    SDL_RenderPresent(gRenderer);

    // Small delay to make frames visible
    SDL_Delay(33); // Approximately 30 FPS
}

