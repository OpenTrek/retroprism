#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <unordered_set>
namespace retro {
class Mods {
    std::unordered_set<std::string> seen;
    std::string root;
    bool inventory;
public:
    Mods();
    // Source pixels are canonical RGBA8. Never change guest memory.
    static std::string keyOf(const std::vector<uint32_t> &pixels,int width,int height);
    bool replace(std::vector<uint32_t> &pixels, int &width, int &height, std::string *sourceKey=nullptr);
};
}
