#include "icon.hpp"
#include <SDL.h>
#include <png.h>
#include <cstdint>
#include <vector>

namespace {
const unsigned char data[]={
#include "icon.inc"
};
}

void retro::windowIcon(SDL_Window *window){
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    if(!window||!png_image_begin_read_from_memory(&image,data,sizeof(data)))return;
    image.format=PNG_FORMAT_RGBA;
    std::vector<uint8_t> pixels(PNG_IMAGE_SIZE(image));
    // A missing icon is no reason to stop a game.
    if(!png_image_finish_read(&image,nullptr,pixels.data(),0,nullptr)){png_image_free(&image);return;}
    if(auto *surface=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),image.width,image.height,32,image.width*4,SDL_PIXELFORMAT_RGBA32)){
        SDL_SetWindowIcon(window,surface);
        SDL_FreeSurface(surface);
    }
}
