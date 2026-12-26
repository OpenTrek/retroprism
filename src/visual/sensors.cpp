#include "sensors.hpp"
#include <GL/gl.h>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>

namespace retro {
namespace fs=std::filesystem;
using Counter=unsigned long long;
constexpr double MiB=1048576.0;

// NVML's unversioned memory and utilization APIs. Keep the driver optional.
struct Memory { Counter total,free,used; };
struct Utilization { unsigned gpu,memory; };
template<class... Args>
static bool nv(void *lib,const char *name,Args... args){
    auto fn=reinterpret_cast<int(*)(Args...)>(dlsym(lib,name));
    return fn && fn(args...)==0;
}
Sensors::~Sensors(){
    if(library){
        nv(library,"nvmlShutdown");
        dlclose(library);
    }
}
void Sensors::identify(){
    initialized=true;
    std::string vendor=(const char*)glGetString(GL_VENDOR);
    unsigned wanted=vendor.find("NVIDIA")!=std::string::npos ? 0x10de :
                    vendor.find("AMD")!=std::string::npos ? 0x1002 : 0;
    if(!wanted)return;
    std::error_code ec;
    for(fs::directory_iterator it("/sys/bus/pci/devices",ec);!ec&&it!=fs::directory_iterator();it.increment(ec)){
        unsigned id=0,type=0;
        std::ifstream(it->path()/"vendor")>>std::hex>>id;
        std::ifstream(it->path()/"class")>>std::hex>>type;
        if(id!=wanted || (type>>16)!=3)continue;
        if(!pci.empty()){pci.clear();return;} // Avoid reporting a different GPU.
        pci=it->path();
    }
    if(ec){pci.clear();return;}
    if(pci.empty()||wanted!=0x10de)return;
    library=dlopen("libnvidia-ml.so.1",RTLD_LAZY|RTLD_LOCAL);
    if(!library)return;
    if(!nv(library,"nvmlInit_v2")){
        dlclose(library);
        library=nullptr;
        return;
    }
    auto bus=fs::path(pci).filename();
    if(!nv(library,"nvmlDeviceGetHandleByPciBusId_v2",bus.c_str(),&device))device=nullptr;
}
void Sensors::sample(){
    if(!initialized)identify();
    cpu=gpu=ram=ramTotal=vram=vramTotal=-1;
    std::string key,unit;
    Counter user,nice,system,idle,wait,irq,soft,steal;
    if(std::ifstream("/proc/stat")>>key>>user>>nice>>system>>idle>>wait>>irq>>soft>>steal){
        idle+=wait;
        Counter total=user+nice+system+idle+irq+soft+steal;
        if(previousTotal && total>previousTotal && idle>=previousIdle && idle-previousIdle<=total-previousTotal)
            cpu=100.*(1.-double(idle-previousIdle)/(total-previousTotal));
        previousTotal=total;
        previousIdle=idle;
    }
    std::ifstream mem("/proc/meminfo");
    Counter kb;
    while(mem>>key>>kb>>unit){
        if(key=="MemTotal:")ramTotal=kb/1024.;
        if(key=="MemAvailable:" && ramTotal>0){ram=ramTotal-kb/1024.;break;}
    }
    if(device){
        Utilization u{};
        Memory m{};
        if(nv(library,"nvmlDeviceGetUtilizationRates",device,&u))gpu=u.gpu;
        if(nv(library,"nvmlDeviceGetMemoryInfo",device,&m)){
            vram=m.used/MiB;
            vramTotal=m.total/MiB;
        }
    }else if(!pci.empty()){
        Counter busy,used,total;
        if(std::ifstream(pci+"/gpu_busy_percent")>>busy)gpu=busy;
        if((std::ifstream(pci+"/mem_info_vram_used")>>used) &&
           (std::ifstream(pci+"/mem_info_vram_total")>>total)){
            vram=used/MiB;
            vramTotal=total/MiB;
        }
    }
}
}
