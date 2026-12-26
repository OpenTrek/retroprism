#include "mods.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <openssl/sha.h>
#include <png.h>
namespace retro {
Mods::Mods() : root(std::getenv("DW_MODS") ? std::getenv("DW_MODS") : ""),
               inventory(std::getenv("DW_INVENTORY") != nullptr) {}
std::string Mods::keyOf(const std::vector<uint32_t> &pixels,int w,int h){
    unsigned char digest[SHA256_DIGEST_LENGTH];
    if (!SHA256(reinterpret_cast<const unsigned char *>(pixels.data()),pixels.size()*4,digest))
        return {};
    std::string key=std::to_string(w)+"x"+std::to_string(h)+"-";
    static constexpr char hex[]="0123456789abcdef";
    for (unsigned char c : digest) {
        key+=hex[c>>4];
        key+=hex[c&15];
    }
    return key;
}
bool Mods::replace(std::vector<uint32_t> &pixels, int &w, int &h, std::string *sourceKey) {
    if (root.empty() && !inventory && !sourceKey) return false;
    auto key=keyOf(pixels,w,h);
    if(key.empty())return false;
    if(sourceKey)*sourceKey=key;
    if (inventory && seen.insert(key).second) std::fprintf(stderr,"TEXTURE %s\n",key.c_str());
    if (root.empty()) return false;
    const auto path=std::filesystem::path(root)/"textures"/(key+".png");
    std::error_code error;
    if (!std::filesystem::is_regular_file(path,error)) return false;
    png_image source{};
    source.version=PNG_IMAGE_VERSION;
    bool ok=png_image_begin_read_from_file(&source,path.c_str());
    ok=ok && source.width<=4096 && source.height<=4096 &&
        source.width*h==source.height*w && source.width>=unsigned(w);
    std::vector<uint32_t> image;
    if (ok) {
        source.format=PNG_FORMAT_RGBA;
        image.resize(source.width*source.height);
        ok=png_image_finish_read(&source,nullptr,image.data(),0,nullptr);
    }
    if (ok) {
        w=source.width; h=source.height;
        pixels.swap(image);
        std::fprintf(stderr,"REPLACED %s %dx%d\n",key.c_str(),w,h);
    } else std::fprintf(stderr,"IGNORED %s\n",key.c_str());
    png_image_free(&source);
    return ok;
}
}
