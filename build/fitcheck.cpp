#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdio>
#include <string>
#include <list>
#include <fstream>
#include <map>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
#include <string_view>
#include <set>
using u8=uint8_t;using u16=uint16_t;using u32=uint32_t;using u64=uint64_t;using i32=int;

static std::wstring g_dir=L"native/plugins/companion-parts/characters/aegis/";
static bool readStyle(const std::vector<std::string>&){return false;}
struct Pic { std::string file; std::vector<u64> keys; int state = 0, looks = 0; bool mounted = false; };  // 1 loaded, 0 not yet, -1 not possible
struct Cloth { u32 kit = 0, print = 0; std::string name; u64 color = 0, bump = 0, shine = 0; int said = 0; };
struct Range { u32 at, n, from; };  // n bytes of ours (at "from" in data) go to "at" in the mesh
// points: a whole mesh of our own, for one exact original. shape: only our own points and directions, laid over the mesh the game has
// loaded. It knows its mesh by its layout and picture coordinates (size, head, uv), not by its shape, so a face changed with sliders fits too.
struct Points { std::string look, kind; u64 was = 0; std::vector<u8> data; u32 size = 0, need = 0, uvAt = 0, uvN = 0; u64 head = 0, uv = 0; std::vector<Range> over; bool shape() const { return size != 0; } };
struct Character { std::string look, name, whose; };  // whose: jason, lucia or anyone; companion: not offered to the leads (heads of list.txt without a "for" line)
static std::vector<Character> g_characters;
struct Paint { std::string look, kind; u64 color = 0, bump = 0, like = 0; };  // like: not a kind of part, but every part of the person that shows this picture (the body)
static bool readCostume(const std::vector<std::string>& w, const std::string& base); static bool readStyle(const std::vector<std::string>& w); static void hairChosen(); static bool pickedByPlayer(const std::string& look, u32 piece);  // hair.h
struct Hide { std::string look; u32 piece; bool lead = false; }; static std::vector<Hide> g_hides;  // a piece of strand hair (brows, lashes) that is not drawn while the look is on
static std::vector<Pic> g_pics; static std::vector<Cloth> g_cloth; static std::vector<Points> g_points; static std::vector<Paint> g_paint;
static u32 joaat(const char* s) { u32 h = 0; for (; *s; s++) { h += (u8)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static u64 mark(const u8* p, size_t n) { u64 h = 0xCBF29CE484222325ull; while (n--) h = (h ^ *p++) * 0x100000001B3ull; return h; }
static bool file(const std::string& name, std::vector<u8>& d) {
    if (name.empty() || name.find("..") != std::string::npos || name.find(':') != std::string::npos) return false;
    FILE* h = nullptr; d.clear(); if (_wfopen_s(&h, (g_dir + std::wstring(name.begin(), name.end())).c_str(), L"rb") || !h) return false;
    fseek(h, 0, SEEK_END); long n = ftell(h); rewind(h); if (n > 0 && n < (64 << 20)) { d.resize(n); if (fread(d.data(), 1, n, h) != (size_t)n) d.clear(); }
    fclose(h); return !d.empty();
}
static std::string label(std::string_view t) {  // a name fit to be sent and shown: plain letters, at most 40
    std::string o; for (char c : t) if (c >= ' ' && c < 127 && !strchr("\"\\|;", c) && o.size() < 40) o += c;
    while (!o.empty() && o.back() == ' ') o.pop_back(); return o;
}
static bool plain(const std::string& s) { return !s.empty() && s.size() <= 40 && s != "off" && std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }); }
static Character& character(const std::string& look, bool companion = false) {
    for (auto& c : g_characters) if (c.look == look) return c;
    Character c{ look, look, companion ? "companion" : "anyone" }; bool up = true; for (char& x : c.name) { if (x == '_') x = ' ', up = true; else { if (up && x >= 'a' && x <= 'z') x -= 32; up = false; } }
    g_characters.push_back(c); return g_characters.back();
}
// A shape file: "MCS1", mesh size, where its picture coordinates are, how long, how many ranges; the marks of its head and of the
// coordinates; the ranges (place, length); then the bytes of all ranges. Everything is checked: it may come from a stranger.
static bool shapeFile(Points& p) {
    const auto& d = p.data; auto u = [&](size_t a) { u32 v; memcpy(&v, &d[a], 4); return v; }; if (d.size() < 36 || memcmp(d.data(), "MCS1", 4)) return false;
    u32 size = u(4), uvAt = u(8), uvN = u(12), n = u(16); if (size < 0x100 || size > (8u << 20) || (size & 3) || uvAt < 0x80 || !uvN || uvN > size || uvAt > size - uvN || !n || n > 64 || d.size() < 36 + n * 8ull) return false;
    size_t from = 36 + n * 8ull; u32 end = 0; std::vector<Range> o;
    for (u32 i = 0; i < n; i++) { u32 at = u(36 + i * 8), len = u(40 + i * 8); if (at < 0x60 || at < end || !len || len > size || at > size - len || from + len > d.size() || (at < uvAt + uvN && uvAt < at + len)) return false; o.push_back({ at, len, (u32)from }); from += len; end = at + len; }
    if (from != d.size()) return false;
    memcpy(&p.head, &d[20], 8); memcpy(&p.uv, &d[28], 8); p.size = size; p.need = std::max(end, uvAt + uvN); p.uvAt = uvAt; p.uvN = uvN; p.over = o; return true;  // need: what the mesh must have at least; size may be a little more than the game's own
}
// The skin of Lucia's head, near, middle and far. A head of list.txt that was made from it is offered to her too, with its own painted brows.
static const u64 LUCIAS[3] = { 0x2F9CF27BC61B6DA9, 0x864A25C2A3536F19, 0x8E47F64C377BAD80 };
// One list. base: the character's own folder, with a slash at the end, or nothing for list.txt.
static bool readFile(const std::string& name, const std::string& base, std::string& why) {
    std::vector<u8> d; if (!file(name, d)) return false;
    std::string s(d.begin(), d.end()), l; if (!s.compare(0, 3, "\xEF\xBB\xBF")) s.erase(0, 3); s += '\n'; int line = 0;
    for (char c : s) {
        if (c != '\n') { if (c != '\r') l += c; continue; }
        line++; std::vector<std::string> w; std::string q, whole = l; l += ' ';
        for (char x : l) if (x == ' ' || x == '\t') { if (!q.empty()) w.push_back(q); q.clear(); } else q += x;
        l.clear(); if (w.empty() || w[0][0] == '#') continue;
        auto hex = [&](size_t i) { return i < w.size() ? strtoull(w[i].c_str(), nullptr, 16) : 0ull; }; bool ok = false;
        if (w.size() > 1 && w[0] != "pictures" && w[0] != "clothes" && !plain(w[1])) w[0].clear();
        if (w[0] == "name" && w.size() > 2) { std::string t = label(std::string_view(whole).substr(whole.find(w[2], whole.find(w[1]) + w[1].size()))); ok = !t.empty(); if (ok) character(w[1]).name = t; }
        if (w[0] == "for" && w.size() == 3) { ok = w[2] == "jason" || w[2] == "lucia" || w[2] == "anyone"; if (ok) character(w[1]).whose = w[2]; }
        if (w[0] == "shape" && w.size() == 4) { Points p; p.look = w[1]; p.kind = w[3]; ok = file(base + w[2], p.data) && shapeFile(p); if (ok) character(p.look), g_points.push_back(std::move(p)); }
        if (w[0] == "pictures" && w.size() > 2) { Pic p; p.file = base + w[1]; for (size_t i = 2; i < w.size(); i++) p.keys.push_back(hex(i)); ok = std::find(p.keys.begin(), p.keys.end(), 0ull) == p.keys.end() && w[1].find("..") == std::string::npos; if (ok) g_pics.push_back(p); }
        if (w[0] == "clothes" && w.size() == 6 && base.empty()) { Cloth k; k.kit = (u32)hex(1); k.name = w[2]; k.print = joaat(w[2].c_str()); k.color = hex(3); k.bump = hex(4); k.shine = hex(5); ok = k.kit && k.color; if (ok) g_cloth.push_back(k); }
        if (w[0] == "points" && w.size() == 3 && base.empty()) ok = w[2] == "folder";  // the head is in characters\\<look>; this line only makes Modmee's list of custom heads show it
        if (w[0] == "points" && w.size() == 5) { Points p; p.look = w[1]; p.was = hex(3); p.kind = w[4]; ok = file(base + w[2], p.data) && p.data.size() > 0x100 && p.was; if (ok) { auto& c = character(p.look, base.empty()); if (c.whose == "companion" && std::find(std::begin(LUCIAS), std::end(LUCIAS), p.was) != std::end(LUCIAS)) { c.whose = "lucia"; g_hides.push_back({ p.look, 0x2E50B2E8, true }); } g_points.push_back(std::move(p)); } }
        if (w[0] == "paint" && w.size() == 5) { Paint p; p.look = w[1]; p.kind = w[2]; p.color = hex(3); p.bump = hex(4); if (!p.kind.compare(0, 5, "like:")) { p.like = strtoull(p.kind.c_str() + 5, nullptr, 16); p.kind = "like"; if (!p.like || p.like == p.color) p.color = 0; } ok = p.color != 0; if (ok) g_paint.push_back(p); }
        if (w[0] == "start") ok = readStyle(w);
        if (w[0] == "costume" || w[0] == "sheet" || w[0] == "strength" || w[0] == "plain" || w[0] == "keep" || w[0] == "carry" || w[0] == "skin" || w[0] == "metal" || w[0] == "wind" || w[0] == "chain" || w[0] == "skirt" || w[0] == "mail" || w[0] == "mask") ok = readCostume(w, base);
        if (w[0] == "hide" && w.size() == 3) { ok = hex(2) && hex(2) <= 0xFFFFFFFFull; if (ok) g_hides.push_back({ w[1], (u32)hex(2) }); }
        if ((w[0] == "piece" || w[0] == "body") && base.empty()) ok = true;  // wear.h reads these
        if (!ok) { why += (why.empty() ? "" : "; ") + name + " line " + std::to_string(line); }
    }
    return true;
}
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
    if (!ok) c.v.clear(); return ok;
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


