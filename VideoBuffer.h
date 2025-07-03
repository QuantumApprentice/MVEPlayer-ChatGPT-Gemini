#pragma once

#include <vector>
#include <cstdint>
#include <array> // Added for std::array

class VideoBuffer {
public:
    // Constructor initializes width, height, and allocates buffer memory.
    VideoBuffer(uint16_t width, uint16_t height);

    // Clears the entire video buffer with a specified color index.
    void clear(uint8_t color = 0);

    // Returns a pointer to the raw pixel data of the video buffer.
    uint8_t* data();

    // Returns the width of the video buffer.
    uint16_t getWidth() const;

    // Returns the height of the video buffer.
    uint16_t getHeight() const;

    // Sets a specific palette entry.
    // index: The index of the palette entry to set (0-255).
    // r, g, b: The red, green, and blue components for the color (0-255).
    void setPaletteEntry(uint16_t index, uint8_t r, uint8_t g, uint8_t b);

    // Retrieves the RGB components for a given palette index.
    // index: The palette index to retrieve.
    // r, g, b: Pointers to store the retrieved red, green, and blue components.
    void getPaletteEntry(uint16_t index, uint8_t* r, uint8_t* g, uint8_t* b) const;

    // Sets the color index of a single pixel at (x, y) coordinates.
    // x, y: Coordinates of the pixel.
    // color_index: The 8-bit palette index to set.
    void setPixel(uint16_t x, uint16_t y, uint8_t color_index);

    // Gets the color index of a single pixel at (x, y) coordinates.
    // x, y: Coordinates of the pixel.
    // Returns the 8-bit palette index.
    uint8_t getPixel(uint16_t x, uint16_t y) const;

    // Copies an 8x8 block of pixels from a source buffer to this buffer.
    // dest_x, dest_y: Top-left coordinates in this buffer where the block will be copied.
    // src_buffer: The source VideoBuffer to copy from.
    // src_x, src_y: Top-left coordinates in the source buffer to copy from.
    void copyBlock(uint16_t dest_x, uint16_t dest_y,
                   const VideoBuffer& src_buffer, uint16_t src_x, uint16_t src_y);

private:
    uint16_t width;
    uint16_t height;
    std::vector<uint8_t> buffer;  // 8-bit palette index for each pixel

    // Stores the 256-entry palette, with each entry being 3 bytes (RGB).
    // Total size: 256 * 3 = 768 bytes.
    std::array<uint8_t, 256 * 3> palette;
};

