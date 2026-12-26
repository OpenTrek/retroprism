#pragma once
#include <string>

namespace retro {
class Sensors {
    std::string pci;
    void *library=nullptr, *device=nullptr;
    bool initialized=false;
    unsigned long long previousTotal=0,previousIdle=0;
    void identify();
public:
    double cpu=-1, gpu=-1, ram=-1, ramTotal=-1, vram=-1, vramTotal=-1;
    Sensors()=default;
    Sensors(const Sensors &)=delete;
    Sensors &operator=(const Sensors &)=delete;
    ~Sensors();
    void sample();
};
}
