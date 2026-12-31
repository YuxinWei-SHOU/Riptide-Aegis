#pragma once
// Xbox Series 1.0.2.1 engine ABI documented by fxceless/bbc-mods and
// Ayushx309/aftermath-vi (src/overkill_core.hpp). No global damage changes.
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace laserlimb {
constexpr uintptr_t initRva=0x1BFC6F0, dispatchRva=0x33A8E00;
enum class Result { Invalid, Refused, Accepted, Fault };
struct alignas(16) Event {
    uint32_t target, source, unused, pad;
    float velocity[4], rotation[4];
    unsigned char internal[48];
    uint64_t selection;
    uint32_t fxId;
    uint8_t fx, partial, forced, pad2;
    unsigned char extra[16];
};
static_assert(sizeof(Event)==128 && offsetof(Event,selection)==96 && offsetof(Event,forced)==110);
inline bool supported(uintptr_t base) {
    if (!base) return false;
    __try {
        return !memcmp((void*)(base+initRva),"\x56\x48\x83\xec\x20\xc4\xe2\x79\x18\x05",10)
            && !memcmp((void*)(base+dispatchRva),"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53",12)
            && !memcmp((void*)(base+0x1B77B50),"\xb8\x01\x00\x00\x00\xc4\xe2\xe9\xf7\xc0\xc1\xea\x06\x48\x09\x44\xd1\x60\xc3",19)
            && !memcmp((void*)(base+0x33A8EDD),"\x80\x7d\x6e\x00",4);
    } __except(1) {return false;}
}
template<class T> inline T field(uintptr_t addr) {return *reinterpret_cast<const T*>(addr);}
inline bool resolve(uintptr_t pool, uintptr_t object, uint32_t& out) {
    if (!pool || !object) return false;
    const auto start=field<uintptr_t>(pool), flags=field<uintptr_t>(pool+40);
    const auto step=field<uint32_t>(pool+8), count=field<uint32_t>(pool+12), live=field<uint32_t>(pool+48);
    if (!start || !flags || !live || !step || step>65536 || count>131072 || object<start) return false;
    const auto delta=object-start, slot=delta/step;
    if (delta%step || slot>=count || slot>=0x1ffff) return false;
    const auto state=field<uint32_t>(flags+slot*4);
    if ((state&live)!=live) return false;
    out=uint32_t(slot)|(state&0x07fe0000u);
    return true;
}
constexpr uint64_t partMask(int bit) {
    return (bit==0 || (bit>=3 && bit<=14)) ? (uint64_t(1)<<bit) : 0;
}
// Head, both upper arms and both thighs. The engine handles the distal joints.
constexpr uint64_t airTearMask = partMask(0) | partMask(5) | partMask(8) | partMask(11) | partMask(14);
static_assert(airTearMask == 0x4921);
constexpr uint64_t diveMask=partMask(5)|partMask(8)|partMask(11)|partMask(14);
static_assert(diveMask==0x4920 && (diveMask&partMask(0))==0);
constexpr uint64_t bothLegsMask = partMask(11) | partMask(14);
static_assert(bothLegsMask == 0x4800);
inline Result sendMask(uintptr_t base, uintptr_t person, uintptr_t player, uint64_t mask) {
    if (!mask || (mask & ~uint64_t(0x7ff9)) || !base || !person || !player || person==player)
        return Result::Invalid;
    __try {
        const auto pool=field<uintptr_t>(base+0xABB6918);
        const auto mgr=field<uintptr_t>(base+0xAB56D88);
        uint32_t victim=0, actor=0;
        if (mgr<65536 || !resolve(pool,person,victim) || !resolve(pool,player,actor) || victim==actor)
            return Result::Invalid;
        Event ev{};
        reinterpret_cast<void(__fastcall*)(Event*)>(base+initRva)(&ev);
        ev.source=actor; ev.target=victim; ev.unused=0x1ffff;
        ev.selection=mask;
        ev.fx=1; ev.forced=1; ev.partial=0;
        for (int i=0;i<4;++i) ev.velocity[i]=ev.rotation[i]=0.f;
        ev.velocity[2]=1.6f; ev.rotation[1]=1.0f;
        using Apply=uint8_t(__fastcall*)(uintptr_t,Event*);
        return reinterpret_cast<Apply>(base+dispatchRva)(mgr,&ev) ? Result::Accepted : Result::Refused;
    } __except(1) {return Result::Fault;}
}
}