#define VERIFY(x) if(!(x)){printf("FAIL %d %s\n",__LINE__,#x);return 1;}
int wmain(int argc,wchar_t** argv){
 if(argc==2)g_dir=std::wstring(argv[1])+L"/";
 std::string why;VERIFY(readFile("character.txt","",why));puts(why.c_str());VERIFY(why.empty());
 printf("%zu characters, %zu costumes, %zu head entries, %zu picture files\n",g_characters.size(),g_costumes.size(),g_points.size(),g_pics.size());
 VERIFY(g_characters.size()==6&&g_costumes.size()==6&&g_points.size()==18&&g_pics.size()==10);
 std::set<u64> keys;
 for(auto& pic:g_pics){
  std::vector<u8> d;VERIFY(file(pic.file,d)&&d.size()>=24&&!memcmp(d.data(),"RDS5",4));
  size_t off=size_t(*(u32*)&d[16])*256;
  VERIFY(off+16<=d.size()&&!memcmp(&d[off],"ETPF",4));
  u32 n=*(u32*)&d[off+8];VERIFY(n==pic.keys.size()&&off+16+24ull*n<=d.size());
  for(u32 i=0;i<n;i++){u64 key=*(u64*)&d[off+16+16*n+8*i];VERIFY(std::find(pic.keys.begin(),pic.keys.end(),key)!=pic.keys.end()&&keys.insert(key).second);}
 }
 for(auto& c:g_costumes){
  VERIFY(character(c.look).whose=="jason" && c.onHead && c.plain.size()==6 && !c.keep.empty() && c.skin.size()==3 && !c.v.empty());
  std::set<u64> shapes;
  for(auto& p:g_points)if(p.look==c.look&&p.shape()&&p.kind=="face")shapes.insert(p.uv);
  VERIFY(shapes.size()==3);
  for(auto& p:c.plain){VERIFY(keys.count(p.second));}
  for(int i=0;i<c.sheets;i++)for(auto k:c.sheet[i]){VERIFY(keys.count(k));}
  for(auto& v:c.v){VERIFY(v.sheet<c.sheets);}
  printf("%s: %zu verts, %d sheets, validated head, 6 material bindings OK\n",c.look.c_str(),c.v.size(),c.sheets);
 }
 printf("%zu unique texture keys OK\n",keys.size());return 0;
}
