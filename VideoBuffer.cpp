#include "VideoBuffer.h"
#include <cstring>

VideoBuffer::VideoBuffer(uint16_t width, uint16_t height)
    : width(width), height(height), buffer(width * height)
{
    
}

void VideoBuffer::clear(uint8_t color) {
    std::fill(buffer.begin(), buffer.end(), color);
}

uint8_t* VideoBuffer::data() {
    return buffer.data();
}

uint16_t VideoBuffer::getWidth() const {
    return width;
}

uint16_t VideoBuffer::getHeight() const {
    return height;
}
