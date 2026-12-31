// SPDX-License-Identifier: GPL-3.0-or-later
// Costumes: a whole suit of our own on a lead, always on. character.txt:
//   costume <id> <file>                       the suit: points in the game's own rest pose, up to eight bones each, by name
//   strength <id> <sheet> <bumps> <shine>  1 is the game's own; only together with metal
//   sheet <id> <0..3> <color> <bump> <shine>  its pictures (shine: red metal, green roughness, blue scatter)
//   plain <id> <slot> <key>                   a picture for every other place of the skin material, so that no pores show on steel
//   keep <id> <piece>    drawn as always (head, eyes, lids; also a piece of strand hair, the lashes)
//   carry <id> <piece>   the piece that hangs on the skull and is not seen (teeth): it carries the mask
//   skin <id> <piece>    the person's own pieces whose materials wear the pictures
//
// Nothing of the person is changed. The game asks which mesh to draw for a part ("pick"); a part that can move the suit answers with a
// mesh of ours, all others with none. The hood needs skull and shoulders, and only the head piece has both: it is drawn right after the head.
// Wind: meshes only move with bones, so cape and hood exist in many ready-made shapes, a loop of waves in several strengths, and a frame shows one.
struct CosBone { u32 id; i32 parent, anc; float at[3]; };
struct CosVert { float p[3], n[3], t[3], uv[2], sway; u16 b[8]; u8 w[8], kind, sheet, hand, z; u16 isl, z2; };
static_assert(sizeof(CosVert) == 80 && sizeof(CosBone) == 24, "file layout");
enum { K_BODY, K_CAPE, K_MASK, K_HOOD, K_NECK };
struct Costume { std::string look; std::vector<CosBone> b; std::vector<CosVert> v; std::vector<u16> t; std::map<u32, int> of; u64 sheet[4][3] = {}; float bump[4] = { 1, 1, 1, 1 }, shine[4] = { 1, 1, 1, 1 }; int sheets = 3; std::vector<std::pair<u32, u64>> plain; std::vector<u32> keep, carry, skin; int said = 0; u32 metal = 0; i32 away = 0; int tried = 0; bool sways = false, cloth = false, onHead = false; std::vector<u16> links, skirt, mail; u64 shader[4] = {}, group = 0; };  // metal: which kind of material (its number), and how far it lies from the skin's in memory
static std::list<Costume> g_costumes;  // never moves: the ready-made shapes point into it
static Costume* costumeOf(const std::string& look) { for (auto& c : g_costumes) if (c.look == look && !c.v.empty()) return &c; return nullptr; }
static bool in(const std::vector<u32>& l, u32 x) { return std::find(l.begin(), l.end(), x) != l.end(); }
static bool costumeFile(Costume& c, const std::vector<u8>& d) {
    u32 h[4]; if (d.size() < 16 || memcmp(d.data(), "MCC1", 4)) return false; memcpy(h, d.data(), 16);
    if (!h[1] || h[1] > 4096 || !h[2] || h[2] > 65535 || !h[3] || h[3] > 200000 || d.size() != 16 + h[1] * 24ull + h[2] * 80ull + h[3] * 6ull) return false;
    c.b.resize(h[1]); c.v.resize(h[2]); c.t.resize(h[3] * 3ull); const u8* p = &d[16]; memcpy(c.b.data(), p, h[1] * 24ull); p += h[1] * 24ull; memcpy(c.v.data(), p, h[2] * 80ull); p += h[2] * 80ull; memcpy(c.t.data(), p, h[3] * 6ull);
    bool ok = true; for (u32 i = 0; i < h[1]; i++) { ok &= c.b[i].parent < (i32)i && c.b[i].anc < (i32)h[1]; c.of[c.b[i].id] = (int)i; }
    for (auto& v : c.v) { int s = 0; for (int k = 0; k < 8; k++) { ok &= v.b[k] < h[1]; s += v.w[k]; } ok &= s == 255 && v.kind <= K_NECK && v.sheet < 4; for (float f : v.p) ok &= fabsf(f) < 3; }
    for (size_t i = 0; i < c.t.size() && ok; i++) ok = c.t[i] < h[2] && c.v[c.t[i]].kind == c.v[c.t[i - i % 3]].kind && c.v[c.t[i]].sheet == c.v[c.t[i - i % 3]].sheet;
    if(!ok){c.v.clear();return false;}
    // Compact UV footprints in the chest emblem and shin leather cells keep tiny
    // feathers and toe triangles off neighbouring atlas rows, including at lower LOD.
    if(c.look=="aegis" || c.look=="aegislite"){
        for(auto& v:c.v){
            if(v.kind!=K_BODY || v.sheet!=1)continue;
            if(v.isl==7){
                v.uv[0]=.46f+.08f*v.uv[0];
                v.uv[1]=.70f+.115f*(v.uv[1]-.30f);
            }else if(v.isl==5){
                v.uv[0]=.18f+.24f*v.uv[0];
                v.uv[1]=v.uv[1]>.4f?.065f+.08f*(v.uv[1]-.5f):.095f+.29f*(v.uv[1]-.10f);
            }
        }
    }
    return true;
}
static bool readCostume(const std::vector<std::string>& w, const std::string& base) {  // one line of character.txt
    if (w.size() < 3) return false; Costume* c = nullptr; for (auto& x : g_costumes) if (x.look == w[1]) c = &x; if (!c) { g_costumes.push_back({}); c = &g_costumes.back(); c->look = w[1]; }
    auto hex = [&](size_t i) { return i < w.size() ? strtoull(w[i].c_str(), nullptr, 16) : 0ull; };
    if (w[0] == "costume") { std::vector<u8> d; if (!c->v.empty() || !file(base + w[2], d) || !costumeFile(*c, d)) return false; character(w[1]); return true; }
    if (w[0] == "sheet") { u32 i = (u32)hex(2); if (w.size() != 6 || i > 3) return false; if (i == 3) c->sheets = 4; for (int k = 0; k < 3; k++) if (!(c->sheet[i][k] = hex(3 + k))) return false; return true; }
    if (w[0] == "strength") { u32 i = (u32)hex(2); if (w.size() != 5 || i > 3) return false; float b = (float)atof(w[3].c_str()), s = (float)atof(w[4].c_str()); if (!(b >= 0 && b <= 4 && s >= 0 && s <= 4)) return false; c->bump[i] = b; c->shine[i] = s; return true; }  // only with real metal
    if (w[0] == "plain") { if (w.size() != 4 || !hex(2) || !hex(3)) return false; c->plain.push_back({ (u32)hex(2), hex(3) }); return true; }
    if (w[0] == "mask") { c->onHead = w[2] == "head"; return w.size() == 3 && c->onHead; }  // the mask hangs on the head piece like the hood. The teeth piece has only bones of teeth and tongue, and those sit elsewhere in the game than in the files
    if (w[0] == "chain") { for (size_t i = 2; i < w.size(); i++) c->links.push_back((u16)atoi(w[i].c_str())); return c->links.size() > 2; }  // the islands of points that are its links, in order
    if (w[0] == "skirt" || w[0] == "mail") { auto& l = w[0] == "skirt" ? c->skirt : c->mail; for (size_t i = 2; i < w.size(); i++) l.push_back((u16)atoi(w[i].c_str())); return !l.empty(); }  // the islands that hang from the belt, and the shirt with the sleeves of chainmail
    if (w[0] == "wind" && w[2] == "cloth") return c->cloth = w.size() == 3;  // the cape moves by itself: cloth.h
    if (w[0] == "wind") { c->sways = w[2] == "shapes"; return w.size() == 3 && c->sways; }  // the ready-made wind shapes: only when asked for (24 Dec: its maker wants them off)
    if (w[0] == "metal") { c->metal = (u32)hex(2); c->away = (i32)hex(3); return w.size() == 4 && c->metal == 0x7574B09B; }
    u32 p = (u32)hex(2); if (!p) return false; (w[0] == "keep" ? c->keep : w[0] == "carry" ? c->carry : c->skin).push_back(p); return true;
}

