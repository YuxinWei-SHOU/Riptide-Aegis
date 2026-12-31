#pragma once
namespace suitbus {
inline int send(int op,int slot=0,int value=0,Entity e={}){
 HMODULE mod=nullptr;
 if(!GetModuleHandleExW(0,L"AegisWardrobe.asi",&mod))return -2;
 auto fn=reinterpret_cast<int(*)(int,int,int,uint64_t,uint64_t)>(GetProcAddress(mod,"AegisSend57"));
 int r=fn?fn(op,slot,value,e.a,e.b):-2;
 FreeLibrary(mod);return r;
}
}
