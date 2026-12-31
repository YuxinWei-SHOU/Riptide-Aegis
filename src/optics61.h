#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace optics61 {
inline void send(int slot,int team,int power,const float* p=nullptr){
    HMODULE mod=nullptr;
    if(!GetModuleHandleExW(0,L"AegisWardrobe.asi",&mod))return;
    auto fn=reinterpret_cast<void(*)(int,int,int,const float*)>(GetProcAddress(mod,"AegisOptics61"));
    if(fn)fn(slot,team,power,p);
    FreeLibrary(mod);
}
}
