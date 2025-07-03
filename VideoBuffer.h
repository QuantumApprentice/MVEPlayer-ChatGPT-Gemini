#pragma once

#include <vector>
#include <cstdint>

class VideoBuffer {
public:
    VideoBuffer(uint16_t width, uint16_t height);
    void clear(uint8_t color = 0);
    uint8_t* data();
    uint16_t getWidth() const;
    uint16_t getHeight() const;

private:
    uint16_t width;
    uint16_t height;
    std::vector<uint8_t> buffer;  // 8-bit palette index
};