#include "cloth.h"
// ---- One of our meshes in the layout of the game's own skin pieces. The beginning of the point memory says where each kind of number is.
struct CMesh { std::vector<u8> vb; std::vector<u32> md; u64 header = 0; u32 n = 0; std::vector<u32> from; u32 off[23] = {}; float lo[3], sc[3]; };
struct CPiece { std::vector<u32> from; std::vector<std::array<u8, 8>> pal; std::vector<u32> tri; };
static float angleOf(float y, float x) {  // atan2 without the wait: never more than 0.00002 off, and the game keeps steps of 0.006
    float ax = fabsf(x), ay = fabsf(y), big = std::max(ax, ay); if (big < 1e-20f) return 0; float t = std::min(ax, ay) / big, q = t * t;
    float r = t * (.99997726f + q * (-.33262347f + q * (.19354346f + q * (-.11643287f + q * (.05265332f + q * -.01172120f))))); if (ay > ax) r = 1.57079633f - r; if (x < 0) r = 3.14159265f - r; return y < 0 ? -r : r;
}
static u32 cosNormal(const CosVert& v) {  // direction in 10+10 bits, the picture's direction as an angle around it
    const float *n = v.n, *t = v.t; float l = fabsf(n[0]) + fabsf(n[1]) + fabsf(n[2]), a = n[0] / l, b = n[1] / l; if (n[2] < 0) { float x = a, y = b; a = (1 - fabsf(y)) * (x >= 0 ? 1 : -1); b = (1 - fabsf(x)) * (y >= 0 ? 1 : -1); }
    auto q = [](float x) { return (u32)std::min(1023.f, std::max(0.f, (x + 1) * .5f * 1023 + .5f)); }; u32 A = q(a), B = q(b); float x = A / 1023.f * 2 - 1, y = B / 1023.f * 2 - 1, z = 1 - fabsf(x) - fabsf(y), k = std::max(0.f, -z); x += x >= 0 ? -k : k; y += y >= 0 ? -k : k; l = sqrtf(x * x + y * y + z * z); x /= l; y /= l; z /= l;
    float s = z >= 0 ? 1.f : -1.f, c = -1 / (s + z), d = x * y * c, b1 = t[0] * (1 + s * x * x * c) + t[1] * s * d - t[2] * s * x, b2 = t[0] * d + t[1] * (s + y * y * c) - t[2] * y; u32 r = (u32)((angleOf(b2, -b1) + 3.14159265f) / 6.2831853f * 1023 + .5f) & 1023;
    return 1u << 31 | (v.hand ? 1u << 30 : 0) | r << 20 | B << 10 | A;
}
static u32 cosTangent(const CosVert& v) { u32 x = 0; for (int k = 0; k < 3; k++) x |= (u32)std::min(1023.f, std::max(0.f, (v.t[k] * .5f + .5f) * 1023 + .5f)) << (k * 10); return v.hand ? x | 3u << 30 : x; }
static bool cosLayout(const u32* h) {  // the skin layout and nothing else
    static const u8 want[23] = { 0, 38, 33, 40, 40, 0, 38, 38, 37, 37, 0, 0, 38, 38, 40, 40, 0, 0, 39, 0, 0, 0, 0 }; if (h[0] != 0x4042) return false; float s; memcpy(&s, &h[31], 4); if (!(s > .5f && s < 64)) return false;
    for (int i = 1; i < 23; i++) if ((h[i] & 255) != want[i] && !(i == 17 && ((h[i] & 255) == 132 || !h[i]))) return false; return true;
}
static void cosPoints(const Costume& c, CMesh& m, const float* lo, const float* sc, float lean, float amp, float phase) {  // where the points are, with this much wind
    const float TAU = 6.2831853f; for (u32 i = 0; i < m.n; i++) {
        const CosVert& v = c.v[m.from[i]]; float p[3] = { v.p[0], v.p[1], v.p[2] }, a = v.sway;
        if (a > 0 && (lean > 0 || amp > 0)) { float s = std::min(2.f, std::max(0.f, .45f - p[2])), f = phase * TAU, y = a * (lean + amp * (.75f * sinf(f - 4.5f * s + 1.5f * p[0]) + .3f * sinf(2 * f - 9 * s - 4 * p[0]))), x = a * amp * .4f * sinf(f - 3 * s + 1.3f); p[1] += std::max(y, -.015f * a); p[0] += x; p[2] += a * a * lean * .30f; }
        u32 q[3]; const float o[3] = { p[2], p[1], p[0] }; static const double TOP[3] = { 16777215, 16777215, 65535 }; for (int k = 0; k < 3; k++) q[k] = (u32)std::min(TOP[k], std::max(0., ((double)o[k] - lo[k]) / sc[k] + .5));  // kept as up, front, side
        u16 w[4] = { u16((q[0] & 255) | (q[1] & 255) << 8), u16(q[0] >> 8), u16(q[1] >> 8), (u16)q[2] }; memcpy(&m.vb[128 + i * 8ull], w, 8);
    }
}
static const float COS_LO[3] = { -1.12f, -1.2f, -.8f }, COS_SC[3] = { 2.3f / 16777215, 2.4f / 16777215, 1.6f / 65535 };  // up, front, side: room for every wind
static const float FREE_LO[3] = { -2, -2, -2 }, FREE_SC[3] = { 4.f / 16777215, 4.f / 16777215, 4.f / 65535 };  // for what moves by itself: a full arm around the body
static u16 halfUp(float x) { u32 b; memcpy(&b, &x, 4); int e = (int)(b >> 23 & 255) - 112; if (e <= 0) return 0x400; if (e > 30) return 0x7BFF; return (u16)std::min(0x7BFFu, ((u32)e << 10 | (b >> 13 & 1023)) + 1); }  // never smaller than x
static bool cosMesh(const Costume& c, const CPiece& p, const u32* head, CMesh& m, int solo = -1) {  // solo: one bone holds all of it, and it may be anywhere around
    size_t n = p.from.size(), nt = p.tri.size() / 3; if (!n || n > 65535 || !nt || !cosLayout(head)) return false; m.n = (u32)n; m.from = p.from;
    std::vector<std::pair<u64, u32>> order(nt); for (size_t t = 0; t < nt; t++) { u64 key = 0; for (int k = 0; k < 3; k++) { float x = 0; for (int j = 0; j < 3; j++) x += c.v[p.from[p.tri[t * 3 + j]]].p[k] / 3; u32 q = (u32)std::min(1023.f, std::max(0.f, (x + 1.2f) / 2.4f * 1023)); for (int b = 0; b < 10; b++) key |= (u64)(q >> b & 1) << (b * 3 + k); } order[t] = { key, (u32)t }; }
    std::sort(order.begin(), order.end()); struct Lump { std::vector<u16> v; std::vector<u32> t; }; std::vector<Lump> ls(1); std::map<u32, u32> have;  // triangles that lie together go together
    for (auto& q : order) { const u32* t = &p.tri[q.second * 3ull]; int add = 0; for (int k = 0; k < 3; k++) add += !have.count(t[k]); if (ls.back().v.size() + add > 128 || ls.back().t.size() == 128) { ls.emplace_back(); have.clear(); }
        u32 r[3]; for (int k = 0; k < 3; k++) { auto f = have.find(t[k]); if (f == have.end()) { f = have.emplace(t[k], (u32)ls.back().v.size()).first; ls.back().v.push_back((u16)t[k]); } r[k] = f->second; } ls.back().t.push_back(r[0] | r[1] << 7 | r[2] << 14); }
    u32 np = 0, nr = 0, a = 0, b = 0; for (auto& l : ls) { np += (u32)l.t.size(); nr += (u32)l.v.size(); } if (ls.size() > 2047 || np > 65535 || nr > 65535) return false;
    // A cluster: how much is in it and how big around (half float, from the middle to the furthest point), where it starts, its middle, and in the top 20 bits
    // the way it faces, by which the graphics card leaves out what looks away: 0 is none. The middle counts from 2048, so that nought is in the middle.
    m.md = { 0x80000000u | (u32)ls.size(), np, nr }; for (auto& l : ls) { u32 at[3]; float mid[3], far2 = 0, room1 = .012f; for (int k = 0; k < 3; k++) { float lo = 9, hi = -9; for (u16 i : l.v) lo = std::min(lo, c.v[p.from[i]].p[k]), hi = std::max(hi, c.v[p.from[i]].p[k]); at[k] = (u32)std::min(4095, std::max(0, (int)floorf((lo + hi) * 8) + 2048)); mid[k] = ((int)at[k] - 2048 + .5f) / 16; }  // steps of 1/16 m, the middle of the step counts
        for (u16 i : l.v) { float e = 0; for (int k = 0; k < 3; k++) { float q = c.v[p.from[i]].p[k] - mid[k]; e += q * q; } far2 = std::max(far2, e); if (c.sways) room1 = std::max(room1, c.v[p.from[i]].sway * .45f); }
        if (solo >= 0) { for (int k = 0; k < 3; k++) at[k] = 2048; far2 = 0; room1 = 2.6f; }  // where it will be nobody knows yet: always in view
        m.md.insert(m.md.end(), { (u32)(l.v.size() - 1) | (u32)(l.t.size() - 1) << 7 | (u32)halfUp(sqrtf(far2) + room1) << 16, a << 16 | b, at[1] | at[0] << 12, at[2] }); a += (u32)l.t.size(); b += (u32)l.v.size(); }
    std::vector<u16> refs; for (size_t i = 0; i < ls.size(); i++) { for (u32 t : ls[i].t) m.md.push_back(t | (u32)i << 21); refs.insert(refs.end(), ls[i].v.begin(), ls[i].v.end()); } if (refs.size() & 1) refs.push_back(0); for (size_t i = 0; i < refs.size(); i += 2) m.md.push_back(refs[i] | (u32)refs[i + 1] << 16);
    m.header = (u64)ls.size() | (u64)np << 16 | (u64)nr << 40;
    u32 h[32]; memcpy(h, head, 128); float us; memcpy(&us, &h[31], 4); m.vb.assign(128 + n * 8, 0); static const int ORDER[] = { 2, 18, 6, 7, 8, 9, 1, 12, 13, 3, 4, 14, 15, 17 };
    for (int s : ORDER) { if (!h[s]) continue; m.vb.resize((m.vb.size() + 15) & ~15ull, 0); m.off[s] = (u32)m.vb.size(); h[s] = (m.off[s] >> 1) << 8 | (h[s] & 255);
        for (size_t i = 0; i < n; i++) { const CosVert& v = c.v[p.from[i]]; u32 x[2] = { 0, 0 }; int w = 4;
            if (s == 2) x[0] = cosNormal(v); else if (s == 18) x[0] = cosTangent(v); else if (solo >= 0 && s >= 6 && s <= 9) x[0] = s == 6 ? 255u : s == 7 ? 0u : (u32)solo * 0x01010101u;
            else if (s == 6) memcpy(x, v.w, 4); else if (s == 7) memcpy(x, v.w + 4, 4); else if (s == 8) memcpy(x, p.pal[i].data(), 4); else if (s == 9) memcpy(x, p.pal[i].data() + 4, 4);
            else if (s == 1) x[0] = 0xFF100010; else if (s == 12) x[0] = 0x00FFFFFF; else if (s == 13) x[0] = 0;  // 13: the mark by which clothes hide skin; none
            else if (s == 17) x[0] = x[1] = 0x80808080, w = 8;
            else for (int k = 0; k < 2; k++) { i32 q = (i32)floorf(v.uv[k] / us * 32767 + .5f); x[0] |= (u32)(u16)(int16_t)std::min(32767, std::max(-32767, q)) << (k * 16); }
            m.vb.insert(m.vb.end(), (u8*)x, (u8*)x + w); } }
    m.vb.resize((m.vb.size() + 3) & ~3ull, 0); h[27] = 0; memcpy(m.lo, solo < 0 ? COS_LO : FREE_LO, 12); memcpy(m.sc, solo < 0 ? COS_SC : FREE_SC, 12); memcpy(&h[24], m.lo, 12); memcpy(&h[28], m.sc, 12); memcpy(m.vb.data(), h, 128); cosPoints(c, m, m.lo, m.sc, 0, 0, 0); return true;
}
// Only immutable Aegis data can share a backing buffer. Keep per-draw
// descriptors and live cloth private. Verify bytes on a hit, without a RAM mirror.
static size_t g_cosBytes=0,g_reuseBytes=0,g_newBuf=0,g_sharedBuf=0;
using FixedKey=std::array<u64,5>;
static std::map<FixedKey,u64> fixedBuffers;
static u64 cosBuffer(u64 like,const void* data,size_t n,bool live=false,int kind=0){
    Buf o=buf(like);
    const bool share=kind && !live && n>0;
    FixedKey key{};
    if(share){
        key={u64(kind),o.flags,o.fmt,n,mark((const u8*)data,n)};
        auto it=fixedBuffers.find(key);
        if(it!=fixedBuffers.end()){
            Buf v=buf(it->second);
            if(v.n==n/4 && v.gpu && good(v.view) && good(v.cpu)){
                std::vector<u8> check(n);
                if(rd(v.cpu,check.data(),n) && !memcmp(data,check.data(),n)){
                    ++g_sharedBuf;g_reuseBytes+=n;
                    return it->second;
                }
            }
        }
    }
    struct { const void* p; u64 n, at, z[2]; } init={data,n,0,{0,0}};
    u64 b=F.create((u32)(n/4),4,live?3:o.fmt&3,&init,o.flags,live?1:o.fmt>>3&3,o.fmt>>7&63,0,nullptr);
    Buf g=buf(b);
    if(!good(b)||g.n!=n/4||(g.stride&0xFFF)!=4||!g.gpu||!good(g.view)||g.cpu==o.cpu)return 0;
    if(share && good(g.cpu) && fixedBuffers.size()<16384)fixedBuffers.emplace(key,b);
    ++g_newBuf;g_cosBytes+=n;
    return b;
}
// ---- What the body can move
struct Part { u64 entry = 0, first = 0, d = 0, own = 0; u32 piece = 0, slot = 0, flags = 0; bool shown = false, always = true; std::vector<int> pal; };
static u64 modelOf(u64 d) { return ptr(ptr(ptr(d + 0x50))); }
static std::vector<int> paletteOf(const Costume& c, u64 d) {
    std::vector<int> o; u64 mo = modelOf(d); u32 n = get<u16>(mo + 0x14); std::vector<u32> h(n); if (!mo || !n || n > 256 || !rd(ptr(mo + 0x28), h.data(), n * 4ull)) return o;
    for (u32 x : h) { auto f = c.of.find(x); o.push_back(f == c.of.end() ? -1 : f->second); } return o;
}
struct Stand { std::vector<u8> pick; std::vector<float> cost; };
static Stand standIn(const Costume& c, const std::vector<int>& pal) {  // for each bone, the one of these that moves most like it
    Stand s; size_t nb = c.b.size(); s.pick.assign(nb, 0); s.cost.assign(nb, 1e6f); auto steps = [&](int a, int b) { for (int k = 0; k < 40 && a >= 0; k++) { if (a == b) return k; a = c.b[a].parent; } return -1; };
    for (size_t t = 0; t < nb; t++) for (size_t i = 0; i < pal.size() && i < 256; i++) { int b = pal[i]; if (b < 0) continue; const CosBone &x = c.b[t], &y = c.b[b]; float dx = x.at[0] - y.at[0], dy = x.at[1] - y.at[1], dz = x.at[2] - y.at[2], l = sqrtf(dx * dx + dy * dy + dz * dz), q;
        if (b == (int)t) q = 0; else if (x.anc >= 0 && x.anc == y.anc) q = 8 + 40 * l; else { int k = x.anc < 0 || y.anc < 0 ? -1 : std::max(steps(x.anc, y.anc), steps(y.anc, x.anc)); q = k > 0 ? 40 + 12.f * k + 60 * l : 200 + 60 * l; } if (q < s.cost[t]) s.cost[t] = q, s.pick[t] = (u8)i; }
    // When a twist or corrective bone is culled, prefer its own primary
    // joint. Nearest-in-space alone can follow an unrelated moving part.
    if(formation53::squad(c.look)){
        std::vector<int> slot(nb,-1);
        for(size_t i=0;i<pal.size() && i<256;i++)if(pal[i]>=0 && size_t(pal[i])<nb)slot[pal[i]]=int(i);
        for(size_t t=0;t<nb;t++){
            if(s.cost[t]==0)continue;
            int primary=c.b[t].anc;
            if(primary>=0 && primary<int(nb) && slot[primary]>=0){
                s.pick[t]=u8(slot[primary]);s.cost[t]=8;
            }
        }
    }
    // A missing phalanx must fold onto its own surviving joint or wrist.
    // Nearest-in-space can pick a different finger or let a child rotate a parent.
    if(formation53::own(c.look)||formation53::squad(c.look))for(size_t t=0;t<nb;t++){
        if(s.cost[t]==0)continue;
        int wrist=-1;
        for(int a=int(t);a>=0;a=c.b[a].parent)
            if(c.b[a].id==0xa49bbd43u || c.b[a].id==0xb35aba83u){wrist=a;break;}
        if(wrist<0)continue;
        int n=0;
        for(int a=int(t);a>=0;a=c.b[a].parent,n++){
            auto f=std::find(pal.begin(),pal.end(),a);
            if(f!=pal.end() && f-pal.begin()<256){
                s.pick[t]=u8(f-pal.begin());
                s.cost[t]=n ? (steps(wrist,a)>0?62.f:10.f)+3*n : 0;
                break;
            }
        }
    }
    return s;
}
// When a drawable is shared across distances its triangle assignment must
// remain identical. Rate the host by its weakest mapping in the shared set.
using Lod60=std::vector<std::vector<std::vector<int>>>;
static Stand compatible60(const Costume& c,const std::vector<int>& lead,const std::vector<std::vector<int>>& other){
    Stand out=standIn(c,lead);
    for(auto& p:other){
        auto s=standIn(c,p);
        for(size_t i=0;i<s.cost.size();i++)out.cost[i]=std::max(out.cost[i],s.cost[i]);
    }
    return out;
}
static bool in16(const std::vector<u16>& l, u16 x) { return std::find(l.begin(), l.end(), x) != l.end(); }
static void cosShare(const Costume& c, const std::vector<Stand>& hosts, const std::vector<Stand>& lead, const std::vector<int>& kinds, std::vector<std::array<CPiece, 8>>& out, float& worst) {  // out: by host; 0..2 what lies still (by picture sheet), 3 what sways, 5 a chain, 6 a skirt, 7 chainmail
    size_t nh = hosts.size(); out.assign(nh, {}); worst = 0; std::vector<std::vector<float>> vc(nh, std::vector<float>(c.v.size(), 0)); std::vector<std::vector<int>> at(nh, std::vector<int>(c.v.size(), -1));
    struct I { std::vector<double> sum; std::vector<float> top; int n = 0; }; std::map<u32, I> isl;
    for (size_t i = 0; i < c.v.size(); i++) { const CosVert& v = c.v[i]; if (std::find(kinds.begin(), kinds.end(), v.kind) == kinds.end()) continue; I& q = isl[v.isl]; if (q.sum.empty()) q.sum.resize(nh), q.top.resize(nh); q.n++; for (size_t h = 0; h < nh; h++) { float x = 0; for (int k = 0; k < 8; k++) if (v.w[k]) x += v.w[k] / 255.f * lead[h].cost[v.b[k]]; vc[h][i] = x; q.sum[h] += x; q.top[h] = std::max(q.top[h], x); } }
    std::map<u32, int> whole; for (auto& [id, q] : isl) { int best = -1; float bc = 45; for (size_t h = 0; h < nh; h++) { float x = float(q.sum[h] / q.n) + .5f * q.top[h]; if (x < bc) bc = x, best = (int)h; } whole[id] = best; }
    int all[2] = { -1, -1 }; const std::vector<u16>* group[2] = { &c.skirt, &c.mail }; if (c.cloth) for (int g = 0; g < 2; g++) { float bc = 45; for (size_t h = 0; h < nh; h++) { double sum = 0; float top = 0; int n = 0; for (u16 i : *group[g]) { auto f = isl.find(i); if (f == isl.end()) { n = 0; break; } sum += f->second.sum[h]; top = std::max(top, f->second.top[h]); n += f->second.n; } if (n && float(sum / n) + .5f * top < bc) bc = float(sum / n) + .5f * top, all[g] = (int)h; } }  // what moves together lies on one part, or it lies still
    for (size_t t = 0; t < c.t.size(); t += 3) { const CosVert& f = c.v[c.t[t]]; if (std::find(kinds.begin(), kinds.end(), f.kind) == kinds.end()) continue;
        int h = whole[in16(c.links, f.isl) ? c.links[c.links.size() / 2] : f.isl]; if (h < 0) { float bc = 1e9f; for (size_t k = 0; k < nh; k++) { float x = std::max({ vc[k][c.t[t]], vc[k][c.t[t + 1]], vc[k][c.t[t + 2]] }); if (x < bc) bc = x, h = (int)k; } }
        int own = all[0] >= 0 && in16(c.skirt, f.isl) ? 0 : all[1] >= 0 && in16(c.mail, f.isl) ? 1 : -1; if (own >= 0) h = all[own];
        CPiece& o = out[h][own >= 0 ? 6 + own : in16(c.links, f.isl) ? 5 : f.kind == K_CAPE || f.kind == K_HOOD ? 3 : (f.sheet == 3 || (f.z==54 && f.kind==K_MASK && f.sheet==2 && formation53::own(c.look))) ? 4 : f.sheet];
        for (int k = 0; k < 3; k++) { u32 i = c.t[t + k]; const CosVert& v = c.v[i]; float actual=0;for(int j=0;j<8;j++)if(v.w[j])actual+=hosts[h].cost[v.b[j]]*v.w[j]/255.f;worst=std::max(worst,actual); int& a = at[h][i]; if (a < 0) { a = (int)o.from.size(); o.from.push_back(i); std::array<u8, 8> p; for (int j = 0; j < 8; j++) p[j] = hosts[h].pick[v.b[v.w[j] ? j : 0]]; o.pal.push_back(p); } o.tri.push_back((u32)a); } }
}
// ---- Buffers of ours, and descriptions that name them
struct CGeo { u64 vb = 0, md = 0; u32 sheet = 0; };
struct Bank { const Costume* c = nullptr; CMesh m; u64 like = 0, vcl = 0, md = 0; u32 sheet = 0, levels = 0, made = 0; bool failed = false; float lean = 0, amp0 = 0, amp1 = 0; std::vector<u64> vb; };
enum { PHASES = 56, LEVELS = 12, HOODLEVELS = 3 };
struct Wear { std::vector<CGeo> still; int sheet = 0; std::shared_ptr<Bank> bank; CGeo calm; std::vector<std::shared_ptr<struct Loose>> loose; std::vector<std::pair<u8, u8>> caps; };  // for one host: what lies still, what sways, and that without wind
static std::vector<std::shared_ptr<Bank>> g_banks;
static u64 cosVcl(u64 vb, const CMesh& m) {  // the second description of the same layout
    u64 was = ptr(vb + 0x40), v = dup(was, 0x160); u32 h[23]; if (!v || !rd(get<u64>(vb + 0x18), h, sizeof h)) return 0;
    for (int ch = 0; ch < 52; ch++) { u32 o = *(u32*)(v + ch * 4); if (!o) continue; for (int s = 1; s < 23; s++) if (h[s] && (h[s] >> 8) * 2 == o) { *(u32*)(v + ch * 4) = m.off[s]; break; } }
    *(u32*)(v + 0x138) = m.n << 10 | (*(u32*)(v + 0x138) & 0x3FF); return v;
}
static u64 cosVb(u64 like, u64 vcl, const std::vector<u8>& d, bool live = false,bool shared=false) { u64 b = cosBuffer(like, d.data(), d.size(), live,shared?1:0), c = b ? alike(like, b) : 0; if (!c) return 0; *(u64*)(c + 0x40) = vcl; return c; }
static u64 cosMd(u64 geo, const CMesh& m,bool shared=false) { u64 was = ptr(geo + 0x40), h = dup(was, 0x40), b = h ? cosBuffer(ptr(was), m.md.data(), m.md.size() * 4,false,shared?2:0) : 0; if (!b) return 0; *(u64*)h = b; *(u64*)(h + 8) = m.header; return h; }
namespace formation53 {static void record(const Costume&,const CGeo&,const CMesh&,const CPiece&);}
static bool cosGeo(const Costume& c, const CPiece& p, u64 geo, u32 sheet, CGeo& o, CMesh* keepIt = nullptr) {
    u64 like = ptr(geo + 8); u32 head[32]; CMesh m; if (!like || !rd(get<u64>(like + 0x18), head, 128) || !cosMesh(c, p, head, m)) return false; u64 v = cosVcl(like, m); if (!v) return false;
    bool shared=formation53::own(c.look); o.vb = cosVb(like, v, m.vb,false,shared); o.md = cosMd(geo, m,shared); o.sheet = sheet; formation53::record(c,o,m,p); if (keepIt) *keepIt = std::move(m); return o.vb && o.md;
}
// The game's own pieces of a person have at most 108 clusters and 13,534 triangles. Batman's had 355 and 39,082 in one, more than any piece that was ever seen
// to work, and the whole computer stood still right after he was put on (24 Dec). So a piece that is larger is cut in two along what lies together, until all fit.
enum { MOST_LUMPS = 120, MOST_TRIS = 13500, MOST_REFS = 15000 };
static bool cosGeos(const Costume& c, const CPiece& p, u64 geo, u32 sheet, std::vector<CGeo>& o, CMesh* keepIt = nullptr, int deep = 0) {
    size_t nt = p.tri.size() / 3; u32 lumps = 0, refs = 0; { u64 like = ptr(geo + 8); u32 head[32]; if (!like || !rd(get<u64>(like + 0x18), head, 128)) return false; if (nt <= MOST_TRIS && p.from.size() <= MOST_REFS) { CMesh m; if (!cosMesh(c, p, head, m)) return false; lumps = (u32)(m.header & 0xFFFF); refs = (u32)(m.header >> 40); } }
    if (lumps && lumps <= MOST_LUMPS && refs <= MOST_REFS) { CGeo g; if (!cosGeo(c, p, geo, sheet, g, keepIt)) return false; o.push_back(g); return true; }
    if (deep > 7 || nt < 200) return false; float lo[3] = { 9, 9, 9 }, hi[3] = { -9, -9, -9 }; auto mid = [&](size_t t, int k) { float x = 0; for (int j = 0; j < 3; j++) x += c.v[p.from[p.tri[t * 3 + j]]].p[k]; return x; };
    for (size_t t = 0; t < nt; t++) for (int k = 0; k < 3; k++) { float x = mid(t, k); lo[k] = std::min(lo[k], x); hi[k] = std::max(hi[k], x); } int k = 0; for (int q = 1; q < 3; q++) if (hi[q] - lo[q] > hi[k] - lo[k]) k = q;
    std::vector<std::pair<float, u32>> by(nt); for (size_t t = 0; t < nt; t++) by[t] = { mid(t, k), (u32)t }; std::sort(by.begin(), by.end());
    for (int half = 0; half < 2; half++) { CPiece q; std::vector<int> at(p.from.size(), -1); for (size_t i = half ? nt / 2 : 0; i < (half ? nt : nt / 2); i++) for (int j = 0; j < 3; j++) { u32 v = p.tri[by[i].second * 3ull + j]; if (at[v] < 0) { at[v] = (int)q.from.size(); q.from.push_back(p.from[v]); q.pal.push_back(p.pal[v]); } q.tri.push_back((u32)at[v]); }
        if (!cosGeos(c, q, geo, sheet, o, nullptr, deep + 1)) return false; }
    return true;
}
// How many pieces are drawn stands at +0x36, without those of another kind (+0x16, or half of +0x35): with the host's own number only the first was (24 Dec: no cape).
static u64 nowMs();
// The game leaves out a part that is not in view, by the box and ball it has around it (+0x20 middle and size, +0x30, +0x40). Ours had those of the
// part they take the place of: with the legs out of view went the pieces of cloak and armor the legs carry (24 Dec: flicker). Now all have the suit's.
static void wide(u64 d, float room = 1.15f) {
    float* b = (float*)(d + 0x20); for (int k = 0; k < 3; k++) if (!(b[4 + k] < b[8 + k]) || !(b[k] >= b[4 + k] - .01f && b[k] <= b[8 + k] + .01f) || fabsf(b[4 + k]) > 5 || fabsf(b[8 + k]) > 5) return; if (!(b[3] > 0 && b[3] < 8)) return;
    for (int k = 0; k < 3; k++) b[k] = 0, b[4 + k] = -room, b[8 + k] = room; b[3] = room * 1.4f;
}
// One of the lead's own materials once more, with pictures of ours in it: numbers and list are copied, so nothing of the game's is ever changed. (Until 24 Dec
// our pictures were put into the lead's own materials. The game hands those on, and other people walked about in pieces of armor.)
static u32 picsOf(u64 ef) {  // the list also names samplers and other things: only kind 0 has a place among a material's pictures
    u64 defs = ptr(ef + 0x50); u32 n = get<u8>(ef + 4), o = 0; if (!defs || n > 128) return 0; for (u32 i = 0; i < n; i++) { u32 d[4]; if (!rd(defs + i * 16ull, d, 16)) return 0; if (!(d[3] & 0xFF)) o = std::max(o, (d[2] & 0xFFFF) + 1); } return o;
}
static const char* g_ownWhy = ""; typedef std::vector<std::pair<u32, u64>> Pics;
static std::map<u64, u64> g_madeShader; static std::map<std::vector<u64>, u64> g_madeGroup;
static u64 ownShader(u64 s, const Pics& put1) {
    auto& made = g_madeShader; auto no = [](const char* w) { g_ownWhy = w; return 0ull; }; if (!g_matMake) return no("not on this game build"); u64 p = ptr(s), ef = ptr(p), v = ptr(s + 0x10), n = ptr(s + 8), sz = ptr(ef + 0x18); if (!s || !p || !ef || !v) return no("no material");
    u32 np = picsOf(ef), nb = get<u8>(ef), all4 = get<u8>(p + 0xCFD); if (!np || np > 128) return no("number of pictures"); if (nb > 16 || (nb && (!n || !sz))) return no("number blocks"); std::vector<u64> pics(np); if (!rd(v, pics.data(), np * 8ull)) return no("pictures");
    std::vector<std::pair<int, u64>> in; for (auto& x : put1) { int q = texture(s, x.first); if (q < 0) continue; u64 e = F.find(x.second); if (q >= (int)np || !e) return no("our picture"); pics[q] = 0; in.push_back({ q, e }); } if (in.empty()) return no("no place for our picture");
    std::vector<u8> all; std::vector<u32> at; for (u32 i = 0; i < nb; i++) { u32 size = get<u16>(sz + i * 2ull); u64 from = ptr(n + i * 8ull); at.push_back((u32)all.size()); if (!size) continue; if (!from || size > 16384) return no("numbers"); all.resize(all.size() + ((size + 15) & ~15u)); if (!rd(from, &all[at.back()], size)) return no("numbers"); }
    std::vector<u64> k = pics; k.push_back(p); for (auto& x : in) k.push_back(x.first), k.push_back(x.second); k.push_back(all.empty() ? 1 : mark(all.data(), all.size())); u64& g = made[mark((u8*)k.data(), k.size() * 8)]; if (g) return g; if (made.size() > 512) return no("too many");
    u64 ns = dup(s, 0x40), nv = g_block.take(np * 8ull), nn = g_block.take(nb * 8ull + 8), nd = g_block.take(all.size() + 16); if (!ns || !nv || !nn || !nd) return no("room");
    if (!all.empty()) memcpy((void*)nd, all.data(), all.size()); for (u32 i = 0; i < nb; i++) ((u64*)nn)[i] = nd + at[i]; for (u32 i = 0; i < np; i++) { u64 x = pics[i]; if (x & OURS) keepPic(x & ~OURS); ((u64*)nv)[i] = x; } for (auto& x : in) { keepPic(x.second); ((u64*)nv)[x.first] = OURS | x.second; }
    *(u64*)(ns + 8) = nn; *(u64*)(ns + 0x10) = nv; *(u64*)(ns + 0x30) = 0; g_matMake(ns); u64 t = *(u64*)(ns + 0x30); if ((nb || all4) && (!t || !get<u64>(t))) return no("graphics memory"); return g = ns;  // one without numbers has none, the game's own neither
}
static u64 ownGroup(u64 like, const std::vector<u64>& s) {
    auto& made = g_madeGroup; auto k = s; k.push_back(like); u64& g = made[k]; if (g) return g; u64 ng = dup(like, 0x40), a = g_block.take(32); if (!ng || !a || s.size() > 4) return 0; for (size_t i = 0; i < s.size(); i++) ((u64*)a)[i] = s[i];
    *(u64*)(ng + 0x10) = a; *(u16*)(ng + 0x18) = *(u16*)(ng + 0x1A) = (u16)s.size(); return g = ng;
}
static u64 ownMaterial(u64 group, u64 color) { if (!group || get<u16>(group + 0x18) != 1) { g_ownWhy = "more than one material"; return 0; } u64 s = ownShader(ptr(ptr(group + 0x10)), { { COLOR, color } }); return s ? ownGroup(group, { s }) : 0; }
static u32 pass59(u32 host,u32 donor,int level=0){
    if(level && !host)return 0;
    return host>=256 && (host&255)?host:donor;
}
static u64 cosDrawable(u64 host, u64 like, u64 geo, u32 bones, const std::vector<CGeo>& gs, u64 group, float room = 1.15f) {  // host: whose bones; like, geo: the skin piece whose layout and way of being drawn we use
    size_t n = gs.size(); u64 lod = ptr(host + 0x50), d = g_block.take(0x200), l = dup(lod, 0x80), mo = dup(ptr(ptr(lod)), 0x100), ml = g_block.take(16), gl = g_block.take(n * 8), ix = g_block.take(n * 2 + 8); if (!n || !d || !rd(host, (void*)d, 0x180) || !l || !mo || !ml || !gl || !ix) return 0;
    for (size_t i = 0; i < n; i++) { u64 g = dup(geo, 0x100); if (!g) return 0; *(u64*)(g + 8) = gs[i].vb; *(u64*)(g + 0x40) = gs[i].md; *(u16*)(g + 0x2C) = (u16)bones; ((u64*)gl)[i] = g; ((u16*)ix)[i] = (u16)gs[i].sheet; }
    *(u64*)ml = mo; *(u64*)l = ml; *(u16*)(l + 8) = 1; *(u64*)(mo + 8) = gl; *(u16*)(mo + 0x10) = (u16)n; *(u16*)(mo + 0x36) = (u16)n; *(u16*)(mo + 0x16) = 0; *(u8*)(mo + 0x35) &= 1; *(u64*)(mo + 0x20) = ix; *(u64*)(d + 0x10) = group;
    // Retain each host LOD's actual pass membership. The material donor's
    // near mask alone may lack an entire view of this part.
    for(int k=0;k<4;k++){
        *(u64*)(d+0x50+k*8)=l;
        u32 pass=get<u32>(host+0x80+k*4);
        *(u32*)(d+0x80+k*4)=pass59(pass,get<u32>(like+0x80),k);
    }
    if (u64 x = ptr(host + 0xB0); x && ptr(x + 0x40)) { u64 e = dup(x, 0x50), bx = g_block.take(n * 0x50); if (e && bx) { for (size_t i = 0; i < n; i++) { float b[20] = { -room, -room, -room, 0, room, room, room, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 }; memcpy((void*)(bx + i * 0x50), b, 0x50); } *(u64*)(e + 0x40) = bx; *(u16*)(e + 0x48) = (u16)n; *(u64*)(d + 0xB0) = e; } } wide(d, room);  // the box it is squeezed into further away
    return d;
}
static std::atomic<u32> g_frameNo{ 0 };
#include "moving.h"
// What follows one of our drawables in memory. The game draws a mesh through the table at its beginning; in ours that leads to suitDraw, which
// draws the shape of this frame, or a head and the hood after it. So it does not matter by which of the game's two ways a part is drawn.
struct LensVariants {u64 d[17]{};};
struct Side { std::atomic<LensVariants*> optics; PlainFn draw; std::atomic<const u64*> wind; std::atomic<u32> winds; std::atomic<u64> extra; std::atomic<const Live*> live; std::atomic<u32> times; u32 piece; std::atomic<u32> all; std::atomic<u64> still; std::atomic<struct Run*> run; std::atomic<struct Joint*> joint; };
static_assert(sizeof(Side) <= 0x80); static std::vector<Side*> g_sides;
static void suitDraw(u64 d, u64 place, u32 mask, u64 level, u16 zero, u64 material) {
    Side* s = (Side*)(d + 0x180); s->times.fetch_add(1, std::memory_order_relaxed); s->all.fetch_add(1, std::memory_order_relaxed); u64 x = d;
    Joint* j = s->joint.load(std::memory_order_acquire); Run* r = s->run.load(std::memory_order_acquire); const u64* w = s->wind.load(std::memory_order_acquire); Bones bones; if (j || r || w) bones = bonesNow(); if (j) limbsOf(*j, bones); if (r) { int i = clothFrame(*r, bones); if (i >= 0) x = r->draw[i]; }
    if (w) x = w[shapeOf(windOf(bones.list ? bones.list : *(u64*)place), s->winds)];
    if (u64 a = s->still.load(std::memory_order_acquire); a && x != d) s->draw(a, place, mask, level, zero, material);  // what lies still is the same mesh in every frame; only the cape is another one
    if(x==d)if(auto* glass=s->optics.load(std::memory_order_acquire)){
        if(u64 a=glass->d[formation53::lensFrame.load()])x=a;
    }
    s->draw(x, place, mask, level, zero, material);
    if (u64 e = s->extra.load(std::memory_order_acquire)) if (const Live* l = s->live.load(std::memory_order_acquire); l && lives(l)) { g_hoodN.fetch_add(1, std::memory_order_relaxed); plainDraw(e, place, mask, l->material); }
}
static bool sided(u64 d, u32 piece,bool monitor=true) {  // d: ours, with 0x80 bytes more behind it
    static std::map<u64, u64> tables; u64 vt = *(u64*)d; u64& t = tables[vt]; if (!t) { u8* m = keep(0x400); if (!m || (!rd(vt - 8, m, 0x400) && !rd(vt - 8, m, 0x48))) return false; *(u64*)(m + 8 + 0x18) = (u64)suitDraw; t = (u64)m + 8; }
    Side* s = (Side*)(d + 0x180); memset((void*)s, 0, sizeof *s); s->draw = (PlainFn)get<u64>(vt + 0x18); { static bool told = false; if (!told && !notesOf((u64)s->draw)) told = true, say("cloth: the game draws in a way that is not known here, capes stay still"); } s->piece = piece; *(u64*)d = t; if (monitor && g_sides.size() < 64) g_sides.push_back(s); return true;
}
struct Clones { Where* where = nullptr; Run* run = nullptr; bool noRun = false; u64 calm = 0, group = 0, rest = 0; std::vector<u64> wind; };  // of one host drawable
static std::map<std::array<u64, 7>, Clones> g_clones;
// Two people can wear one suit, a lead and a companion or the editor's copy, and their parts are the same meshes of the game. Each has drawables
// of their own, or one's would name the other's materials. A place is used again when nobody has had it for three seconds.
struct Place { u64 who; u64 at; }; static Place g_places[32];
static u64 placeFor(u64 who) {
    u64 now = nowMs(); int free1 = -1; for (int i = 0; i < 32; i++) { if (g_places[i].who == who) { g_places[i].at = now; return i + 1; } if (free1 < 0 && (!g_places[i].who || now - g_places[i].at > 3000)) free1 = i; }
    if (free1 < 0) return 0; g_places[free1] = { who, now }; return free1 + 1;
}
static void clothBegin(Clones& c, u64 host, u64 like, u64 geo, u32 bones, const Wear& w, u64 group, Folk* folk, u64 who, float room) {
    auto r = std::make_unique<Run>(); r->folk = folk; r->where = c.where; u64 rest = w.still.empty() ? 0 : cosDrawable(host, like, geo, bones, w.still, group, room); auto no = [&](const char* t) { c.noRun = true; say("costume %s: what hangs on it stays still: %s", w.loose[0]->c->look.c_str(), t); }; if (!w.still.empty() && !rest) return no("no room"); std::vector<std::vector<CGeo>> gs(RING); bool same = true;
    for (auto& l : w.loose) { Run::One o{ l, motionOf(who, l->c->look, l->what), {} }; for (int i = 0; i < RING; i++) { u64 v = cosVb(l->like, l->vcl, l->m.vb, true); if (!v) return no("no live memory"); Buf b = buf(v); MEMORY_BASIC_INFORMATION q{}; if (!VirtualQuery((void*)b.cpu, &q, sizeof q) || q.State != MEM_COMMIT || !(q.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) || (u64)q.BaseAddress + q.RegionSize < b.cpu + l->m.vb.size()) return no("its memory cannot be written"); same &= b.cpu == b.gpu; o.cpu[i] = b.cpu; gs[i].push_back({ v, l->md, l->sheet }); } r->ones.push_back(std::move(o)); }
    for (auto& g : gs) { u64 d = cosDrawable(host, like, geo, bones, g, group, room); if (!d) return no("no room"); r->draw.push_back(d); } c.rest = rest; c.run = r.release(); Side* s = (Side*)(c.calm + 0x180); s->still.store(rest, std::memory_order_release); s->run.store(c.run, std::memory_order_release); std::string t; for (auto& l : w.loose) t += std::string(t.empty() ? "" : " and ") + LOOSE[l->what]; say("costume %s: moves by itself now: %s (%s memory)", w.loose[0]->c->look.c_str(), t.c_str(), same ? "shared" : "mapped");
}
// The order of a person's bones: every part has a list of numbers, one for each of its bones, and the person one of all the numbers in the order they are drawn with.
struct Order { u64 r = 0; u32 count = 0; std::map<u32, u16> at; };
static const Order& orderOf(u64 r) {  // read again when the person's parts or their order changed
    static std::map<u64, std::pair<u64, Order>> all; if (all.size() > 64) all.clear(); auto& o = all[r]; u32 count = get<u32>(r + 0xB8), n = get<u32>(r + RD_COUNT); u64 list = ptr(r + 0xB0), lists = ptr(r + 0x90), en = ptr(r + RD_ENTRY); std::vector<u16> v(count <= 2048 ? count : 0); Order none; none.r = r;
    if (v.empty() || !lists || !en || n > 64 || !rd(list, v.data(), v.size() * 2)) { o = { 0, none }; return o.second; } u64 m = mark((u8*)v.data(), v.size() * 2); for (u32 i = 0; i < n; i++) for (int k = 0; k < 3; k++) m = m * 0x100000001B3ull ^ get<u64>(en + i * (u64)ENTRY + SLOT[k]); m |= 1; if (o.first == m) return o.second;
    none.count = count; std::map<u16, u16> place; for (u32 i = 0; i < count; i++) place[v[i]] = (u16)i;
    for (int k = 0; k < 3; k++) for (u32 i = 0; i < n; i++) { u64 mo = modelOf(ptr(en + i * (u64)ENTRY + SLOT[k])); u32 nb = get<u16>(mo + 0x14); std::vector<u32> h(nb); if (!mo || !nb || nb > 256 || !rd(ptr(mo + 0x28), h.data(), nb * 4ull)) continue;  // the nearest first
        for (int s = 0; s < 4; s++) { std::vector<u16> q(nb + 1); if (!rd(ptr(lists + i * 0x40ull + s * 16 + 8), q.data(), q.size() * 2) || q[0] != nb) continue; std::vector<std::pair<u32, u16>> in; bool fits = true; for (u32 b = 0; b < nb && fits; b++) { auto f = place.find(q[b + 1]); u16 p = f == place.end() ? 0xFFFF : f->second; auto a = none.at.find(h[b]); fits = a == none.at.end() || a->second == p || p == 0xFFFF; if (p != 0xFFFF) in.push_back({ h[b], p }); } if (fits) { none.at.insert(in.begin(), in.end()); break; } } }
    o = { m, none }; return o.second;
}
static void placesOf(Where& w, const Order& o, u64 host) {
    u64 mo = modelOf(host); u32 nb = get<u16>(mo + 0x14); std::vector<u32> h(nb); Places p; if (!o.count || !nb || nb > 256 || !rd(ptr(mo + 0x28), h.data(), nb * 4ull)) return; p.count = o.count; p.n = nb; u32 none = 0; for (u32 i = 0; i < nb; i++) { auto f = o.at.find(h[i]); p.of[i] = f == o.at.end() ? (none++, (u16)0xFFFF) : f->second; }
    const Places* now = w.now.load(); if (now && *now == p) return; static std::set<std::string> told; if (none && told.size() < 8) { char t[96]; sprintf_s(t, "cloth: %u of %u bones of a part are not in the person's list of %u", none, nb, o.count); if (told.insert(t).second) say("%s", t); }
    u64 m = g_block.take(sizeof p); if (!m) return; memcpy((void*)m, &p, sizeof p); w.before.store(now, std::memory_order_release); w.now.store((const Places*)m, std::memory_order_release);
}
// Aegis-only progressive skinning. Build immutable index sets on the wardrobe thread.
// Render passes use the same frame number and share the normal skinned vertex stream.
namespace formation53 {
struct Bank53 {
 Slice slice;u64 md[steps]{},delta[steps]{};bool bad=false;
 const Costume* c=nullptr;u64 glass[17]{};CPiece skin;std::vector<u32> born[steps];CGeo rim[steps]{};bool skipped[steps]{};
};
static std::map<u64,Bank53> banks;
static std::map<u64,std::vector<CGeo>> decks;
static std::map<std::array<u64,10>,std::unique_ptr<Frames>> compiled;
static size_t bytes=0;
// Keep a compact list of triangles entering each step. The two youngest rows
// use an alternative UV set, never a second coplanar surface.
static void recipe(Bank53& b,const CMesh& m,const CPiece& p,const Costume& c){
 b.c=&c;b.skin.from=p.from;b.skin.pal=p.pal;if(!p.from.empty() && c.v[p.from.front()].z==54)b.skin.tri=p.tri;
 unsigned base=3+4*(m.md[0]&65535);
 for(unsigned i=0;i<m.md[1];i++){
  unsigned t=m.md[base+i],off=m.md[4+4*(t>>21)]&65535;
  for(unsigned j=0;j<3;j++){
   unsigned r=off+((t>>(j*7))&127);
   u32 v=(m.md[base+m.md[1]+r/2]>>((r&1)*16))&65535;
   b.born[b.slice.gate[i]].push_back(v);
  }
 }
}
static bool bandMesh(const Bank53& b,int q,const u32* head,CMesh& m){
 CPiece sub;
 std::vector<int> ids(b.skin.from.size(),-1);
 for(int age=0;age<bandSteps;age++)for(u32 ix:b.born[q-age]){
  int& n=ids[ix];
  if(n<0){n=int(sub.from.size());sub.from.push_back(b.skin.from[ix]);sub.pal.push_back(b.skin.pal[ix]);}
  sub.tri.push_back(n);
 }
 if(sub.tri.empty() || !cosMesh(*b.c,sub,head,m) || (m.header&65535)>MOST_LUMPS || (m.header>>40)>MOST_REFS)return false;
 float us;memcpy(&us,&head[31],4);
 if(us<.97f)return false;
 for(size_t i=0;i<m.from.size();i++){
  const auto& v=b.c->v[m.from[i]];float uv[2];
  fireUV(v.p,v.isl,q,uv);
  u32 word=0;
  for(int k=0;k<2;k++)word|=u32(uv[k]/us*32767+.5f)<<(k*16);
  for(int k:{3,4,14,15})if(m.off[k])memcpy(&m.vb[m.off[k]+4*i],&word,4);
 }
 return true;
}
static bool edge(Bank53& b,u64 geo,int q,CGeo& out){
 if(b.born[q].empty() && (bandSteps==1 || b.born[q-1].empty()))return true;
 if(b.rim[q].vb){out=b.rim[q];return true;}
 if(b.skipped[q])return false;
 b.skipped[q]=true;
 u64 like=ptr(geo+8);u32 head[32];CMesh m;
 if(!like||!rd(get<u64>(like+0x18),head,128)||!bandMesh(b,q,head,m))return false;
 size_t total=m.md.size()*4+m.vb.size();
 if(bytes+total>(112ull<<20))return false;
 u64 v=cosVcl(like,m);if(!v)return false;
 size_t initial=g_cosBytes;u64 vb=cosVb(like,v,m.vb,false,true);if(!vb)return false;
 u64 md=cosMd(geo,m,true);if(!md)return false;
 bytes+=g_cosBytes-initial;
 out=b.rim[q]={vb,md,2};return true;
}
static void record(const Costume& c,const CGeo& g,const CMesh& m,const CPiece& p){
 if(!own(c.look)||!g.md||banks.size()>=1024)return;
 auto& b=banks[g.md];b.bad=!b.slice.init(c,m);if(!b.bad)recipe(b,m,p,c);
}
// Every fourth nonempty stage is a reusable prefix. Other stages need
// only the next 1-3 batches of triangles. The vertex buffer never changes.
static int prefixEnd(const Bank53& b,int q){
 if(q<=b.slice.first || q>=b.slice.last)return 0;
 int rank=0,end=0;
 for(int j=b.slice.first;j<=q;j++)if(!b.born[j].empty() && ++rank%4==0)end=j;
 return rank%4?end:0;
}
static u64 partial(const CGeo& g,u64 geo,int q,int after=0){
 auto it=banks.find(g.md);if(it==banks.end())return ~0ull;
 auto& b=it->second;
 if(b.bad)return ~0ull;
 if(q<b.slice.first)return 0;
 if(q>=b.slice.last)return g.md;
 while(q>b.slice.first && b.born[q].empty())--q;
 auto& slot=after?b.delta[q]:b.md[q];
 if(!slot){
  CMesh m;
  if(!b.slice.select(q,m,after)||bytes+m.md.size()*4>(128ull<<20)){b.bad=true;return ~0ull;}
  size_t initial=g_cosBytes;
  slot=cosMd(geo,m,true);
  bytes+=g_cosBytes-initial;
  if(!slot){b.bad=true;return ~0ull;}
 }
 return slot;
}
// Independent skinned glass material coordinates. The helmet and the two eye
// inserts retain their original vertex positions, depth, visibility and weights.
static bool glassMesh(const Bank53& b,const u32* h,int level,CMesh& m){
 if(!b.c||level<0||level>16||b.skin.from.empty())return false;
 for(u32 i:b.skin.from)if(b.c->v[i].z!=54)return false;
 if(!cosMesh(*b.c,b.skin,h,m))return false;
 float us;memcpy(&us,&h[31],4);if(!(us>=1.f && us<64.f))return false;
 for(unsigned i=0;i<m.n;i++){
  const auto& v=b.c->v[m.from[i]];
  float u=v.uv[0]+(level%6)/6.f,y=v.uv[1]+(level/6-1)/15.f;
  if(!(u>0 && u<1 && y>.60f && y<.80f))return false;
  u32 uv=u32(u/us*32767+.5f)|(u32(y/us*32767+.5f)<<16);
  for(int k:{3,4,14,15})if(m.off[k])memcpy(&m.vb[m.off[k]+4*i],&uv,4);
 }
 return true;
}
static void optics(u64 calm,u64 host,u64 like,u64 geo,u32 bones,u64 group,const std::vector<CGeo>& gs){
 for(size_t j=0;j<gs.size();j++){
  auto it=banks.find(gs[j].md);if(it==banks.end())continue;
  auto& b=it->second;
  if(!b.c || b.skin.from.empty() || b.c->v[b.skin.from.front()].z!=54)continue;
  u64 model=ptr(geo+8);u32 h[32];
  if(!model||!rd(get<u64>(model+0x18),h,128))return;
  auto* table=new LensVariants{};
  for(int k=0;k<=16;k++){
   if(k==6)continue;
   if(!b.glass[k]){
    CMesh m;if(!glassMesh(b,h,k,m))continue;
    u64 vcl=cosVcl(model,m);if(!vcl)continue;
    b.glass[k]=cosVb(model,vcl,m.vb,false,true);
   }
   if(!b.glass[k])continue;
   auto parts=gs;parts[j].vb=b.glass[k];
   table->d[k]=cosDrawable(host,like,geo,bones,parts,group);
  }
  ((Side*)(calm+0x180))->optics.store(table,std::memory_order_release);
  static bool logged=false;if(!logged){logged=true;say("Aegis V6.6.1: skull-bound glass, off=%d, full=%d",int(table->d[0]!=0),int(table->d[16]!=0));}
  break;
 }
}
static void remember(u64 calm,const std::vector<CGeo>& gs){
 if(calm && !gs.empty() && banks.count(gs.front().md) && !decks.count(calm))decks[calm]=gs;
}
static int cover(const Costume& c,const Part& p,bool head){
 if(head || in(c.keep,p.piece) || in(c.carry,p.piece))return 38;
 auto pal=paletteOf(c,p.d);
 float bottom=1,top=-2,reach=0;
 for(int i:pal)if(i>=0 && size_t(i)<c.b.size()){
  auto a=c.b[i].at;bottom=std::min(bottom,a[2]);top=std::max(top,a[2]);reach=std::max(reach,fabsf(a[0]));
 }
 if(top<bottom)return 31;
 if(bottom<-.72f)return 32;
 if(bottom<-.24f)return 26;
 if(bottom>.50f)return 38;
 if(reach>.51f)return 27;
 if(reach>.35f)return 20;
 if(top>.53f && bottom>.28f)return 37;
 if(bottom<-.03f)return 19;
 return 16;
}
static const Frames* compile(u64 calm,const Part& p,const Live* live,u64 like,u64 geo,int cover){
 auto deck=decks.find(calm);
 if(deck==decks.end() || !live)return nullptr;
 Source58 stamp{};
 if(!source58(p.d,stamp))return nullptr;
 std::array<u64,10> key{calm,(u64)live,(u64)cover};
 std::copy(stamp.begin(),stamp.end(),key.begin()+3);
 auto it=compiled.find(key);
 if(it!=compiled.end())return it->second.get();
 if(compiled.size()>=300)return nullptr;
 auto& slot=compiled[key];
 auto out=std::make_unique<Frames>();out->source=stamp;
 u32 bones=get<u16>(modelOf(p.d)+0x14);
 if(!bones || bones>256)return nullptr;
 std::vector<u64> last;
 u64 prev=0;
 for(int q=1;q<steps;q++){
  std::vector<CGeo> parts;
  std::vector<u64> ids;
  for(auto g:deck->second){
   CGeo edgePart{};
   auto b=banks.find(g.md);
   bool fire=deck->second.size()<=12 && b!=banks.end() && edge(b->second,geo,q,edgePart);
   int stage=fire?q-bandSteps:q;
   int split=deck->second.size()<=8 && b!=banks.end()?prefixEnd(b->second,stage):0;
   if(split){
    u64 base=partial(g,geo,split);
    if(!base || base==~0ull)return nullptr;
    parts.push_back({g.vb,base,g.sheet});ids.push_back(base);
   }
   auto md=partial(g,geo,stage,split);
   if(md==~0ull)return nullptr;
   if(md){g.md=md;parts.push_back(g);ids.push_back(md);}
   if(fire && edgePart.vb){parts.push_back(edgePart);ids.push_back(edgePart.md);}
  }
  if(parts.empty())continue;
  if(ids!=last){
   prev=cosDrawable(p.d,like,geo,bones,parts,live->material,1.8f);
   if(!prev)return nullptr;
   last=ids;
  }
  out->solo[q]=prev;
  if(q>=cover)continue;
  if(prev==out->solo[q-1]){out->pair[q]=out->pair[q-1];continue;}
  // Draw the original part with its own material, then the growing shell on the same bones.
  u64 d=g_block.take(0x200);
  if(!d||!rd(p.d,(void*)d,0x180)||!sided(d,p.piece,false))return nullptr;
  wide(d);
  auto* side=(Side*)(d+0x180);
  side->live.store(live);side->extra.store(prev);out->pair[q]=d;
 }
 Source58 current{};
 if(!source58(p.d,current) || stamp!=current){compiled.erase(key);return nullptr;}
 slot=std::move(out);
 return slot.get();
}
}
static const Clones& cosClones(u64 host, u32 piece, u64 like, u64 geo, u32 bones, const Wear& w, u64 group, u64 key, u64 who, const Order* order = nullptr) {
    Clones& c = g_clones[{ host, ptr(host + 0x50), modelOf(host), geo, key, group, ptr(modelOf(host)+0x28) }]; if (!c.where) c.where = new Where; if (order && (!w.loose.empty() || !w.caps.empty())) placesOf(*c.where, *order, host); bool sways = w.calm.vb != 0; float room = w.loose.empty() ? 1.15f : 1.8f; Folk* folk = &g_folk[who <= 32 ? who : 0];
    if (!c.calm) { auto g = w.still; if (sways) g.push_back(w.calm); for (auto& l : w.loose) g.push_back(l->calm); if (!g.empty()) { u64 d = cosDrawable(host, like, geo, bones, g, group, room); if (d && sided(d, piece)) { c.calm = d, c.group = group; formation53::remember(d,g); formation53::optics(d,host,like,geo,bones,group,g); if (!w.caps.empty()) { auto* j = new Joint; j->folk = folk; j->where = c.where; j->caps = w.caps; ((Side*)(d + 0x180))->joint.store(j, std::memory_order_release); } } } }
    if (!c.run && c.calm && !w.loose.empty() && !c.noRun) clothBegin(c, host, like, geo, bones, w, group, folk, who, room);
    if (c.wind.empty() && c.calm && w.bank && w.bank->made == w.bank->vb.size() && !w.bank->failed) { std::vector<u64> o; u64 rest = w.still.empty() ? 0 : cosDrawable(host, like, geo, bones, w.still, group); if (!w.still.empty() && !rest) return c; for (u64 v : w.bank->vb) { std::vector<CGeo> g{ { v, w.bank->md, w.bank->sheet } }; u64 d = cosDrawable(host, like, geo, bones, g, group); if (!d) return c; o.push_back(d); } c.wind = o; c.rest = rest; Side* s = (Side*)(c.calm + 0x180); s->still.store(rest, std::memory_order_release); s->winds = (u32)c.wind.size(); s->wind.store(c.wind.data(), std::memory_order_release); }
    // Published geometry retains its original material group for in-flight draws.
    return c;
}
static u64 hooded(u64 head, u64 person, u32 piece, u64 hood, const Live* live) {  // the head, and right after it the hood
    static std::map<std::array<u64, 2>, u64> made; u64& d = made[{ head, person }]; if (!d) { d = g_block.take(0x200); if (d && (!rd(head, (void*)d, 0x180) || !sided(d, piece))) d = 0; if (!d) return 0; wide(d); }
    Side* s = (Side*)(d + 0x180); s->live.store(live, std::memory_order_release); s->extra.store(hood, std::memory_order_release); return d;
}
static void banksTick() {  // a few of the ready-made shapes each time, so that nothing stutters
    int left = 12; for (auto& b : g_banks) while (left && !b->failed && b->made < b->vb.size()) { u32 l = b->made / PHASES; float t = b->levels > 1 ? l / float(b->levels - 1) : 0; cosPoints(*b->c, b->m, COS_LO, COS_SC, b->lean * t, b->amp0 + (b->amp1 - b->amp0) * t, (b->made % PHASES) / float(PHASES));
        u64 v = cosVb(b->like, b->vcl, b->m.vb); if (!v) { b->failed = true; say("wind: no more room, this part stays still"); break; } b->vb[b->made++] = v; left--; if (b->made == b->vb.size()) say("wind: %u shapes ready (%u MB for costumes)", b->made, (u32)(g_cosBytes >> 20)); }
}
static std::map<u64, float> g_worst; static std::map<u64, std::vector<Wear>> g_wears;  // by costume, bones and layout of the hosts
// lead: who decides which host carries what. The same for every distance: one mesh may stand for two of them, and then the suit's pieces must not lie elsewhere.
// Keep the distant cape as one piece on the upper torso, even if the reduced
// palette drops cloth joints. Slots are local to the current skeleton.
static bool capeMotion66(bool rival,bool hero,bool squad,bool settled,bool nearRig,bool distant,int level){
    if(squad && rival)return true;
    return settled && (squad?(nearRig && !distant):(hero || level<2));
}
static bool anchorCape63(const Costume& c,const std::vector<std::vector<int>>& pals,std::vector<std::array<CPiece,8>>& ps){
    if(ps.size()!=pals.size())return false;
    for(int bone:{114,435,113,472,112,111,110,109,1}){
        for(size_t h=0;h<pals.size();h++){
            auto f=std::find(pals[h].begin(),pals[h].end(),bone);
            if(f==pals[h].end() || f-pals[h].begin()>=256)continue;
            CPiece rebuilt;std::vector<int> slots(c.v.size(),-1);
            std::array<u8,8> skin{};skin.fill(u8(f-pals[h].begin()));
            for(size_t j=0;j<c.t.size();j+=3)if(c.v[c.t[j]].kind==K_CAPE)for(int i=0;i<3;i++){
                u32 idx=c.t[j+i];
                if(slots[idx]<0){slots[idx]=int(rebuilt.from.size());rebuilt.from.push_back(idx);rebuilt.pal.push_back(skin);}
                rebuilt.tri.push_back(slots[idx]);
            }
            if(rebuilt.tri.empty())return false;
            for(auto& a:ps)a[3]=CPiece{};
            ps[h][3]=std::move(rebuilt);
            return true;
        }
    }
    return false;
}
static const std::vector<Wear>* cosWears(const Costume& c, const std::vector<std::vector<int>>& pals, const std::vector<std::vector<int>>& lead, const std::vector<int>& kinds, u64 geo, bool wind, u64& key,const Lod60* shared=nullptr,bool reducedCape=false) {
    u64 like = ptr(geo + 8); u32 head[32]; if (!like || !rd(get<u64>(like + 0x18), head, 128) || !cosLayout(head)) return nullptr;
    bool squad=formation53::squad(c.look);
    key = squad?0x57125ff00211ab23ull:mark((u8*)c.look.data(), c.look.size()); for (auto* a : { &pals, &lead }) for (auto& p : *a) key = key * 0x100000001B3ull ^ (p.empty() ? 7 : mark((u8*)p.data(), p.size() * 4));
    if(shared){
        if(shared->size()!=pals.size() || lead.size()!=pals.size())return nullptr;
        for(auto& layer:*shared){
            key=key*0x100000001B3ull^(layer.size()+17);
            for(auto& a:layer)key=key*0x100000001B3ull^mark((u8*)a.data(),a.size()*sizeof(int));
        }
    }
    for (int k : kinds) key = key * 31 + k; bool cloth = wind && c.cloth; wind = wind && c.sways; key = key * 31 + wind + cloth * 2 + reducedCape * 4; auto f = g_wears.find(key); if (f != g_wears.end()) return f->second.empty() ? nullptr : &f->second;
    // Each suit, for each kind of clothes under it, needs some of these. Until 24 Dec there was room for 48: after seven or so suits none went on any more until the
    // game was started again. Now what counts is the memory: 2 GB of the graphics card's.
    if (g_cosBytes > (2048ull << 20) || g_wears.size() > 4000) { static bool told = false; if (!told) say("costume: no more room for other suits or clothes under them until the game is started again (%u MB)", (u32)(g_cosBytes >> 20)); told = true; return nullptr; }
    auto& o = g_wears[key];
    std::vector<Stand> st, sl; for (auto& p : pals) st.push_back(standIn(c, p)); for (auto& p : lead) sl.push_back(shared?compatible60(c,p,(*shared)[sl.size()]):standIn(c,p)); std::vector<std::array<CPiece, 8>> ps; float worst; cosShare(c, st, sl, kinds, ps, worst); std::vector<Wear> made(pals.size()); u32 tris = 0, used = 0;
    const bool anchor=((squad && !cloth) || reducedCape) && std::find(kinds.begin(),kinds.end(),K_CAPE)!=kinds.end() && anchorCape63(c,pals,ps);
    for (size_t h = 0; h < pals.size(); h++) { if (pals[h].empty()) continue; bool any = false; for (int s = 0; s < 8; s++) { if (ps[h][s].tri.empty()) continue; any = true; tris += (u32)ps[h][s].tri.size() / 3; std::vector<CGeo> gs; CMesh m; u32 sheet = s < 3 ? s : c.v[ps[h][s].from[0]].sheet; if (!cosGeos(c, ps[h][s], geo, sheet, gs, &m)) return nullptr;
            Stand reduced;
            if(anchor && cloth && s==3)reduced.pick.assign(c.b.size(),ps[h][s].pal[0][0]);
            if (cloth && gs.size() == 1 && (s >= 5 || s == 3)) if (auto l = looseOf(c, ps[h][s], reduced.pick.empty()?st[h]:reduced, (u32)pals[h].size(), geo, sheet, gs[0], s == 6 ? SKIRT : s == 7 ? MAIL : s == 5 ? CHAIN : c.v[ps[h][3].from[0]].kind == K_HOOD ? HOOD : CAPE)) { made[h].loose.push_back(l); continue; }
            if (s != 3 || gs.size() > 1) { made[h].still.insert(made[h].still.end(), gs.begin(), gs.end()); continue; }
            CGeo g = gs[0]; made[h].calm = g; if (!wind || g_banks.size() >= 6) continue; auto b = std::make_shared<Bank>(); bool hood = c.v[ps[h][3].from[0]].kind == K_HOOD; b->c = &c; b->m = m; b->like = like; b->vcl = ptr(g.vb + 0x40); b->md = g.md; b->sheet = sheet; b->levels = hood ? HOODLEVELS : LEVELS; b->lean = hood ? .030f : .32f; b->amp0 = hood ? .008f : .030f; b->amp1 = hood ? .020f : .062f; b->vb.assign(b->levels * PHASES, 0); made[h].bank = b; g_banks.push_back(b); } used += any; }
    if (cloth) for (int k = 0; k < CAPS; k++) { auto f = c.of.find(caps()[k].bone); if (f == c.of.end()) continue; int best = -1; float bc = 150; for (size_t h = 0; h < pals.size(); h++) { bool any = false; for (int s = 0; s < 8; s++) any |= !pals[h].empty() && !ps[h][s].tri.empty(); if (any && st[h].cost[f->second] < bc) bc = st[h].cost[f->second], best = (int)h; } if (best >= 0) made[best].caps.push_back({ (u8)k, st[best].pick[f->second] }); }
    say("costume %s: %u triangles on %u of %u parts, furthest stand-in bone %.0f", c.look.c_str(), tris, used, (u32)pals.size(), worst); o = made; g_worst[key] = worst; return &o;
}
// ---- Which of the ready-made shapes a frame shows. All passes of one frame must agree: they share the memory of the person's bones.
static std::atomic<u32> g_frameWind{ 0 }; static std::atomic_flag g_frameLock = ATOMIC_FLAG_INIT;
static struct { double phase = 0, speed = 0, at = 0, level = 0; std::atomic<u64> packed{ 0 }; } g_breeze;  // packed: phase (24 bits), turns a second (8.8), level now, level wanted (8 bits each), time (16 bits of 1/64 s)
static u64 g_testNow = 0; static double clockNow() { if (g_testNow) return g_testNow / 1000.; LARGE_INTEGER t, f; QueryPerformanceCounter(&t); QueryPerformanceFrequency(&f); return (double)t.QuadPart / (double)f.QuadPart; } static u64 nowMs() { return g_testNow ? g_testNow : GetTickCount64(); }
static u32 windNow() {  // phase in the low half, level times 16 in the high half
    u64 p = g_breeze.packed.load(std::memory_order_relaxed); u32 at = u32(p >> 48), t = u32((u16)((u32)(nowMs() >> 4) - at)) << 4; if (t > 3000) t = 3000; double ph = (p & 0xFFFF) / 65536. + t / 1000. * ((p >> 16 & 0xFFFF) / 4096.); int l = p >> 32 & 255, w = p >> 40 & 255, m = t / 5; l = l < w ? std::min(w, l + m) : std::max(w, l - m);
    return (u32)((ph - floor(ph)) * 65535) | (u32)l << 16;
}
static void breezeTick(double dt, double speed) {  // speed in meters a second
    u32 v = windNow(); double turns = .36 + .11 * std::min(speed, 7.); int want = (int)(std::min(1., speed / 6.5) * 255); g_breeze.packed.store((u64)(v & 0xFFFF) | (u64)(turns * 4096) << 16 | (u64)(v >> 16 & 255) << 32 | (u64)want << 40 | (u64)(u16)(nowMs() >> 4) << 48, std::memory_order_relaxed); (void)dt;
}
static void windFrame() { folkTick(); g_frameWind = windNow(); g_frameNo.fetch_add(1); }  // the game's turn, once a frame
// frame: the memory the person's bones lie in for this frame. The drawing follows the game's turn by at most one, and the memory is used again
// two frames later at the soonest: until then the shape stays, whichever of the drawing threads asks. (By the clock, as in 0.10, it could change within a frame.)
static u32 windOf(u64 frame) {
    static struct { u64 key; u32 no, wind; } t[8]; u32 no = g_frameNo.load(), r; while (g_frameLock.test_and_set(std::memory_order_acquire)) YieldProcessor();
    int at = 0; for (int i = 0; i < 8; i++) { if (t[i].key == frame) { at = i; break; } if (no - t[i].no > no - t[at].no) at = i; }
    if (t[at].key != frame || no - t[at].no >= 2) t[at] = { frame, no, g_frameWind.load() }; r = t[at].wind; g_frameLock.clear(std::memory_order_release); return r;
}
static u32 shapeOf(u32 v, u32 count) { u32 levels = count / PHASES, l = levels > 1 ? ((v >> 16) * (levels - 1) + 127) / 255 : 0; return std::min(levels - 1, l) * PHASES + (v & 0xFFFF) * PHASES / 65536; }
// ---- A part can be on the lead, and to be seen by every sign we know, and still not be drawn (24 Dec: forearms and cape were missing). So it is
// counted: a part that is hardly drawn while others are gives up what it carries, if another part has the bones for it.
struct Watch { u64 since = 0; std::vector<std::pair<u64, u64>> of; std::map<u64, u32> base; std::set<u32> idle; bool settled = false, final = false, far63=false; }; static std::map<u64, Watch> g_watch;  // by person
static void cosWatch(Watch& w, const Costume& c, const std::vector<std::pair<u64, u32>>& carry, const std::vector<std::pair<u64, u64>>& calms) {  // carry: entry and piece; calms: entry and our drawable
    u64 now = nowMs(); std::map<u64, u32> n; for (auto& [e, d] : calms) n[e] += ((Side*)(d + 0x180))->all.load(); if (!w.since || calms != w.of) { w.since = now; w.base = n; w.of = calms; return; } /* other meshes count from the beginning */ if (now - w.since < 2500) return;
    u32 most = 0; for (auto& [e, k] : n) most = std::max(most, k - w.base[e]); bool news = false;
    if (most >= 60 && !w.final) for (auto& [e, k] : n) if ((k - w.base[e]) * 12 < most) for (auto& [x, piece] : carry) if (x == e && w.idle.size() < 8 && w.idle.insert(piece).second) { news = true; say("costume %s: part %08x was drawn %u times while another was %u times: another one carries its pieces now", c.look.c_str(), piece, k - w.base[e], most); }
    w.since = news ? 0 : now; w.base = n; if (!news) w.settled = true;
}
// ---- For the log: which parts carry the suit, how they are drawn, and what the lead's materials are called
static void cosReport(const Costume& c, const std::vector<Part>& parts, const std::vector<u64>& hosts, const Live* live) {
    static std::set<u64> told; u64 k = 1; for (auto& p : parts) k = k * 31 + p.piece + p.flags * 77777ull + p.shown + (std::find(hosts.begin(), hosts.end(), p.entry) != hosts.end()) * 2; if (told.size() > 11 || !told.insert(k).second) return;
    for (auto& p : parts) { std::string t; u64 g = p.own ? p.own : ptr(p.d + 0x10); u32 n = std::min<u32>(get<u16>(g + 0x18), 4); for (u32 m = 0; m < n; m++) { u64 e = ptr(ptr(ptr(ptr(g + 0x10) + m * 8ull))), defs = ptr(e + 0x50); u32 q = get<u8>(e + 4); char b[24]; sprintf_s(b, " | %llx", e & 0xFFFFFFFF); t += b; for (u32 i = 0; i < q && i < 40; i++) if (!(get<u32>(defs + i * 16ull + 12) & 0xFF)) { sprintf_s(b, " %08x", get<u32>(defs + i * 16ull)); t += b; } if (t.size() > 500) break; }
        say("%s part %08x flags %04x%s%s, %u bones%s", c.look.c_str(), p.piece, p.flags, p.shown ? " shown" : " hidden", std::find(hosts.begin(), hosts.end(), p.entry) != hosts.end() ? " CARRIES" : "", get<u16>(modelOf(p.d) + 0x14), t.c_str()); } (void)live;
}
static void cosCount(double dt) {  // how often each carrying part was drawn, and how often its materials were gone: three times after it is put on
    static double t = 0; static int n = 0; if (g_sides.empty() || n >= 6 || (t += dt) < 15) return; t = 0; n++; std::string s; char b[48]; for (auto* x : g_sides) if (u32 k = x->times.exchange(0)) { sprintf_s(b, " %08x %u", x->piece, k); s += b; }
    if (!s.empty()) say("suit drawn in 15 seconds:%s; from the list of what is seen %u; hood %u; eyes %u; without the list %u; materials gone %u", s.c_str(), g_suit.exchange(0), g_hoodN.exchange(0), g_eyeN.exchange(0), g_wholeN.exchange(0), g_goneN.load()); else n--;
}
// ---- Real metal. The game's skin material knows no metal; that of glasses frames (24 Dec, Double Bar Aviators) does, reads the same points, bends with
// bones and takes the same three pictures (shine: red metal, green roughness). The game has all its kinds of material in memory from the start, so nobody
// has to wear glasses: we make three materials of that kind of our own. One that has no memory on the graphics card yet (+0x30 empty) is read anew at each drawing.
// (24 Dec: the list had been copied two places too far on. Bumps and shine stood at nought: chainmail and cloth looked painted.)
enum { N_FRESNEL = 3, N_SHINE = 4, N_BUMP = 19, N_DETAIL = 44 };  // where they stand: worked out from the tables in the game's own pieces, and the same as in clothes he wore
static const float METAL[56] = { .2f, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, .05f, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0, .15f, 0, 0, 0, .1f, 2, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 24, 24, -1, -1, 0, 0, 0, 0, 0, 0 };
static bool isKind(u64 p, u32 kind) {  // +57: the way of drawing with bones. The number alone also stands in other places
    if (!p || get<u32>(p + 0xD10) != kind || !ptr(p + 0xC68) || get<u8>(p + 57) == 0xFF) return false; u64 ef = ptr(p), size = ptr(ef + 0x18); if (!ef || !ptr(ef + 0x50) || get<u8>(ef) != 1 || picsOf(ef) != 7 || !size || get<u16>(size) > 0xF8) return false;
    u8 s[8]; memcpy(s, &p, 8); u64 fake = (u64)s; for (u32 name : { 0x0CD27763u, 0x7C0055B9u, 0xCDB6A6B5u, COLOR, BUMP, 0xC1C01CC4u }) { int q = texture(fake, name); if (q < 0 || q > 6) return false; } return true;
}
// Where that kind of material lies differs from start to start, and it may only be loaded a while after the player. So it is looked for on a thread of its own
// (reading only), nearest first, again and again until it is there. (Until 24 Dec: six looks in the first two seconds, then never again: no metal.)
struct Hunt { std::atomic<u64> near1{ 0 }, found{ 0 }; std::atomic<bool> runs{ false }; std::atomic<u32> looks{ 0 }; u32 kind = 0; }; static Hunt g_hunt; static u32 g_huntRest = 1500;
static u64 huntOnce(u64 at, u32 kind) {
    std::vector<std::array<u64, 3>> todo; for (u64 a = 0x10000; a < 0x7FFFFFFF0000ull;) { MEMORY_BASIC_INFORMATION m{}; if (!VirtualQuery((void*)a, &m, sizeof m) || !m.RegionSize) break; u64 b = (u64)m.BaseAddress, e = b + m.RegionSize;
        if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && (m.Protect & 0xFF) == PAGE_READWRITE && !(m.Protect & 0x700)) for (u64 x = b; x < e; x += 0x100000) { u64 far1 = x > at ? x - at : at - x; if (far1 < 0x80000000ull) todo.push_back({ far1, x, std::min<u64>(0x100000, e - x) }); } a = e; }
    std::sort(todo.begin(), todo.end()); std::vector<u32> d(0x40000); for (auto& t : todo) { SIZE_T got = 0;  // never past the end of a block: such a reading breaks off early, and what lay in the last part was missed (24 Dec, 2 of 16 tests)
        if (!ReadProcessMemory(GetCurrentProcess(), (void*)t[1], d.data(), t[2], &got) || got != t[2]) { got = 0; for (u64 o = 0; o < t[2]; o += 0x1000) { SIZE_T g = 0; if (!ReadProcessMemory(GetCurrentProcess(), (void*)(t[1] + o), (u8*)d.data() + o, 0x1000, &g) || g != 0x1000) break; got += g; } }
        for (size_t i = 0; i < got / 4; i++) if (d[i] == kind && isKind(t[1] + i * 4 - 0xD10, kind)) return t[1] + i * 4 - 0xD10; }
    return 0;
}
static DWORD WINAPI huntRun(void*) { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); while (!g_hunt.found) { u64 f = huntOnce(g_hunt.near1, g_hunt.kind); g_hunt.looks++; if (f) g_hunt.found = f; else Sleep(g_hunt.looks < 40 ? g_huntRest : g_huntRest * 10); } g_hunt.runs = false; return 0; }
static u64 kindNear(u64 skin, u32 kind, i32 away) {
    if (isKind(skin + away, kind)) return skin + away; if (u64 f = g_hunt.found) { if (isKind(f, kind)) return f; if (!g_hunt.runs) g_hunt.found = 0; }
    g_hunt.near1 = skin; if (!g_hunt.runs.exchange(true)) { g_hunt.kind = kind; g_hunt.looks = 0; HANDLE t = CreateThread(nullptr, 0, huntRun, nullptr, 0, nullptr); if (t) CloseHandle(t); else g_hunt.runs = false; } return 0;
}
static bool metal(Costume& c, u64 skin, u64 base) {  // skin: one of the lead's skin materials; base: what holds it
    if (!c.metal || c.tried > 5 || !g_matMake) return false; if (c.group && !isKind(ptr(c.shader[0]), c.metal)) c.group = 0; static const u32 COPY[3] = { 0x0CD27763, 0x7C0055B9, 0xCDB6A6B5 };  // the same for everybody
    if (!c.group) {
        if(!base || !skin)return false;
        u64 p = kindNear(ptr(skin), c.metal, c.away); if (!p) return false; say("costume %s: the metal lies %lld from the skin, found after %u looks", c.look.c_str(), (long long)(p - ptr(skin)), g_hunt.looks.load());
        u64 ef = ptr(p), size = ptr(ef + 0x18); if (get<u8>(ef) != 1 || !size || get<u16>(size) > 0xF8) { say("costume %s: the metal material is built differently than expected", c.look.c_str()); c.tried = 9; return false; }
        u64 made[4] = {}; for (int z = 0; z < c.sheets; z++) { u64& s = made[z];
            s = g_block.take(0x40); u64 n = g_block.take(0x100), v = g_block.take(0x80); if (!s || !n || !v) return false; memset((void*)s, 0, 0x40); memset((void*)v, 0, 0x80); memset((void*)n, 0, 0x100); *(u64*)n = n + 8; memcpy((void*)(n + 8), METAL, sizeof METAL); ((float*)(n + 8))[N_BUMP] = c.bump[z]; ((float*)(n + 8))[N_SHINE] = c.shine[z];
            *(u64*)s = p; *(u64*)(s + 8) = n; *(u64*)(s + 0x10) = v; *(u64*)(s + 0x38) = 0x7F0101200000ull;
            for (u32 name : COPY) { int to = texture(s, name), from = texture(skin, name); if (to < 0 || to > 6 || from < 0) { say("costume %s: the metal material has other pictures than expected", c.look.c_str()); c.tried = 9; return false; } u64 e = get<u64>(get<u64>(skin + 0x10) + from * 8ull); if (e & OURS) keepPic(e & ~OURS); ((u64*)v)[to] = e; }
        }
        u64 g = dup(base, 0x40), a = g_block.take(32); if (!g || !a) return false; for (int i = 0; i < c.sheets; i++) ((u64*)a)[i] = c.shader[i] = made[i]; *(u64*)(g + 0x10) = a; *(u16*)(g + 0x18) = *(u16*)(g + 0x1A) = (u16)c.sheets; c.group = g;
    }
    bool all = true; for (int i = 0; i < c.sheets; i++) { u64 s = c.shader[i], v = *(u64*)(s + 0x10); auto on = [&](u32 name, u64 key) { int q = texture(s, name); u64 e = F.find(key); if (q < 0) return true; if (q > 6 || !e) return false; if (((u64*)v)[q] != (OURS | e)) { keepPic(e); *(volatile u64*)(v + q * 8ull) = OURS | e; if (*(u64*)(s + 0x30)) g_matPicture(s, q); } return true; };
        all &= on(COLOR, c.sheet[i][0]) && on(BUMP, c.sheet[i][1]) && on(0xC1C01CC4, c.sheet[i][2]); for (auto& p : c.plain) on(p.first, p.second); for (int q = 0; q < 7; q++) all &= ((u64*)v)[q] != 0; }
    // finished: only now into the graphics card's memory, and never worn without it
    if (all) for (u64 s : c.shader) { if (!s) continue; if (!*(u64*)(s + 0x30)) g_matMake(s); u64 t = *(u64*)(s + 0x30); if (!t || !get<u64>(t) || (get<u8>(ptr(s) + 0xCFD) && !get<u64>(t + 16))) { say("costume %s: the metal material got no graphics memory", c.look.c_str()); c.tried = 9; return false; } }
    static std::set<std::string> told; if (all && told.insert(c.look).second) say("costume %s: wears the game's own metal material", c.look.c_str()); return all;
}
// ---- One person, every fifth of a second
static const u32 SHINE = 0xC1C01CC4; struct Group { u64 g = 0; const Live* live = nullptr; }; static std::map<std::array<u64, 4>, Group> g_cosGroups;
// Pin one compatible skin vertex declaration. Never borrow the donor's pose, actor or private material.
struct Layout63 {
 u64 d=0,model=0,geo=0,vb=0,layout=0;
 bool valid()const{
    u32 h[32];
    return d && model && geo && vb && layout && modelOf(d)==model && ptr(ptr(model+8))==geo &&
           ptr(geo+8)==vb && get<u64>(vb+0x18)==layout && rd(layout,h,128) && cosLayout(h);
 }
} donor63;
static void cosForget() { donor63={}; g_madeShader.clear(); g_madeGroup.clear(); g_cosGroups.clear(); for (auto& c : g_costumes) { c.group = 0; c.said = 0; for (auto& s : c.shader) s = 0; } }  // before a load: materials of ours name pictures that go; new ones are made after it
static bool squadMetal58(const Costume& c,bool lead){
    return !lead && c.metal && formation53::squad(c.look);
}
static bool renderable59(const std::vector<Row>& rows,size_t first){
    for(size_t i=first;i<rows.size();i++)if(rows[i].pick && rows[i].material && !rows[i].nano.helmet)return true;
    return false;
}
static bool enough58(bool squadMetal,size_t templates){
    return templates>=(squadMetal?1u:3u);
}
static bool reduced63(float distance2,bool reduced){
    // Avoid switching back and forth when hovering near the cutoff.
    const float range=float(capeRange65.load(std::memory_order_relaxed))-(reduced?4.f:0.f);
    return !(distance2>=0 && distance2<range*range);
}
static bool cosDress(Wearer& w, u64 ped, size_t start) {  // start: where this person's rows begin
    Costume* c = costumeOf(w.look); if (!c) return false;
    const bool hero=w.lead && formation53::own(c->look);
    const bool squadMetal=squadMetal58(*c,w.lead);
    const bool independent=(hero||squadMetal) && c->metal; g_at = "a costume"; auto no = [&](const char* why) { if (c->said != 1) { c->said = 1; say("costume %s: waits, %s", c->look.c_str(), why); } return false; };
    int all = 1; for (int i = 0; i < c->sheets; i++) for (u64 k : c->sheet[i]) all = std::min(all, k ? readyKey(k) : -1); for (auto& p : c->plain) all = std::min(all, readyKey(p.second)); if (all < 1) return all < 0 ? no("its pictures are not there") : false;
    u64 dh = ptr(ped + DRAW), before = 0, who = placeFor(dh), mine = who * 0x9E3779B97F4A7C15ull; if (who && c->cloth) folkHere(g_folk[who], ped, dh); int put1 = 0; if (!mine) return no("too many people in suits at once"); static std::vector<u32> held; u32 module = get<u32>(V.dwd + 8);
    for (u64 o : { 0x158, 0x150 }) {
        u64 r = ptr(dh + o), en = ptr(r + RD_ENTRY), rec = ptr(r + RD_REC); u32 n = get<u32>(r + RD_COUNT); if (!r || r == before || !en || !rec || !n || n > 64) continue; before = r; const Order& order = orderOf(r);
        std::vector<Part> ps[3]; std::vector<u64> shaders; Live now3{}; Part likeP; u64 like = 0, geo = 0, base = 0, effect = 0;
        for (u32 i = 0; i < n; i++) for (int k = 0; k < 3; k++) { Part p; p.entry = en + i * (u64)ENTRY; p.d = ptr(p.entry + SLOT[k]); p.own = ptr(p.entry + SLOT[k] + 8); p.piece = get<u32>(rec + i * (u64)REC + 16); p.slot = get<u32>(rec + i * (u64)REC + RECOBJ[k]) & 0x3FFFFF; if (!p.d) continue;
            p.shown = (get<u8>(p.entry + 0x4B) & 1) && !(get<u32>(r + 0x38C + (i >> 5) * 4) >> (i & 31) & 1); { u64 f = ptr(r + 0x10); p.flags = f ? get<u16>(f + i * 16ull + 10) : 0; u32 far1 = p.flags >> 9 & 7; p.always = !(p.flags & 0x43) && (!far1 || far1 == 7); } ps[k].push_back(p); }
        for (int k = 0; k < 3; k++) for (u32 want : c->skin) for (auto& p : ps[k]) if (p.piece == want && p.own && p.own != ptr(p.d + 0x10) && get<u16>(p.own + 0x18) == 1) {
            u64 s = ptr(ptr(p.own + 0x10)), e = ptr(ptr(s)); if (!s || !e || texture(s, COLOR) < 0 || texture(s, BUMP) < 0 || texture(s, SHINE) < 0 || std::find(shaders.begin(), shaders.end(), s) != shaders.end()) continue;
            // Require the complete texture layout, a private
            // group and an actual skinned geometry with a valid vertex declaration.
            if(independent && (texture(s,0x0CD27763)<0 || texture(s,0x7C0055B9)<0 || texture(s,0xCDB6A6B5)<0))continue;
            if (!geo) { u64 g = ptr(ptr(modelOf(p.d) + 8)); u32 h[32]; if (rd(get<u64>(ptr(g + 8) + 0x18), h, 128) && cosLayout(h)) like = p.d, geo = g, base = p.own, likeP = p; }
            if (!effect) effect = e; if (e == effect && shaders.size() < 3) { size_t q = shaders.size(); now3.at[q] = p.entry + SLOT[k] + 8; now3.own[q] = p.own; now3.shader[q] = s; now3.program[q] = ptr(s); shaders.push_back(s); } }
        // First sight may already be distant. Source the template from Jason's
        // current list for this call only. It is never used as an NPC's skeleton.
        if(squadMetal && !geo && (!c->group || !isKind(ptr(c->shader[0]),c->metal)) && ptr(V.player) && ptr(V.player)!=ped){
            const u64 player=ptr(ptr(V.player)+DRAW);
            for(u64 offset:{0x158,0x150}){
                const u64 list=ptr(player+offset),entries=ptr(list+RD_ENTRY),records=ptr(list+RD_REC);
                const u32 count=get<u32>(list+RD_COUNT);
                if(!list || !entries || !records || count>64)continue;
                for(u32 i=0;i<count && !geo;i++){
                    u64 rec1=records+i*(u64)REC;
                    if(!in(c->skin,get<u32>(rec1+16)))continue;
                    for(int k=0;k<3 && !geo;k++){
                        const u64 addr=entries+i*(u64)ENTRY+SLOT[k],d=ptr(addr),group=ptr(addr+8);
                        if(!d || !group || group==ptr(d+0x10) || get<u16>(group+0x18)!=1)continue;
                        u64 sh=ptr(ptr(group+0x10)),g=ptr(ptr(modelOf(d)+8));u32 hdr[32];
                        if(!sh || !g || !ptr(ptr(sh)) || texture(sh,COLOR)<0 || texture(sh,BUMP)<0 || texture(sh,SHINE)<0 ||
                           texture(sh,0x0CD27763)<0 || texture(sh,0x7C0055B9)<0 || texture(sh,0xCDB6A6B5)<0 ||
                           !rd(get<u64>(ptr(g+8)+0x18),hdr,128) || !cosLayout(hdr))continue;
                        likeP.slot=get<u32>(rec1+RECOBJ[k])&0x3FFFFF;
                        if(!likeP.slot || likeP.slot==0x3FFFFF)continue;
                        like=d;geo=g;base=group;shaders={sh};
                    }
                }
            }
        }
        // Distant/mirror lists can drop all private skin slots. A validated
        // metal group already owns the textures. Borrow only the current
        // geometry layout, never a drawable from an earlier view.
        bool reuse=independent && c->group && isKind(ptr(c->shader[0]),c->metal);
        if(!geo && reuse)for(auto& lod:ps)for(auto& part:lod){
            if(geo || !part.shown || paletteOf(*c,part.d).empty())continue;
            auto g=ptr(ptr(modelOf(part.d)+8));u32 h[32];
            if(g && rd(get<u64>(ptr(g+8)+0x18),h,128) && cosLayout(h))like=part.d,geo=g,likeP=part;
        }
        // At distance all skin slots can be absent. The existing metal group owns its textures.
        if(!geo && reuse && donor63.valid()){
            geo=donor63.geo;like=donor63.d;
            static std::set<std::string> seen;
            if(seen.insert(c->look).second)say("Aegis V6.6.1: %s reduced LOD using pinned skin layout",c->look.c_str());
        }
        if (!geo) { no("none of the lead's own skin pieces is loaded"); continue; } // A distant Jason often streams one or two skin shaders. The metal group
        // uses only the first as a template and validates its own program via lives0.
        if (!reuse && !enough58(independent,shaders.size())) { no("too few skin materials of the lead's own"); continue; }
        // Avoid poisoning the metal cache if the first frame is a reduced LOD.
        if(squadMetal && !c->group && (texture(shaders[0],0x0CD27763)<0 || texture(shaders[0],0x7C0055B9)<0 || texture(shaders[0],0xCDB6A6B5)<0)){
            no("waiting for a complete metal template");continue;
        }
        u64 mats = 0; Live want = now3; if (c->metal) { if (!metal(*c,shaders.empty()?0:shaders[0],base)) { no("the game's metal is not loaded yet"); continue; } want = Live{}; want.free = 1; want.program[0] = ptr(c->shader[0]); mats = c->group; }
        else { std::vector<u64> s3; for (int i = 0; i < c->sheets; i++) { Pics x = { { COLOR, c->sheet[i][0] }, { BUMP, c->sheet[i][1] }, { SHINE, c->sheet[i][2] } }; for (auto& p : c->plain) x.push_back(p); u64 s = ownShader(shaders[i % 3], x); if (s) s3.push_back(s); } if ((int)s3.size() < c->sheets) { no(g_ownWhy); continue; } mats = ownGroup(base, s3); if (!mats) continue; }
        want.material = mats; const std::array<u64,4> groupKey=independent?std::array<u64,4>{mats,0,0,mine}:std::array<u64,4>{shaders[0],shaders[1],shaders[2],base^mine};
        Group& gr = g_cosGroups[groupKey]; if (!gr.live || memcmp(gr.live, &want, sizeof want)) { u64 l = g_block.take(sizeof want); if (!l) continue; memcpy((void*)l, &want, sizeof want); gr.live = (const Live*)l; } const Live* live = gr.live; if (!lives0(live)) { no("its materials are being made"); continue; }
        if(independent && shaders.size()<3){
            static bool noted[3]{};
            if(!noted[shaders.size()]){noted[shaders.size()]=true;say("Aegis V6.6.1: metal ready with %d skin template(s)",int(shaders.size()));}
        }
        auto keepIt = [&](const Part& p) { if (p.slot && p.slot != 0x3FFFFF && std::find(held.begin(), held.end(), p.slot) == held.end() && held.size() < 512) { F.hold(module, p.slot, 2); held.push_back(p.slot); } };
        keepIt(likeP);
        if(independent && likeP.slot && likeP.slot!=0x3FFFFF && !donor63.valid() &&
           std::find(held.begin(),held.end(),likeP.slot)!=held.end()){
            u64 vb=ptr(geo+8);
            donor63={like,modelOf(like),geo,vb,get<u64>(vb+0x18)};
        }
        std::vector<Row> rows; bool whole = true; std::vector<u64> hosts; std::vector<std::vector<int>> lead; std::set<u64> hoods;  // hosts: the same entries carry the suit at every distance
        auto body1 = [&](int k) { std::vector<Part> o; for (int q = k; q < 3; q++) for (auto& p : ps[q]) if (std::none_of(o.begin(), o.end(), [&](Part& x) { return x.entry == p.entry; })) o.push_back(p); std::vector<Part> b; for (auto& p : o) if (p.shown && !in(c->carry, p.piece) && !in(c->keep, p.piece)) { p.pal = paletteOf(*c, p.d); if (!p.pal.empty()) b.push_back(p); }
            // Visibility flags may lag one streaming update. Use only the local skeleton.
            if(b.empty() && squadMetal)for(auto& p:o)if(!in(c->carry,p.piece) && !in(c->keep,p.piece)){
                p.pal=paletteOf(*c,p.d);if(!p.pal.empty())b.push_back(p);
            }
            return b; };
        std::vector<Part> bodies[3] = { body1(0), body1(1), body1(2) }; auto has = [](const std::vector<Part>& v, u64 e) { return std::any_of(v.begin(), v.end(), [&](const Part& x) { return x.entry == e; }); };
        Watch& watch = g_watch[dh]; if (g_watch.size() > 64) { g_watch.clear(); continue; } std::vector<std::pair<u64, u32>> carry2; std::vector<std::pair<u64, u64>> calms;
        if(squadMetal){
            // Do not permanently exclude the last usable host after a camera or LOD change.
            if(!watch.idle.empty() && std::none_of(bodies[0].begin(),bodies[0].end(),[&](const Part& p){return !watch.idle.count(p.piece);}))
                watch.idle.clear();
            V3 a{},b{};u64 player=ptr(V.player);
            if(w.rival)watch.far63=false;
            else if(player && rd(player+0x170,&a,12) && rd(ped+0x170,&b,12)){
                V3 v=a-b;watch.far63=reduced63(v.x*v.x+v.y*v.y+v.z*v.z,watch.far63);
            }else watch.far63=true;
        }
        for (int strict = 2; strict >= 0 && hosts.empty(); strict--) for (auto& p : bodies[0]) if (!watch.idle.count(p.piece) && (!strict || (has(bodies[1], p.entry) && has(bodies[2], p.entry))) && (strict < 2 || p.always)) hosts.push_back(p.entry), lead.push_back(p.pal);  // best those the game draws in every pass and at every distance
        // Only reuse a partition on levels that actually reference the same
        // drawable. For disjoint levels, choose among the local palettes.
        bool coupled=false;
        Lod60 alternatives(hosts.size());
        if(independent)for(size_t i=0;i<hosts.size();i++){
            std::vector<u64> seen;
            for(auto& lod:bodies)for(auto& p:lod)if(p.entry==hosts[i]){
                if(std::find(seen.begin(),seen.end(),p.d)!=seen.end())coupled=true;
                seen.push_back(p.d);
                if(p.pal!=lead[i] && std::find(alternatives[i].begin(),alternatives[i].end(),p.pal)==alternatives[i].end())
                    alternatives[i].push_back(p.pal);
            }
        }
        cosReport(*c, ps[0], hosts, live);
        bool furnished[3]{};
        for (int k = 0; k < 3; k++) {  // near, middle, far: each distance has a whole suit of its own. A part without a version for one is drawn with the next
            std::vector<Part> now, body; Part head, carry; for (int q = k; q < 3; q++) for (auto& p : ps[q]) if (std::none_of(now.begin(), now.end(), [&](Part& x) { return x.entry == p.entry; })) now.push_back(p);
            for (auto& p : now) { if (!p.shown) continue; if (in(c->carry, p.piece)) { if (!c->onHead) carry = p; continue; } if (!c->keep.empty() && p.piece == c->keep[0]) { head = p; continue; } }
            body = bodies[k];
            if (body.empty() || (!head.d && !squadMetal && !(hero && k>0))) { if (!k && !squadMetal) whole = false; continue; } u64 key; std::vector<std::vector<int>> pals; { std::vector<Part> b; for (u64 e : hosts) { auto f = std::find_if(body.begin(), body.end(), [&](Part& x) { return x.entry == e; }); b.push_back(f == body.end() ? Part{} : *f); pals.push_back(b.back().pal); } body = b; }
            // A mirror or distant view may only submit a subset of the usual
            // carriers. Do not partition triangles over absent parts.
            const bool local=independent && (body.empty() || std::any_of(body.begin(),body.end(),[](auto& a){return !a.d;}));
            if(local){
                body=bodies[k];pals.clear();
                for(const auto& a:body)pals.push_back(a.pal);
            }
            const size_t begin=rows.size();
            const bool locked=independent && coupled && !local;
            // A reduced NPC list can lack a separate head. Include the helmet on an available body palette.
            const bool integrated=independent && (!head.d || paletteOf(*c,head.d).empty());
            const std::vector<int> kinds=integrated?std::vector<int>{K_BODY,K_CAPE,K_NECK,K_MASK}:std::vector<int>{K_BODY,K_CAPE};
            const bool nearRig=k<2 && std::any_of(body.begin(),body.end(),[&](const Part& p){
                return p.pal.size()>=60 && std::any_of(ps[0].begin(),ps[0].end(),[&](const Part& x){return p.d==x.d && p.entry==x.entry;});
            });
            const bool motion=capeMotion66(w.rival,hero,squadMetal,watch.settled,nearRig,watch.far63,k);
            auto* ws = cosWears(*c, pals, (local || (independent && !locked))?pals:lead, kinds, geo, motion, key,locked?&alternatives:nullptr,motion && (hero || w.rival) && !nearRig);
            // Missing cloth resources must not drop the entire actor's other detail levels.
            if(!ws && squadMetal && motion)ws=cosWears(*c,pals,pals,kinds,geo,false,key,locked?&alternatives:nullptr);
            if(!ws){if(squadMetal)continue;whole=false;break;}
            if(independent){
                static std::set<std::pair<u64,int>> noted;
                if(noted.size()<96 && noted.emplace(key,k).second)
                    say("Aegis V6.6.1: %s LOD=%d hosts=%d shared=%d worst=%.2f rival=%d cloth=%d",c->look.c_str(),k,int(pals.size()),int(locked),g_worst[key],int(w.rival),int(std::any_of(ws->begin(),ws->end(),[](const Wear& item){return !item.loose.empty();})));
            }
            if (!k && !watch.idle.empty() && !watch.final && g_worst[key] > 60) { watch.idle.clear(); watch.final = true; watch.since = 0; say("costume %s: no other part has the bones, it stays where it was", c->look.c_str()); whole = false; break; }
            for (size_t i = 0; i < body.size(); i++) { if (!body[i].d) continue; const Wear& x = (*ws)[i]; Row q{}; q.entry = body[i].entry; q.was = body[i].d; q.person = dh; q.live=live; q.hide = true; if (!x.still.empty() || x.calm.vb || !x.loose.empty()) { const Clones& cl = cosClones(body[i].d, body[i].piece, like, geo, (u32)body[i].pal.size(), x, mats, key ^ mine, who, &order); if (!cl.calm) { whole = false; break; } q.ours = q.pick = cl.calm; q.live = live; q.material = mats; carry2.push_back({ body[i].entry, body[i].piece }); if (std::none_of(calms.begin(), calms.end(), [&](auto& x) { return x.second == cl.calm; })) calms.push_back({ body[i].entry, cl.calm }); q.plain = true; keepIt(body[i]); } rows.push_back(q); }
            if(squadMetal && !whole){rows.resize(begin);whole=true;continue;}
            if(independent && !renderable59(rows,begin)){
                rows.resize(begin);
                if(!k && !squadMetal){whole=false;break;}
                continue;
            }
            furnished[k]=true;
            auto one = [&](const Part& p, std::vector<int> kinds, bool wind) -> const Clones* { auto pal = paletteOf(*c, p.d); if (pal.empty()) return nullptr; u64 k2; auto* x = cosWears(*c, { pal }, { pal }, kinds, geo, wind, k2); if (!x) return nullptr; const Clones& cl = cosClones(p.d, p.piece, like, geo, (u32)pal.size(), (*x)[0], mats, k2 ^ mine, who, &order); return cl.calm ? &cl : nullptr; };
            if(independent){
                if(!head.d || integrated)continue;
                auto* helm=one(head,{K_MASK,K_HOOD,K_NECK},false);
                if(!helm){
                    if(squadMetal){rows.resize(begin);furnished[k]=false;continue;}
                    whole=false;break;
                }
                Row q{};q.entry=head.entry;q.was=head.d;q.person=dh;q.ours=q.pick=helm->calm;
                q.live=live;q.material=mats;q.plain=true;q.nano.helmet=true;rows.push_back(q);keepIt(head);
                continue;
            }
            const Clones* hood = k < 2 || hoods.count(head.d) ? one(head, { K_HOOD, K_NECK }, true) : nullptr; const Clones *mask = carry.d ? one(carry, { K_MASK }, false) : nullptr, *full = carry.d ? one(carry, { K_MASK, K_HOOD, K_NECK }, false) : nullptr;
            if (!full) { hood = one(head, { K_MASK, K_HOOD, K_NECK }, k < 2); if (!hood) { whole = false; break; } }
            if (full) { Row q{}; q.entry = carry.entry; q.was = carry.d; q.person = dh; q.pick = q.ours = hood && mask ? mask->calm : full->calm; q.live = live; q.material = mats; q.plain = true; rows.push_back(q); keepIt(carry); }
            if (hood) { auto f = std::find_if(g_rows.begin() + start, g_rows.end(), [&](Row& x) { return x.entry == head.entry && x.was == head.d; }); Row q{}; if (f != g_rows.end()) q = *f, f->extra = 0; else q.entry = head.entry, q.was = q.ours = head.d, q.person = dh; u64 hd = hooded(q.ours, dh, head.piece, hood->calm, live); if (!hd) { whole = false; break; } hoods.insert(head.d); q.ours = hd; q.extra = hood->calm; q.live = live; q.material = mats; rows.push_back(q); keepIt(head); }
        }
        if(squadMetal && !renderable59(rows,0))whole=false;
        if (!whole) { no("nothing on the lead can carry it yet"); continue; }  // then the lead stays dressed as they are: never half a suit, never less
        for (int k = 0; k < 3; k++) for (auto& p : ps[k]) if ((!independent || furnished[k]) && (independent || !in(c->keep, p.piece)) && std::none_of(rows.begin(), rows.end(), [&](Row& x) { return x.entry == p.entry && x.was == p.d; })) { Row q{}; q.entry = p.entry; q.was = p.d; q.person = dh; q.hide = true; q.live=live; rows.push_back(q); }
        for (int k = 0; k < 3; k++) for (auto& p : ps[k]) for (auto& x : g_paint) if (x.look == c->look && x.color && !x.bump && in(c->keep, p.piece) && readyKey(x.color) == 1) {  // the eyes: a material of ours, whatever the lead's says
            char t[24]; sprintf_s(t, "piece:%08x", p.piece); if (x.kind != t || std::any_of(rows.begin(), rows.end(), [&](Row& r) { return r.entry == p.entry && r.was == p.d; })) continue; u64 from = p.own ? p.own : ptr(p.d + 0x10), m = ownMaterial(from, x.color); static std::set<u64> told; if (told.size() < 12 && told.insert(from + !m).second) say("%s: %s %s%s", c->look.c_str(), t, m ? "has a material of ours" : "keeps the lead's material: ", m ? "" : g_ownWhy); if (!m) continue;
            const Live* el = nullptr; if (p.own) { static std::map<std::array<u64, 4>, const Live*> lv; Live n1{}; for (int i = 0; i < 3; i++) n1.at[i] = p.entry + SLOT[k] + 8, n1.own[i] = p.own, n1.shader[i] = ptr(ptr(p.own + 0x10)), n1.program[i] = ptr(n1.shader[i]); n1.material = m; if (lv.size() > 2000) lv.clear(); const Live*& f = lv[{ n1.at[0], p.own, n1.shader[0], m }]; if (!f || memcmp(f, &n1, sizeof n1)) { u64 l = g_block.take(sizeof n1); if (!l) continue; memcpy((void*)l, &n1, sizeof n1); f = (const Live*)l; } el = f; }
            Row q{}; q.entry = p.entry; q.was = q.ours = p.d; q.person = dh; q.eye = m; q.live = el; { static std::map<u64, u64> eyes; if (eyes.size() > 500) eyes.clear(); u64& cp = eyes[p.d]; if (!cp || get<u64>(cp + 0x50) != get<u64>(p.d + 0x50)) cp = dup(p.d, 0x180); if (cp) *(u64*)(cp + 0x10) = get<u64>(p.d + 0x10); q.pick = cp; } rows.push_back(q); keepIt(p); }
        for (size_t i = 0; i < rows.size(); i++) for (size_t j = rows.size() - 1; j > i; j--) if (rows[j].entry == rows[i].entry && rows[j].was == rows[i].was) rows.erase(rows.begin() + j);  // one mesh for two distances: as it is close by
        if(independent){
            static std::set<std::pair<std::string,int>> seenViews;
            int flags=int(furnished[0])+2*int(furnished[1])+4*int(furnished[2])+8*int(ped!=ptr(V.player));
            if(seenViews.insert({c->look,flags}).second)
                say("Aegis V6.6.1: %s %s LOD near=%d medium=%d far=%d",c->look.c_str(),flags&8?"copy":"player",int(furnished[0]),int(furnished[1]),int(furnished[2]));
        }
        if(independent){
            const u64 fi=ptr(r+RD_FIRST);
            for(auto& row:rows){
                u64 index=(row.entry-en)/ENTRY;
                if(index>=n || row.entry!=en+index*ENTRY)return false;
                row.wearer=ped;row.list=r;row.index=(u32)index;
                row.piece=get<u32>(rec+index*REC+16);
                if(!fi)continue;
                const u64 first=fi+index*FIRST;
                for(int k=0;k<3;k++)if(ptr(first+SLOT[k])==row.was){row.first=first;break;}
            }
        }
        if(w.lead && ped==ptr(V.player) && formation53::own(c->look)){
            bool pending=formation53::request.load()>=0;
            for(auto& q:rows){
                const Part* src=nullptr;
                for(auto& lod:ps)for(auto& p:lod)if(p.entry==q.entry && p.d==q.was)src=&p;
                if(!src)continue;
                q.nano.cover=formation53::cover(*c,*src,q.extra!=0 || q.nano.helmet);
                u64 calm=q.extra?q.extra:q.plain?q.pick:0;
                if(calm && pending){
                    q.nano.frames=formation53::compile(calm,*src,live,like,geo,q.nano.cover);
                    if(!q.nano.frames)return no("could not prepare Aegis formation");
                }
            }
        }
        for (auto& q : rows) { auto f = std::find_if(g_rows.begin() + start, g_rows.end(), [&](Row& x) { return x.entry == q.entry && x.was == q.was; }); if (f != g_rows.end()) *f = q; else g_rows.push_back(q); }
        for (int k = 0; k < 3; k++) for (auto& p : ps[k]) { char t[24]; sprintf_s(t, "piece:%08x", p.piece); paint(w, p.entry + SLOT[k], t); }
        put1++; c->said = 2; cosWatch(watch, *c, carry2, calms);
    }
    return put1 > 0;
}
