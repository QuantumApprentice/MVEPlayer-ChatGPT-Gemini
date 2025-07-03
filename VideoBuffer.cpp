#include "VideoBuffer.h"
#include <cstring> // For std::fill (though <algorithm> is more common for fill)
#include <algorithm> // For std::fill

// Constructor: Initializes the video buffer with specified width and height.
// The buffer stores 8-bit palette indices for each pixel.
VideoBuffer::VideoBuffer(uint16_t width, uint16_t height)
    : width(width), height(height), buffer(width * height)
{
    // Initialize the palette to black (0,0,0) for all entries.
    // This ensures a default state before any palette data is loaded.
    std::fill(palette.begin(), palette.end(), 0);
}

// Clears the entire video buffer, setting all pixel indices to a given color.
void VideoBuffer::clear(uint8_t color) {
    std::fill(buffer.begin(), buffer.end(), color);
}

// Returns a pointer to the raw underlying data of the video buffer.
// This is useful for direct manipulation or rendering.
uint8_t* VideoBuffer::data() {
    return buffer.data();
}

// Returns the width of the video buffer.
uint16_t VideoBuffer::getWidth() const {
    return width;
}

// Returns the height of the video buffer.
uint16_t VideoBuffer::getHeight() const {
    return height;
}

// Sets a specific palette entry at the given index with the provided RGB values.
// The palette is a 256-entry array, where each entry is an RGB triplet.
void VideoBuffer::setPaletteEntry(uint16_t index, uint8_t r, uint8_t g, uint8_t b) {
    // Ensure the index is within the valid range (0-255).
    if (index < 256) {
        // Calculate the starting offset for this palette entry in the array.
        // Each entry takes 3 bytes (R, G, B).
        size_t offset = index * 3;
        palette[offset] = r;     // Red component
        palette[offset + 1] = g; // Green component
        palette[offset + 2] = b; // Blue component
    } else {
        // Optionally, add error handling or a warning for out-of-bounds access.
        // For now, we'll just ignore invalid indices.
    }
}

// Retrieves the RGB components for a given palette index.
void VideoBuffer::getPaletteEntry(uint16_t index, uint8_t* r, uint8_t* g, uint8_t* b) const {
    if (index < 256) {
        size_t offset = index * 3;
        *r = palette[offset];
        *g = palette[offset + 1];
        *b = palette[offset + 2];
    } else {
        // For invalid indices, return black or handle error appropriately.
        *r = 0;
        *g = 0;
        *b = 0;
    }
}

// Sets the color index of a single pixel at (x, y) coordinates.
void VideoBuffer::setPixel(uint16_t x, uint16_t y, uint8_t color_index) {
    // Ensure coordinates are within bounds.
    if (x < width && y < height) {
        buffer[y * width + x] = color_index;
    }
}

// Gets the color index of a single pixel at (x, y) coordinates.
uint8_t VideoBuffer::getPixel(uint16_t x, uint16_t y) const {
    // Ensure coordinates are within bounds.
    if (x < width && y < height) {
        return buffer[y * width + x];
    }
    return 0; // Return default color (e.g., black) for out-of-bounds access.
}

// Copies an 8x8 block of pixels from a source buffer to this buffer.
void VideoBuffer::copyBlock(uint16_t dest_x, uint16_t dest_y,
                           const VideoBuffer& src_buffer, uint16_t src_x, uint16_t src_y) {
    // Iterate over the 8x8 block.
    for (uint16_t y_offset = 0; y_offset < 8; ++y_offset) {
        for (uint16_t x_offset = 0; x_offset < 8; ++x_offset) {
            // Calculate source and destination pixel coordinates.
            uint16_t current_src_x = src_x + x_offset;
            uint16_t current_src_y = src_y + y_offset;
            uint16_t current_dest_x = dest_x + x_offset;
            uint16_t current_dest_y = dest_y + y_offset;

            // Get pixel from source and set to destination, with boundary checks
            // implicitly handled by getPixel/setPixel.
            if (current_dest_x < width && current_dest_y < height &&
                current_src_x < src_buffer.getWidth() && current_src_y < src_buffer.getHeight()) {
                setPixel(current_dest_x, current_dest_y, src_buffer.getPixel(current_src_x, current_src_y));
            }
        }
    }
}

