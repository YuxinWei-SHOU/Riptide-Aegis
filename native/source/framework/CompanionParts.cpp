// SPDX-License-Identifier: GPL-3.0-or-later
// CompanionParts: colors for the companions' own clothes, and a head of their own for one person at a time.
// What it puts on is read from companion-parts\list.txt beside it, so a new companion needs new lines and files, not a new plugin.
//
// Clothes: the pieces are added to the game's list and put on by wear.h. What one sees on a piece is its "print":
// a row in the game's table of prints. We give the table a longer copy with our rows in it, and name our row on the piece.
// Heads: one copy of a head is shared by everyone who wears it. When the game draws ONE person, it is given a copy with our points;
// the shared head is never written to.
// Nothing at all happens until a piece from the list is in the game's list, or somebody is asked to wear a head. Never while the game starts.
//
// "companion_parts:head" "<person, 32 hex digits, or player> <look, or off>"   answers in "companion_parts:state"
// Layouts: core/print.hpp, core/stud.hpp, ink_pair.inc, local_garment.inc, iris_live.inc (our Modmee) and HeroModels (our own).
// vise.h is VISE's own header (MIT, (c) 2026 letilav0).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <memory>
#include <list>
#include <set>
#include <cmath>
#include "vise.h"
typedef uint64_t u64; typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8; typedef int32_t i32;

static const u32 BUILD_STAMP = 0x6AF783D4;
static const vise_host_api_v1* H; static u64 G; static std::wstring g_dir; static bool g_broken;
static const char* g_at = "";  // what is being done, for the log if it goes wrong
static void say(const char* f, ...) {
    char t[600]; va_list a; va_start(a, f); int n = vsnprintf(t, sizeof t, f, a); va_end(a);
    if (n > 0) H->log(H->ctx, VISE_LOG_INFO, { t, strlen(t) });
}
static void tell(const std::string& s) {
    say("%s", s.c_str()); std::string q = "\"" + s + "\"";
    H->emit_event(H->ctx, { "companion_parts:state", 21 }, { q.data(), q.size() }, VISE_EVENT_EMIT_EXCLUDE_SELF);
}

// ---- Memory: every address is checked before it is read or written.
static bool good(u64 p) { return p > 0x10000 && p < 0x7FFFFFFF0000ull; }
static bool writable(u64 a, size_t n) {
    if (!good(a) || !n) return false;
    MEMORY_BASIC_INFORMATION m; u64 e = a + n;
    while (a < e) {
        if (!VirtualQuery((void*)a, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        if (!(m.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return false;
        a = (u64)m.BaseAddress + m.RegionSize;
    }
    return true;
}
static bool rd(u64 a, void* o, size_t n) { SIZE_T g = 0; return good(a) && ReadProcessMemory(GetCurrentProcess(), (void*)a, o, n, &g) && g == n; }
template <class T> static T get(u64 a) { T v{}; if (!rd(a, &v, sizeof v)) v = T{}; return v; }
static u64 ptr(u64 a) { u64 p = get<u64>(a); return good(p) ? p : 0; }
static bool swap8(u64 a, u64 from, u64 to) { return !(a & 7) && writable(a, 8) && InterlockedCompareExchange64((volatile LONG64*)a, (LONG64)to, (LONG64)from) == (LONG64)from; }
static bool swap4(u64 a, u32 from, u32 to) { return !(a & 3) && writable(a, 4) && InterlockedCompareExchange((volatile LONG*)a, (LONG)to, (LONG)from) == (LONG)from; }
static u8* keep(size_t n) { return (u8*)VirtualAlloc(0, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); }  // never given back: somebody may still read it

// ---- The game's own functions, each compared with the bytes it must start with.
static struct {
    u64 (*entity)(const u64*); void (*hold)(u32 module, u32 slot, u32 kind);
    u64 (*create)(u32 n, u32 stride, u32 mem, const void* init, u32 flags, u8 a, u8 fmt, u8 b, const char* name); void (*srv)(u64 view, u64 buf, const u32* desc);
    void (*setSlot)(u64 shader, u32 slot, u32 type, u64 view, u64 ref);
    void (*lock)(u64); void (*unlock)(u64); void (*insert)(u8, const void*); void (*remove)(u64 mgr, u8, u32);
    u8 (*load)(const char*); u64 (*find)(u64 key); u64 (*findLocked)(u64 key); void (*addref)(u64 entry, u32); void (*bind)(u16* out, u64 key, u32 level, u32); void (*release)(u64 entry, u32); void (*level)(u64 binding, u32 from, u32 to);
} F;
static struct { u64 player = 0x0AB56E38, dwd = 0x0A92E700, prints = 0x77BDF28, printKind = 0x6202AD0, cats = 0x0AB566C0, mgr = 0x0AB566B0, catLock = 0x098D4618,
    poolLock = 0x98CC238, device = 0x9C3E068, dstorage = 0x78F5E80, count = 0x929CF18, records = 0x929CF20, slots = 0x9C3E108, bindings = 0x98CC2D0, faces = 0x875A068, peds = 0x0ABB6918, hairAge = 0x07C17778, hairs = 0x07C177A8; } V; static bool g_canHide;
// The lock may start with another mod's jump: that is fine, it still locks.
static const struct { u32 at; const char* starts; void** to; const char* name; bool jump; } SITES[] = {
    { 0x00350170, "56 4883ec20 e856710e00 4885c0 741e 4889c6 488b00 ba1496", (void**)&F.entity, "person", false },
    { 0x0528D8A0, "4157 4156 56 57 53 4883ec30 4489c6 89d7 89cb e8e9", (void**)&F.hold, "hold", false },
    { 0x006EBAA0, "4157 4156 4155 4154 56 57 55 53 4883ec58", (void**)&F.create, "buffer", false },
    { 0x04EC5BB0, "4156 56 57 55 53 4881ecc0000000 418b58", (void**)&F.srv, "buffer view", false },
    { 0x04F66840, "4156565753 4883ec28 4584c0 0f8586000000 4889ce", (void**)&F.setSlot, "material", false },
    { 0x00004B40, "4157 4156 56 57 55 53 4883ec28 8b691c48", (void**)&F.lock, "lock", true },
    { 0x04D9DAB0, "488b01 ff4910 752a", (void**)&F.unlock, "unlock", true },
    { 0x03E4A090, "", (void**)&F.insert, "add to the list", true },
    { 0x03E4A410, "", (void**)&F.remove, "take from the list", true },
    { 0x03BDD340, "4157 4156 4155 4154 56 57 55 53 4881ec88", (void**)&F.load, "picture file", false },
    { 0x04F66AC0, "4157 4156 4155 4154 56 57 55 53 803d4574", (void**)&F.find, "picture", false },
    { 0x04F66960, "56 4883ec20", (void**)&F.findLocked, "picture (locked)", false },
    { 0x000E9BE0, "4157 4156 4154 56 57 53 4883ec28 4889cb", (void**)&F.addref, "picture kept", false },
    { 0x00007B30, "56 53 4883ec28 4889ce 4889d1 4489ca 4489c3", (void**)&F.bind, "picture asked for", false },
    { 0x00108700, "56 57 53 4883ec20 4889cf 488d0d", (void**)&F.release, "picture given back", false },
    { 0x04DAC460, "56 57 53 4883ec20 4438c2 742e", (void**)&F.level, "picture no longer asked for", false } };
static bool starts(u64 a, const char* s) {
    while (*s) {
        if (*s == ' ') { s++; continue; }
        unsigned v; u8 b; if (sscanf_s(s, "%2x", &v) != 1 || !rd(a, &b, 1) || b != v) return false;
        a++; s += 2;
    }
    return true;
}
static const char* locate() {
    for (auto& s : SITES) {
        u64 a = G + s.at; u8 b = get<u8>(a);
        if (!b || (!starts(a, s.starts) && !(s.jump && (b == 0xE9 || b == 0xFF)))) return s.name;
        *s.to = (void*)a;
    }
    if (!starts(G + 0x006EBAA0 + 0x10D, "e8fe9f7d04")) return "buffer view call";
    if (!starts(G + 0x4DAC072, "e8b9ba25fb") || !starts(G + 0x4DAB9EF, "488b151227e904") || !starts(G + 0x3BDD36A, "8b0590fb6b05")) return "picture tables";
    g_canHide = starts(G + 0x02BD4693, "488ba8b8010000") && starts(G + 0x04F222A1, "c5782e4e040f8787") && starts(G + 0x0053DD2B, "488986b8010000");
    for (u64* p = (u64*)&V; p < (u64*)(&V + 1); p++) *p += G;
    return nullptr;
}
// A material keeps its numbers and pictures a second time in the graphics card's memory (+0x30). Plain drawing can do without, ray tracing cannot: it
// reads it without asking, and a material of ours that had none crashed the game (24 Dec, 4EE09B3). The game's own function makes it from a finished
// material; the other one follows a picture that changed. The mod loader puts a jump at the start of both; what comes after it is compared.
static void (*g_matMake)(u64 shader); static void (*g_matPicture)(u64 shader, u64 slot);
static void locateMaterials() {
    auto is = [](u32 at, const char* whole, const char* rest) { return starts(G + at, whole) || (get<u8>(G + at) == 0xE9 && starts(G + at + 6, rest)); };
    if (is(0x4F966A0, "4157 4156 4155 4154 56 57 55 53 4883ec38 803d", "4154 56 57 55 53 4883ec38 803d") && is(0x4F669B0, "4157 4156 4154 56 57 53 4883ec48 488b4130", "56 57 53 4883ec48 488b4130")) g_matMake = (void (*)(u64))(G + 0x4F966A0), g_matPicture = (void (*)(u64, u64))(G + 0x4F669B0);
}
struct Lock { u64 at; Lock(u64 a) : at(a) { F.lock(a); } ~Lock() { F.unlock(at); } };

// A person's number as scripts send it: its 16 bytes in order, two digits each
static bool personOf(const char* t, u64* h) {
    if (strlen(t) != 32) return false; u8 b[16];
    for (int i = 0; i < 16; i++) { unsigned v; if (!isxdigit((u8)t[i * 2]) || !isxdigit((u8)t[i * 2 + 1]) || sscanf_s(t + i * 2, "%2x", &v) != 1) return false; b[i] = (u8)v; }
    memcpy(h, b, 16); return h[0] || h[1];
}
// ---- The list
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
static bool readList(std::string& why) { why.clear(); if (readFile("list.txt", "", why)) return true; why = "companion-parts\\list.txt is missing"; return false; }
// Every folder in companion-parts\characters is one character: its character.txt, and the files that names.
static u32 readCharacters(std::string& why) {
    std::vector<std::string> names; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((g_dir + L"characters\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return 0;
    do { std::string n; bool ok = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && f.cFileName[0] != L'.'; for (const wchar_t* c = f.cFileName; *c && ok; c++) { ok = *c < 127; n += (char)*c; }
        if (ok) names.push_back(n); } while (FindNextFileW(h, &f) && names.size() < 200); FindClose(h);
    std::sort(names.begin(), names.end()); u32 k = 0; for (auto& n : names) if (readFile("characters/" + n + "/character.txt", "characters/" + n + "/", why)) k++; else why += (why.empty() ? "" : "; ") + n + " has no character.txt"; return k;
}

// ---- Pictures: a file with several, loaded by the game's own loader. They stay until the game closes.
// Loading a save takes every picture file that was added since the start apart (27 Dec: 63 files were 57 again), and one that
// somebody still keeps a picture of ends the game there. So what we keep is written down, and all of it given back when the
// loading screen comes (letGo). Afterwards everything begins as at the start: the files are added again, the pictures asked for again.
static std::vector<u64> g_picRefs, g_bound;
static void keepPic(u64 e) { F.addref(e, 1); g_picRefs.push_back(e); }
static bool keyReady(u64 key) {
    u64 e = F.find(key), v = 0; if (!e || !rd(e, &v, 8)) return false;
    u64 slot = v >> 48, base = ptr(V.slots); u8 b[16]; if (!slot || !base || !rd(base + slot * 16, b, 16)) return false;
    return *(u64*)b && b[12] && b[14];
}
static bool mount(Pic& p, std::string& why) {
    // Aegis V4: mount from Chinese launcher folders. Only use ASCII names for the game's narrow-path loader.
    std::wstring src = g_dir + std::wstring(p.file.begin(), p.file.end());
    if (GetFileAttributesW(src.c_str()) == INVALID_FILE_ATTRIBUTES) { why = "the file is missing"; return false; }
    auto ascii = [](const std::wstring& s) { return !s.empty() && s.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. :/\\()~") == std::wstring::npos; };
    std::wstring where = src;
    if (!ascii(where)) {
        wchar_t buf[1024]{}; DWORD len = GetShortPathNameW(src.c_str(), buf, 1024);
        if (len && len < 1024 && ascii(buf)) where = buf;
        else {
            len = GetTempPathW(1024, buf);
            if (!len || len >= 1024 || !ascii(buf) || p.keys.empty()) { why = "need an ASCII temp path"; return false; }
            std::wstring folder = std::wstring(buf) + L"CompanionParts-V4";
            if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) { why = "no texture cache"; return false; }
            if (GetFileAttributesW(folder.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) { why = "unexpected cache link"; return false; }
            WIN32_FILE_ATTRIBUTE_DATA st{};
            if (!GetFileAttributesExW(src.c_str(), GetFileExInfoStandard, &st)) { why = "cannot read picture"; return false; }
            where = folder + L"\\" + std::to_wstring(p.keys.front()) + L"_" + std::to_wstring(st.ftLastWriteTime.dwHighDateTime) + L"_" + std::to_wstring(st.ftLastWriteTime.dwLowDateTime) + L"_" + std::to_wstring(st.nFileSizeLow) + L".ttpf";
            if (!CopyFileW(src.c_str(), where.c_str(), TRUE) && GetLastError()!=ERROR_FILE_EXISTS) { why = "cannot cache picture"; return false; }
            WIN32_FILE_ATTRIBUTE_DATA dst{};
            if (!GetFileAttributesExW(where.c_str(), GetFileExInfoStandard, &dst) || (dst.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) || dst.nFileSizeLow != st.nFileSizeLow || dst.nFileSizeHigh != st.nFileSizeHigh) { why = "incomplete cache"; return false; }
        }
    }
    std::string path(where.begin(), where.end());
    if (ptr(V.device) != V.dstorage) { why = "the game reads its files another way now"; return false; }
    u32 n = get<u32>(V.count), after = 0; if (!n || n >= 0xE8) { why = "no room for another picture file"; return false; }
    size_t have = 0;
    { Lock l(V.poolLock);
      for (u64 k : p.keys) have += F.find(k) != 0;
      if (have == p.keys.size()) return true;  // there already
      if (have) { why = "part of it is there already"; return false; }
      if (!F.load(path.c_str())) { why = "the game refused the file"; return false; }
      after = get<u32>(V.count); for (u64 k : p.keys) have += F.find(k) != 0; }
    u64 rec = ptr(V.records + 8ull * n); if (after != n + 1 || get<u32>(rec + 0x20) != p.keys.size() || get<u8>(rec + 0x30) != 1 || get<u8>(rec + 0x31)) { why = "the game holds it differently than expected"; return false; }
    if (have != p.keys.size()) { why = "not every picture is found"; return false; }
    return true;
}
static int ready(Pic& p) {
    if (p.state) return p.state;
    auto no = [&](const std::string& why) { say("pictures %s: not possible until the game is started again: %s", p.file.c_str(), why.c_str()); return p.state = -1; };
    if (!p.mounted) {
        std::string why; g_at = "loading a picture file"; if (!mount(p, why)) return no(why);
        g_at = "asking for pictures";
        for (u64 k : p.keys) { u64 e = F.findLocked(k); if (!e) return no("a picture is not found"); keepPic(e); u16 i = 0; F.bind(&i, k, 3, 0); if (!i) return no("a picture was not taken"); if (u64 b = ptr(V.bindings)) g_bound.push_back(b + (i - 1) * 16ull); }
        p.mounted = true; return 0;
    }
    for (u64 k : p.keys) if (!keyReady(k)) return ++p.looks > 120 ? no("they did not load") : 0;
    say("pictures %s: loaded", p.file.c_str()); return p.state = 1;
}
static int readyKey(u64 key) { if (!key) return 1; for (auto& p : g_pics) if (std::find(p.keys.begin(), p.keys.end(), key) != p.keys.end()) return ready(p); return -1; }

// ---- The game's list of clothes (as Modmee reads it)
struct Cat { u64 dense = 0, groups = 0; u32 n = 0, ng = 0; };
static bool cat(Cat& c) {
    u64 a = ptr(V.cats); if (!a || get<u8>(a + 0x28) != 1) return false;
    c.n = get<u32>(a + 0x0C); c.dense = ptr(a + 0x10); c.ng = get<u32>(a + 0x18); c.groups = ptr(a + 0x20);
    return c.dense && c.groups && c.ng && c.ng <= 200000 && !(c.ng & (c.ng - 1)) && c.n && c.n <= 1000000;
}
static u64 item(const Cat& c, u32 h) {
    u8 g[0xD0];
    for (u32 i = 0; i < c.ng; i++) {
        if (!rd(c.groups + (((h >> 7) + i) & (c.ng - 1)) * 0xD0ull, g, sizeof g)) return 0;
        bool room = false;
        for (int k = 0; k < 16; k++) {
            if (g[k] >= 0x80) { room = true; continue; }
            u32 e, x; memcpy(&e, g + 0x10 + k * 12, 4); memcpy(&x, g + 0x14 + k * 12, 4);
            if (g[k] == (h & 0x7F) && e == h) return x < c.n ? c.dense + x * 0x58ull : 0;
        }
        if (room) return 0;
    }
    return 0;
}

// ---- The table of prints
enum { ROW = 0xE0, PICS = 0x100 };
static const u32 LIKE = 0x04D81580;  // the silk headscarf's print: one full-color picture on a piece of clothing
static u32 g_like = LIKE;
static bool table(u64& t, u32& n, u64& rows) {
    t = ptr(V.prints); if (!t || (t & 7) || get<u64>(t) != V.printKind) return false;
    n = get<u32>(t + 8); rows = ptr(t + 0x10); return n && n <= 200000 && rows && !(rows & 7);
}
static u64 row(u64 rows, u32 n, u32 name) {
    u32 lo = 0, hi = n; while (lo < hi) { u32 m = lo + (hi - lo) / 2; get<u32>(rows + m * (u64)ROW + 4) < name ? lo = m + 1 : hi = m; }
    return lo < n && get<u32>(rows + lo * (u64)ROW + 4) == name ? rows + lo * (u64)ROW : 0;
}
static bool g_printsSaid; static struct { u64 t = 0, rows = 0, mem = 0; u32 n = 0, m = 0, cap = 0; } g_ownPrints;  // to give the game its own table back before a load
// Our rows in a longer copy of the table. The new rows are named first, then their number: whoever looks meanwhile finds a whole table.
static bool prints(const std::vector<const Cloth*>& want) {
    u64 t, rows; u32 n; auto no = [&](const char* why) { if (!g_printsSaid) { g_printsSaid = true; say("prints: left alone, %s", why); } return false; };
    if (!table(t, n, rows)) return no("the table is not the known one");
    std::vector<const Cloth*> add; for (auto* c : want) if (!row(rows, n, c->print)) add.push_back(c);
    if (add.empty()) return true;
    u64 like = row(rows, n, g_like), pics = like ? ptr(like + 0xA8) : 0; u32 np = get<u32>(like + 0xA0);
    if (!like || !pics || (pics & 7) || !np || np > 16 || !get<u64>(pics + 8)) return no("the example print is not there");
    std::vector<u8> all(n * (size_t)ROW); if (!rd(rows, all.data(), all.size())) return no("it could not be read");
    for (u32 i = 1; i < n; i++) if (*(u32*)&all[i * (size_t)ROW + 4] <= *(u32*)&all[(i - 1) * (size_t)ROW + 4]) return no("it is not in order");
    std::sort(add.begin(), add.end(), [](const Cloth* a, const Cloth* b) { return a->print < b->print; });
    u32 m = n + (u32)add.size(); u8* mem = keep(m * (size_t)ROW + add.size() * PICS); if (!mem) return no("no memory");
    u8 *o = mem, *pp = mem + m * (size_t)ROW, lr[ROW], lp[PICS] = {}; if (!rd(like, lr, ROW) || !rd(pics, lp, 0x50)) return no("the example could not be read");
    size_t a = 0; auto one = [&](const Cloth& c) {
        u64 u; auto w = [&](u8* at, auto v) { memcpy(at, &v, sizeof v); };
        memcpy(o, lr, ROW); w(o + 4, c.print); u = c.shine ? 7 : c.bump ? 3 : 1; w(o + 8, u);
        w(o + 0x20, 1.f); w(o + 0x24, 0.f); w(o + 0x30, 0.f); w(o + 0x34, 1.f); w(o + 0x40, 0.f); w(o + 0x44, 0.f);  // the whole picture once
        w(o + 0xA0, 1u); w(o + 0xA8, (u64)pp); memcpy(pp, lp, PICS); w(pp + 8, c.color); w(pp + 0x10, c.bump); w(pp + 0x18, c.shine); w(pp + 0x44, 0u);
        o += ROW; pp += PICS;
    };
    for (u32 i = 0; i < n; i++) { const u8* r = &all[i * (size_t)ROW]; while (a < add.size() && add[a]->print < *(u32*)(r + 4)) one(*add[a++]); memcpy(o, r, ROW); o += ROW; }
    while (a < add.size()) one(*add[a++]);
    std::vector<u8> again(all.size()); u32 cap = get<u32>(t + 0xC); if (!rd(rows, again.data(), again.size()) || again != all) return false;  // it changed meanwhile: next time
    if (!swap8(t + 0x10, rows, (u64)mem)) return false;
    if (!swap4(t + 8, n, m)) { swap8(t + 0x10, (u64)mem, rows); return no("its length changed meanwhile"); }
    if (cap >= n && cap < m) swap4(t + 0xC, cap, m);
    if (g_ownPrints.t != t || g_ownPrints.mem != rows) g_ownPrints = { t, rows, (u64)mem, n, m, cap }; else g_ownPrints.mem = (u64)mem, g_ownPrints.m = m;
    say("prints: %u of ours added to %u", (u32)add.size(), n); return true;
}

// ---- The name of the print on a piece. The game copies the piece with our longer list of tags; the two lists then change places.
struct Tag { u32 name, zero, n, room; u64 at; };
static const u32 PRINT_TAG = 0xD9F1087B;
static bool tagged(u64 e, u32 want, std::vector<Tag>* out = nullptr) {
    u16 n = get<u16>(e + 56); std::vector<Tag> t(n); bool has = false;
    if (n > 64 || (n && !rd(ptr(e + 48), t.data(), n * sizeof(Tag)))) return false;
    for (auto& x : t) if (x.name == PRINT_TAG && x.n == 1 && get<u32>(x.at) == want) has = true;
    if (out) *out = t; return has;
}
static bool nameIt(Cloth& c) {
    Lock l(V.catLock); Cat k; if (!cat(k)) return false;
    u64 e = item(k, c.kit); if (!e) return false;
    std::vector<Tag> t; if (tagged(e, c.print, &t)) return true;
    if (get<u16>(e + 56) != t.size() || t.size() > 60) { if (!c.said++) say("%s: its description is not the known kind", c.name.c_str()); return false; }
    alignas(8) u8 r[0x58]; if (!rd(e, r, sizeof r)) return false;
    static u32 serial; u32 id; do id = joaat(("companion_parts_" + std::to_string(++serial)).c_str()); while (item(k, id));
    bool order = std::is_sorted(t.begin(), t.end(), [](const Tag& a, const Tag& b) { return a.name < b.name; });
    t.erase(std::remove_if(t.begin(), t.end(), [](const Tag& x) { return x.name == PRINT_TAG; }), t.end());
    u32 v = c.print; Tag mine{ PRINT_TAG, 0, 1, 1, (u64)&v };
    t.insert(order ? std::find_if(t.begin(), t.end(), [](const Tag& x) { return x.name > PRINT_TAG; }) : t.end(), mine);
    u16 n = (u16)t.size(); u64 at = (u64)t.data(); memcpy(r, &id, 4); memcpy(r + 48, &at, 8); memcpy(r + 56, &n, 2); memcpy(r + 58, &n, 2);
    F.insert(0, r); if (!cat(k)) return false;
    u64 a = item(k, id), b = item(k, c.kit); u64 ta = ptr(a + 48), tb = get<u64>(b + 48); u32 na = get<u32>(a + 56), nb = get<u32>(b + 56); bool ok = false;
    if (a && b && ta && ta != at && ta != tb && (u16)na == n && tagged(a, c.print) && writable(a, 0x58) && writable(b, 0x58)) {
        bool longer = (u16)na >= (u16)nb;  // whoever reads meanwhile must never run past the end
        if (longer) { *(volatile u64*)(b + 48) = ta; *(volatile u32*)(b + 56) = na; } else { *(volatile u32*)(b + 56) = na; *(volatile u64*)(b + 48) = ta; }
        *(volatile u32*)(a + 56) = nb; *(volatile u64*)(a + 48) = tb; ok = tagged(b, c.print);
    }
    if (a) F.remove(V.mgr, 0, id);
    if (!ok) { if (!c.said++) say("%s: the print could not be named on it", c.name.c_str()); return false; }
    say("%s: has its colors", c.name.c_str()); return true;
}
static void clothesTick() {
    std::vector<Cloth*> here; std::vector<const Cloth*> want; g_at = "looking for our clothes";
    { Lock l(V.catLock); Cat k; if (!cat(k)) return; for (auto& c : g_cloth) if (c.said < 5 && item(k, c.kit)) here.push_back(&c); }
    for (auto* c : here) { int r = 1; for (u64 key : { c->color, c->bump, c->shine }) r = std::min(r, readyKey(key)); if (r == 1) want.push_back(c); else if (r < 0 && !c->said) { c->said = 9; say("%s: no colors, its pictures are not there", c->name.c_str()); } }
    if (want.empty()) return;
    g_at = "adding prints"; if (!prints(want)) return;
    g_at = "naming a print"; for (auto* c : here) if (std::find(want.begin(), want.end(), c) != want.end()) nameIt(*c);
}

// ---- Heads. A person's list of parts: 0x60 bytes each, one description per distance (near, middle, far), its own material beside it.
enum { DRAW = 0x28, RD_COUNT = 0x1C, RD_REC = 0x20, RD_FIRST = 0x30, FIRST = 0x50, RD_ENTRY = 0x48, ENTRY = 0x60, REC = 0x110 };
static const int SLOT[3] = { 0x30, 0x18, 0x00 }, RECOBJ[3] = { 0x30, 0x28, 0x2C };
static const u32 COLOR = 0xC8E8C282, BUMP = 0xD7C38241; static const u64 OURS = 1ull << 63;
struct Buf { u32 n; u16 stride, flags, fmt; u64 cpu, res, view, gpu; };
static Buf buf(u64 p) { return { get<u32>(p + 8), get<u16>(p + 0xC), get<u16>(p + 0xE), get<u16>(p + 0x10), get<u64>(p + 0x18), get<u64>(p + 0x20), get<u64>(p + 0x28), get<u64>(p + 0x38) }; }
struct Block { u8* p = nullptr; size_t left = 0; u64 take(size_t n) { n = (n + 63) & ~size_t(63); if (left < n) { left = 1 << 18; p = keep(left); if (!p) { left = 0; return 0; } } u64 r = (u64)p; p += n; left -= n; return r; } };
static Block g_block;
static u64 dup(u64 from, size_t n) { u64 c = g_block.take(n); return c && rd(from, (void*)c, n) ? c : 0; }
// A mesh's points in a new buffer the game makes, the same in everything else.
static u64 filled(const Buf& o, const std::vector<u8>& d) {  // a new buffer of the same kind with these bytes
    struct { const void* p; u64 n, at, z[2]; } init = { d.data(), d.size(), 0, { 0, 0 } };
    u64 b = F.create(o.n, 4, o.fmt & 3, &init, o.flags, o.fmt >> 3 & 3, o.fmt >> 7 & 63, 0, nullptr); Buf g = buf(b);
    if (!good(b) || g.n != o.n || (g.stride & 0xFFF) != 4 || !g.gpu || !good(g.view) || g.cpu == o.cpu) return 0;
    std::vector<u8> back(d.size()); return rd(g.cpu, back.data(), back.size()) && back == d ? b : 0;
}
static u64 alike(u64 vb, u64 made) {  // the game's description of its buffer, naming the one we made
    Buf o = buf(vb), v = buf(made); u64 c = dup(vb, 0x80); if (!c) return 0;
    auto w64 = [&](u64 a, u64 x) { *(u64*)a = x; }; auto w16 = [&](u64 a, u16 x) { *(u16*)a = x; };
    *(u32*)(c + 8) = v.n; w16(c + 0xE, v.flags); w16(c + 0x10, v.fmt); w64(c + 0x18, v.cpu); w64(c + 0x20, v.res); w64(c + 0x28, v.view); w64(c + 0x38, v.gpu);
    u64 cw = g_block.take(0x20); if (!cw) return 0;
    // The game reads a streamed mesh through a view of its memory, not of a resource: make ours the same way.
    if (!o.res && o.fmt == 0x1601 && o.flags == 9 && !get<u64>(vb + 0x30) && !get<u16>(vb + 0x12) && rd(v.view, (void*)cw, 0x20)) {
        w64(cw + 8, c); w64(cw + 0x18, 0); w16(cw + 0x10, get<u16>(o.view + 0x10)); w16(c + 0xE, o.flags); w16(c + 0x10, 0x1380); w64(c + 0x20, 0); w64(c + 0x28, cw);
        u32 desc[3] = { 0, v.n, 0 }; F.srv(cw, c, desc); w16(c + 0x10, o.fmt);
        if (!good(*(u64*)(cw + 0x18))) { w16(c + 0xE, v.flags); w16(c + 0x10, v.fmt); w64(c + 0x20, v.res); w64(c + 0x28, v.view); }
    }
    return c;
}
static u64 points(u64 vb, const Points& p) {
    static std::map<const Points*, u64> made; auto f = made.find(&p); if (f == made.end()) {
        Buf o = buf(vb); std::vector<u8> d(o.n * 4ull); if (d.size() < (p.shape() ? p.need : p.data.size()) || !rd(o.cpu, d.data(), d.size())) return 0;
        if (p.shape()) for (auto& r : p.over) memcpy(&d[r.at], &p.data[r.from], r.n); else memcpy(d.data(), p.data.data(), p.data.size());
        u64 b = filled(o, d); if (!b) return 0; f = made.emplace(&p, b).first;
    }
    return alike(vb, f->second);
}
// ---- The face. Women share one head mesh; what makes a face somebody's is a second list, how far each point is from that mesh. The game
// adds the two once for each person and keeps the sum, and the face's movement goes on top. Our head files (near and middle) have
// Lucia's list taken off already, so that adding it, wherever the game does, gives our head exactly. The sum is made again
// whenever the person's head changes.
// To try things while the game runs: companion-parts\\try.txt with one or more of the words
//   zeros  a list of zeros instead of hers | shift  a list that moves the whole face 3 cm (shows if the list is what is seen)
//   again  the sum is made again every frame
enum { TRY_ZEROS = 1, TRY_SHIFT = 2, TRY_AGAIN = 4 }; static std::atomic<u32> g_try{ 0 };
static void tryFile() {
    std::vector<u8> d; u32 t = 0; if (GetFileAttributesW((g_dir + L"try.txt").c_str()) != INVALID_FILE_ATTRIBUTES && file("try.txt", d)) { std::string s(d.begin(), d.end()); auto has = [&](const char* w) { return s.find(w) != std::string::npos; }; t = (has("zeros") ? TRY_ZEROS : 0) | (has("shift") ? TRY_SHIFT : 0) | (has("again") ? TRY_AGAIN : 0); }
    if (t != g_try) { g_try = t; say("trying:%s%s%s%s", t & TRY_ZEROS ? " zeros" : "", t & TRY_SHIFT ? " shift" : "", t & TRY_AGAIN ? " again" : "", t ? "" : " nothing"); }
}
struct Still { u32 n; u64 list, shift; }; static Still g_still[8]; static std::atomic<u32> g_stills{ 0 }; static std::atomic<u64> g_want{ 0 };
static u64 g_ourGeo[4096]; static std::atomic<u32> g_ourGeos{ 0 };  // our copies of meshes: they are never let go
// Shape files hold the head as it should look, for anybody. The wearer's own list is taken off here, once it is known which one that is:
// what is in the list for a point is written in the mesh (its eighth table entry, sixth number, counted from 1); the list is side, front, up and the mesh up, front, side.
struct Fit { const Points* p = nullptr; u64 was = 0; std::atomic<u64> list{ 0 }, sum{ 0 }, at{ 0 }; u64 done = 0; int times = 0; std::atomic<u32> made{ 0 }; }; static Fit g_fit[4096];  // beside g_ourGeo
// eyes: a head that is hidden but for its eyes (kind "face") keeps the wearer's own face around them, so that lids and lashes fit.
static double keepAt(double up, double front, double side) { double x = fabs(side) - .0322, y = front + .083, z = up - .703, r = (sqrt(x * x + y * y + z * z) - .024) / .014; r = std::clamp(r, 0., 1.); return 1 - r * r * (3 - 2 * r); }
static bool without(std::vector<u8>& d, const std::vector<u8>& l, std::string& why, bool eyes = false) {
    auto u = [](const std::vector<u8>& v, size_t a) { u32 x; memcpy(&x, &v[a], 4); return x; }; auto no = [&](const char* w) { why = w; return false; };
    if (d.size() < 0x100 || l.size() < 40 || u(l, 0) != 1) return no("the list is not the known kind"); if (u(d, 0x6C)) return no("the mesh has its axes another way");
    u32 t = u(d, 4 + 7 * 4), s7 = (t >> 8) * 2, first = 0xFFFFFFFF; for (int i = 1; i < 23; i++) if (u32 x = u(d, 4 + i * 4)) if (u32 o = (x >> 8) * 2; o > 0x80) first = std::min(first, o);
    if (first > d.size() || (t & 255) != 140) return no("the mesh does not say which place"); u32 n = (first - 0x80) / 8; if (!n || s7 < 0x80 || s7 + n * 16ull > d.size() || 32 + n * 8ull > l.size()) return no("list and mesh have different lengths");
    float lb[3], ls[3], mb[3], ms[3]; memcpy(lb, &l[4], 12); memcpy(ls, &l[16], 12); memcpy(mb, &d[0x60], 12); memcpy(ms, &d[0x70], 12);
    auto open = [](const u8* p, const float* b, const float* s, double* o) { u16 w[4]; memcpy(w, p, 8); u32 q[3] = { u32(w[1] << 8 | (w[0] & 255)), u32(w[2] << 8 | w[0] >> 8), w[3] }; for (int k = 0; k < 3; k++) o[k] = b[k] + q[k] * (double)s[k]; };
    std::vector<std::array<double, 3>> P(n); double lo[3] = { 1e9, 1e9, 1e9 }, hi[3] = { -1e9, -1e9, -1e9 }; static const double TOP[3] = { 16777215, 16777215, 65535 };
    for (u32 i = 0; i < n; i++) { u16 k; memcpy(&k, &d[s7 + i * 16ull + 10], 2); if (!k || k > n) return no("a place outside the list"); double o[3]; open(&l[32 + (k - 1) * 8ull], lb, ls, o); open(&d[0x80 + i * 8ull], mb, ms, P[i].data());
        double off = eyes ? 1 - keepAt(P[i][0], P[i][1], P[i][2]) : 1;
        for (int a = 0; a < 3; a++) { if (!(fabs(o[a]) < .06)) return no("the list moves a point too far"); P[i][a] -= off * o[2 - a]; lo[a] = std::min(lo[a], P[i][a]); hi[a] = std::max(hi[a], P[i][a]); } }
    bool fits = eyes; for (int a = 0; a < 3 && fits; a++) fits = ms[a] > 0 && lo[a] >= mb[a] && hi[a] <= mb[a] + TOP[a] * (double)ms[a];  // the box the mesh came with stays when everything is inside it
    if (!fits) for (int a = 0; a < 3; a++) { mb[a] = nextafterf((float)lo[a], -1e9f); ms[a] = nextafterf(float((hi[a] - mb[a]) / TOP[a]), 1e9f); if (!(ms[a] > 0)) return no("a flat mesh"); }
    memcpy(&d[0x60], mb, 12); memcpy(&d[0x70], ms, 12);
    for (u32 i = 0; i < n; i++) { u32 q[3]; for (int a = 0; a < 3; a++) q[a] = (u32)std::clamp(floor((P[i][a] - mb[a]) / ms[a] + .5), 0., TOP[a]); u16 w[4] = { u16((q[0] & 255) | (q[1] & 255) << 8), u16(q[0] >> 8), u16(q[1] >> 8), (u16)q[2] }; memcpy(&d[0x80 + i * 8ull], w, 8); }
    return true;
}
static u64 filled(const Buf& o, const std::vector<u8>& d); static u64 alike(u64 vb, u64 made);
static void lists() {  // in our own turn: heads whose wearer's list is new
    u32 n = g_ourGeos; for (u32 i = 0; i < n; i++) {
        Fit& w = g_fit[i]; u64 s = w.list; if (!w.p || !w.p->shape() || (w.p->kind != "skin" && w.p->kind != "face" && w.p->kind != "open") || !s || w.times > 40) continue;
        Buf b = buf(ptr(s + 0x10)), o = buf(ptr(g_ourGeo[i] + 8)); if ((b.stride & 0xFFF) != 4 || b.n < 10 || b.n > (1u << 18) || !o.n || o.n > (4u << 20)) continue;
        std::vector<u8> l(b.n * 4ull), d; if (!rd(b.cpu, l.data(), l.size())) continue; u64 m = mark(l.data(), l.size()) | 1; if (m == w.done) continue;
        w.done = m; w.times++; d.resize(o.n * 4ull); if (!rd(o.cpu, d.data(), d.size())) continue; for (auto& r : w.p->over) memcpy(&d[r.at], &w.p->data[r.from], r.n);
        std::string why; if (!without(d, l, why, w.p->kind != "skin")) { say("%s: the wearer's own face stays in it (%s)", w.p->look.c_str(), why.c_str()); continue; }
        u64 made = filled(o, d), c = made ? alike(w.was, made) : 0; if (!c) { say("%s: no new mesh for this wearer", w.p->look.c_str()); continue; }
        *(volatile u64*)(g_ourGeo[i] + 8) = c; w.made++; say("%s: fitted to its wearer (%u points)", w.p->look.c_str(), (u32)((b.n * 4 - 32) / 8));
    }
}
struct Base { u64 sum, mesh, list; u32 made, tries; }; static Base g_base[64]; static u32 g_bases;  // the persons whose sum has something of ours
static std::atomic<u32> g_faces{ 0 }, g_again{ 0 };
typedef void (*FaceFn)(u64 person); static FaceFn g_face;
static void still() {  // the list of zeros for a head with that many points: made in our own turn, not while the game draws
    u64 s = g_want.exchange(0), vb = ptr(s + 0x10); u32 k = g_stills; if (!s || !vb || k >= 8) return; Buf b = buf(vb); static bool said = false;
    for (u32 i = 0; i < k; i++) if (g_still[i].n == b.n) return;
    bool ok = (b.stride & 0xFFF) == 4 && b.n > 8 && b.n < (1u << 18) && !(b.n & 1) && get<u32>(b.cpu) == 1; u64 o[2] = {};
    if (ok) for (int i = 0; i < 2; i++) { std::vector<u8> d(b.n * 4ull); d[0] = 1; if (i) *(float*)&d[8] = 0.03f; u64 m = filled(b, d), c = m ? alike(vb, m) : 0; if (c && (o[i] = dup(s, 0x100))) *(u64*)(o[i] + 0x10) = c; }
    if (!o[0] || !o[1]) { if (!said) say("a face's own points could not be exchanged (%u, begins with %u)", b.n, get<u32>(b.cpu)); said = true; return; }
    g_still[k] = { b.n, o[0], o[1] }; g_stills.store(k + 1, std::memory_order_release);
}
static thread_local unsigned faceDepth661=0;
struct FaceScope661 {FaceScope661(){++faceDepth661;} ~FaceScope661(){--faceDepth661;}};
static void onFace(u64 person) {  // the game writes down one person's face for this frame: { mesh, face, list, ... } of 0x28 bytes
    u32 was = get<u32>(V.faces + 4); {FaceScope661 scope;g_face(person);} u32 geos = g_ourGeos.load(std::memory_order_acquire); if (!geos) return;
    u32 n = get<u32>(V.faces + 4); u64 jobs = ptr(V.faces + 8), at = jobs + (n - 1) * 0x28ull, j[3]; if (!jobs || n != was + 1 || !rd(at, j, sizeof j)) return;
    bool ours = false; u32 which = 0, made = 0; for (u32 i = 0; i < geos && !ours; i++) if (g_ourGeo[i] == j[0]) ours = true, which = i;
    if (ours) {
        g_faces++; Fit& w = g_fit[which]; made = w.made;
        if (u64 s = ptr(j[1] + 0x68), now = GetTickCount64(); s && j[2] && (w.sum == s || !w.sum || now - w.at > 2000)) { w.sum = s; w.at = now; w.list = j[2]; }  // two at once in one head: it fits the first
        if (u32 t = g_try; j[2] && t & (TRY_ZEROS | TRY_SHIFT)) {
            u32 size = get<u32>(ptr(j[2] + 0x10) + 8), k = g_stills.load(std::memory_order_acquire); u64 z = 0; for (u32 i = 0; i < k; i++) if (g_still[i].n == size) z = t & TRY_SHIFT ? g_still[i].shift : g_still[i].list;
            if (z) *(u64*)(at + 0x10) = j[2] = z; else g_want = j[2];
        }
    }
    u64 sum = ptr(j[1] + 0x68); if (!sum) return;
    Base* f = nullptr; for (auto& b : g_base) if (b.sum == sum) f = &b;
    if (!ours && !f) return;
    if (!f || f->mesh != j[0] || f->list != j[2] || f->made != made || (ours && g_try & TRY_AGAIN)) { if (get<u8>(sum + 0x20) == 1) { *(u8*)(sum + 0x20) = 0; g_again++; } else if (ours && f && f->tries++ < 120) return; }  // still being made, maybe from the mesh before: asked again next time
    if (!ours) { *f = Base{}; return; }
    if (!f) f = &g_base[g_bases++ % 64]; *f = { sum, j[0], j[2], made, 0 };
}
static const Points* known(u64 vb, const std::string& look) {  // which of the look's files belongs to this mesh: only when every byte is the original's
    Buf b = buf(vb); if ((b.stride & 0xFFF) != 4 || !b.gpu || (b.flags & 4) || !b.n || b.n > (4u << 20) || get<u32>(b.cpu) != 0x4042) return nullptr;
    std::map<size_t, u64> marks; std::vector<u8> d;
    for (auto& p : g_points) if (!p.shape() && p.look == look && p.data.size() <= b.n * 4ull && b.n * 4ull < p.data.size() + 0x40000) {
        size_t n = p.data.size(); if (!marks.count(n)) { d.resize(n); marks[n] = rd(b.cpu, d.data(), n) ? mark(d.data(), n) : 0; }
        if (marks[n] == p.was) return &p;
    }
    static std::vector<u8> x;
    for (auto& p : g_points) if (p.shape() && p.look == look && p.need <= b.n * 4ull && b.n * 4ull < p.size + 0x40000) {
        x.resize(0x5C); if (!rd(b.cpu, x.data(), 0x5C) || mark(x.data(), 0x5C) != p.head) continue;
        x.resize(p.uvN); if (rd(b.cpu + p.uvAt, x.data(), p.uvN) && mark(x.data(), p.uvN) == p.uv) return &p;
    }
    return nullptr;
}
// A head under a closed mask (kind "face"): only the skin around the eyes is drawn. Drawing it in under the mask was not enough: in the game his
// ears and the back of his head came through (24 Dec). The mesh keeps all its points; triangles away from the eyes become a point each, which nothing shows.
// Kind "open": a mask that leaves mouth, chin and jaw open (Batman): those stay too.
static u64 eyesOnly(u64 geo, bool open = false) {
    static std::map<std::pair<u64, bool>, u64> made; u64 was = ptr(geo + 0x40), md = ptr(was); if (!md) return 0; if (auto f = made.find({ md, open }); f != made.end()) return f->second;
    Buf o = buf(md), v = buf(ptr(geo + 8)); std::vector<u8> d(o.n * 4ull), p(v.n * 4ull); if (o.n < 8 || o.n > (4u << 20) || v.n > (4u << 20) || p.size() < 0x100 || !rd(o.cpu, d.data(), d.size()) || !rd(v.cpu, p.data(), p.size())) return 0;
    auto u = [](const std::vector<u8>& x, size_t a) { u32 r; memcpy(&r, &x[a], 4); return r; }; u32 c = u(d, 0) & 0x7FFFFFFF, np = u(d, 4), nr = u(d, 8); if (!c || c > 4096 || np > 200000 || nr > 200000 || 12 + c * 16ull + np * 4ull + nr * 2ull > d.size() || u(p, 0x6C)) return 0;
    float b[3], s[3]; memcpy(b, &p[0x60], 12); memcpy(s, &p[0x70], 12); size_t tri = 12 + c * 16ull, ref = tri + np * 4ull; u32 left = 0;
    auto near1 = [&](u32 r) { u16 i, w[4]; memcpy(&i, &d[ref + r * 2ull], 2); if (0x80 + i * 8ull + 8 > p.size()) return true; memcpy(w, &p[0x80 + i * 8ull], 8); double up = b[0] + (w[1] << 8 | (w[0] & 255)) * (double)s[0], front = b[1] + (w[2] << 8 | w[0] >> 8) * (double)s[1], side = b[2] + w[3] * (double)s[2]; double x = fabs(side) - .0322, y = front + .083, z = up - .703; return x * x + y * y + z * z < .042 * .042 || (open && up > .54 && up < .678 && front < .02 && (up < .655 || fabs(side) < .066)); };
    for (u32 i = 0; i < c; i++) { u32 h = u(d, 12 + i * 16ull), at = u(d, 16 + i * 16ull), nt = (h >> 7 & 127) + 1, a = at >> 16, first = at & 0xFFFF, nv = (h & 127) + 1; if (a + nt > np || first + nv > nr) return 0;
        for (u32 t = a; t < a + nt; t++) { u32 w = u(d, tri + t * 4ull), q[3] = { w & 127, w >> 7 & 127, w >> 14 & 127 }; bool on = false; for (u32 k : q) { if (k >= nv) return 0; on |= near1(first + k); } if (on) { left++; continue; } w = (w & ~0x1FFFFFu) | q[0] | q[0] << 7 | q[0] << 14; memcpy(&d[tri + t * 4ull], &w, 4); } }
    if (left < 20) return 0; u64 n = filled(o, d), h = n ? dup(was, 0x40) : 0; if (!h) return 0; *(u64*)h = n; say("under the mask: %u of %u triangles of the head stay, around the eyes%s", left, np, open ? " and below the mask" : ""); return made[{ md, open }] = h;
}
struct Copy { u64 ours = 0; std::string kind; };
// One description with every mesh of the head in it exchanged. ours 0: nothing of the look in it.
static Copy clone(u64 d, const std::string& look) {
    Copy r; struct Hit { int lod, model, geo; const Points* p; }; std::vector<Hit> hits; u64 lods[4];
    for (int l = 0; l < 4; l++) {
        lods[l] = ptr(d + 0x50 + l * 8); bool twice = false; for (int k = 0; k < l; k++) twice |= lods[k] == lods[l]; if (!lods[l] || twice) continue;
        u64 ml = ptr(lods[l]); u32 nm = get<u16>(lods[l] + 8); if (!ml || nm > 16) continue;
        for (u32 m = 0; m < nm; m++) { u64 mo = ptr(ml + m * 8ull), gl = ptr(mo + 8); u32 ng = get<u16>(mo + 0x10); if (!gl || ng > 32) continue;
            for (u32 g = 0; g < ng; g++) if (u64 vb = ptr(ptr(gl + g * 8ull) + 8)) if (const Points* p = known(vb, look)) { hits.push_back({ l, (int)m, (int)g, p }); if (r.kind.empty() || r.kind == "other") r.kind = p->kind; } }
    }
    if (hits.empty()) return r;
    u64 c = dup(d, 0x180); if (!c) return r;
    for (int l = 0; l < 4; l++) {
        bool any = false; for (auto& h : hits) any |= h.lod == l; if (!any) continue;
        u32 nm = get<u16>(lods[l] + 8); u64 cl = dup(lods[l], 0x80), ml = dup(ptr(lods[l]), nm * 8ull); if (!cl || !ml) return Copy{}; *(u64*)cl = ml;
        for (u32 m = 0; m < nm; m++) {
            bool in = false; for (auto& h : hits) in |= h.lod == l && h.model == (int)m; if (!in) continue;
            u64 mo = ((u64*)ml)[m]; u32 ng = get<u16>(mo + 0x10); u64 cm = dup(mo, 0x100), gl = dup(ptr(mo + 8), ng * 8ull); if (!cm || !gl) return Copy{};
            ((u64*)ml)[m] = cm; *(u64*)(cm + 8) = gl;
            for (auto& h : hits) if (h.lod == l && h.model == (int)m) {
                u64 geo = ((u64*)gl)[h.geo], cg = dup(geo, 0x100), vb = cg ? points(ptr(geo + 8), *h.p) : 0; if (!vb) return Copy{};
                *(u64*)(cg + 8) = vb; if (h.p->kind == "face" || h.p->kind == "open") { if (u64 e = eyesOnly(geo, h.p->kind == "open")) *(u64*)(cg + 0x40) = e; else say("%s: the whole head stays under the mask", look.c_str()); } ((u64*)gl)[h.geo] = cg; if (u32 k = g_ourGeos; k < 4096) { g_ourGeo[k] = cg; g_fit[k].p = h.p; g_fit[k].was = ptr(geo + 8); g_ourGeos.store(k + 1, std::memory_order_release); }
            }
        }
        for (int k = l; k < 4; k++) if (lods[k] == lods[l]) *(u64*)(c + 0x50 + k * 8) = cl;
    }
    r.ours = c; return r;
}
struct Seen { u64 lod, cpu; Copy c; int looks = 0; };  // cpu: the memory's first mesh, so that an address used again for something else is noticed
static u64 firstMesh(u64 d) { return ptr(ptr(ptr(ptr(ptr(ptr(ptr(d + 0x50))) + 8)) + 8) + 0x18); }
struct Skin { u64 shader; u32 slot; u64 was, ours; };
struct Wearer { std::string who, look; u64 h[2] = {}; bool player = false, off = false, lead = false, here = false; std::vector<Skin> skins; u32 own = 0; int copies = 0; std::vector<u64> others; double gone = 0, on = 0; int parts = -1; u32 drawn = 0, close = 0, seen = 0, moved = 0, faces = 0; bool told = false, rival = false; };
static std::map<std::string, std::map<u64, Seen>> g_seen;  // by look: a description is only copied once
static std::vector<Wearer> g_who;
static int texture(u64 shader, u32 name) {  // the place of a picture in a material, when it has exactly one such
    u64 e = ptr(ptr(shader)), defs = ptr(e + 0x50); u8 n = get<u8>(e + 4); int at = -1; if (!defs || n > 128) return -1;
    for (int i = 0; i < n; i++) { u32 d[4]; if (!rd(defs + i * 16ull, d, 16)) return -1; if (d[0] == name && !(d[3] & 0xFF)) { if (at >= 0) return -1; at = d[2] & 0xFFFF; } }
    return at > 127 ? -1 : at;
}
static void put(Wearer& w, u64 s, int q, u64 e, u64 now) {  // one picture into a place of a material, and what stood there kept for later
    F.setSlot(s, q, 0, OURS | e, e); auto f = std::find_if(w.skins.begin(), w.skins.end(), [&](Skin& x) { return x.shader == s && x.slot == (u32)q; });
    if (f == w.skins.end()) w.skins.push_back({ s, (u32)q, now & ~OURS, e }); else f->was = now & ~OURS, f->ours = e;
}
// The body: whatever part of this person shows the game's own skin picture gets ours. Only in materials that are this person's alone.
static void paintLike(Wearer& w, u64 part, const std::vector<std::array<u64, 2>>& swaps) {
    u64 d = ptr(part), own = ptr(part + 8); u32 many = own ? get<u16>(own + 0x18) : 0; if (!d || !own || own == ptr(d + 0x10) || !many || many > 8) return;
    for (u32 i = 0; i < many; i++) {  // the strips along the eyelids have two materials
        u64 s = ptr(ptr(own + 0x10) + i * 8ull), v = ptr(s + 0x10); if (!s || !v) continue;
        int q = texture(s, COLOR); u64 now = q < 0 ? 0 : get<u64>(v + q * 8ull); if (!(now & OURS)) continue;
        for (auto& x : swaps) if ((now & ~OURS) == x[0]) { put(w, s, q, x[1], now); break; }
    }
}
// Eye pictures another mod of ours made for one person (Modmee's Eyes page): where one of them is on, it stays.
static std::atomic<u64> g_leave[256]; static std::atomic<u32> g_leaves{ 0 };
extern "C" __declspec(dllexport) void companion_parts_leave(u64 entry) {
    if (!entry) return; u32 n = std::min(g_leaves.load(), 256u); for (u32 i = 0; i < n; i++) if (g_leave[i] == entry) return;
    if (n < 256) { g_leave[n] = entry; g_leaves = n + 1; }
}
static bool leave(u64 entry) { u32 n = std::min(g_leaves.load(std::memory_order_acquire), 256u); for (u32 i = 0; i < n; i++) if (g_leave[i].load(std::memory_order_relaxed) == entry) return true; return false; }
static void paint(Wearer& w, u64 part, const std::string& kind) {
    u64 d = ptr(part), own = ptr(part + 8);
    if (!d || !own || own == ptr(d + 0x10) || get<u16>(own + 0x18) != 1) return;  // only a material that is this person's alone
    u64 s = ptr(ptr(own + 0x10)), v = ptr(s + 0x10); if (!s || !v) return;
    for (auto& p : g_paint) if (p.look == w.look && p.kind == kind) for (auto [name, key] : { std::pair<u32, u64>{ COLOR, p.color }, { BUMP, p.bump } }) {
        if (!key || readyKey(key) != 1) continue;
        int q = texture(s, name); u64 e = F.find(key), now = q < 0 ? 0 : get<u64>(v + q * 8ull); if (!e || !(now & OURS) || (now & ~OURS) == e || (kind == "eye" && leave(now & ~OURS))) continue;
        put(w, s, q, e, now);
    }
}
static u64 person(const Wearer& w) { return w.player ? ptr(V.player) : F.entity(w.h); }
// Which mesh of a part is drawn is asked of one small function of the game, for every part, picture and distance ("pick").
// It answers from the person's list, which the game writes anew every frame, so our copies are not put there: the answer is
// changed instead, for the parts of the persons in this table. Read by the game's drawing threads, so it is never changed
// while it can be read: a new one is made in the next of eight places.
#include "formation53.h"
namespace formation53 {
// The combined stage borrows the currently equipped game's drawable. Its
// allocated address can survive a change of LODs or a material replacement.
using Source58=std::array<u64,7>;
static bool source58(u64 d,Source58& s){
 if(!d)return false;
 __try {
    const volatile u64* p=(const volatile u64*)d;
    s[0]=p[0];s[1]=p[0x10/8];s[2]=p[0x50/8];s[3]=p[0x58/8];s[4]=p[0x60/8];s[5]=p[0x68/8];s[6]=p[0xB0/8];
    return s[0] && s[2];
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
struct Frames {
 Source58 source{};
 u64 solo[steps]{},pair[steps]{};
};
struct Track {
 const Frames* frames=nullptr;
 int cover=0;
 bool helmet=false;
};
static std::atomic<int> request{-1},frame{steps},ready{0};
static std::atomic<u64> until{0};
static std::atomic<int> lens{6},lensFrame{6};
static bool squad(const std::string& s){return s=="aegisonyx"||s=="aegispolar"||s=="aegisruby"||s=="aegisclassic";}
static bool own(const std::string& s){return s=="aegis"||s=="aegislite";}
}
struct Row { u64 entry, was, ours, person, first;
    u64 wearer, list;u32 index, piece;
    u64 pick, material, extra; const struct Live* live; bool plain, hide; u64 eye; formation53::Track nano; };  // only for costumes (costume.h). pick: another answer than ours; extra: drawn right after it (its shape for the wind is chosen when it is drawn: suitDraw); live: how to see that the borrowed materials are still there; hide: nothing is drawn
  // first: the same part in the person's other list (0x50 bytes each, begins alike). The face's movement asks with that one, and starts from the points of the mesh it is told
constexpr size_t maxRows63=12*2*64*3;
struct Rows { u32 n = 0; u64 lo = ~0ull, hi = 0; Row r[maxRows63]; };
static Rows g_table[8]; static std::atomic<const Rows*> g_live{ nullptr }; static int g_turn; static std::vector<Row> g_rows;
static std::atomic<u32> g_drawn{ 0 }, g_near{ 0 }, g_moved{ 0 };  // how often one of ours was drawn, and of these from close by
typedef u64 (*PickFn)(u64 entry, u8 distance, u64* part, u64* material, u8* level, u8* close);
static PickFn g_pick;
static u32 windNow(); static u32 windOf(u64 frame); static u32 shapeOf(u32 v, u32 count);
// A suit wears the lead's own skin materials with other pictures. When the game dresses the lead anew it lets go of them at once, long before
// our next turn, and drawing with one that is gone ends the game (24 Dec). So every drawing looks first whether they still hang where they hung.
struct Live { u64 at[3], own[3], shader[3], program[3], material, free; };  // free: the materials are our own (metal), nothing is borrowed
static std::atomic<bool> g_hurry{ false }; static std::atomic<u32> g_goneN{ 0 };
// Called from the gameplay script. Publish only a scalar command, never a game pointer.
extern "C" __declspec(dllexport) int AegisFormation53(int value){
 using namespace formation53;
 if(value==-2)return formation53::ready.load();
 if(value==-3 || value==-1 || (value>=0 && value<=1000)){
  int old=request.load();
  until=GetTickCount64()+(value==-3?1200:14000);
  if(value==-3 || (value>=0 && old<0))formation53::ready=0;
  request=value==-3?0:value;
  if(value==-3||value==-1||old<0)g_hurry=true;
 }
 return formation53::ready.load();
}
extern "C" __declspec(dllexport) void AegisLens54(int brightness){
 formation53::lens.store((std::clamp(brightness,0,400)+12)/25);
}
// The launcher rotates vise.log on restart. Keep a bounded transition history
// written only on the script thread, never from a render callback.
static void trace641(const char* event,int stage,int ready){
 if(g_dir.empty())return;
 auto file=g_dir+L"aegis-transition.log";
 WIN32_FILE_ATTRIBUTE_DATA a{};
 if(GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&a) && (a.nFileSizeHigh || a.nFileSizeLow>131072))
     MoveFileExW(file.c_str(),(file+L".previous").c_str(),MOVEFILE_REPLACE_EXISTING);
 FILE* h=nullptr;
 if(_wfopen_s(&h,file.c_str(),L"ab") || !h)return;
 SYSTEMTIME t{};GetLocalTime(&t);
 fprintf(h,"%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu v6.6.1 %s stage=%d ready=%d\r\n",
  t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,GetCurrentProcessId(),event,stage,ready);
 fclose(h);
}
static std::atomic<int> capeRange65{20};
extern "C" __declspec(dllexport) void AegisCapeRange65(int metres){
    int m=std::clamp(metres,5,200);
    if(capeRange65.exchange(m)!=m)g_hurry=true;
}
static void nanoFrame(){
 formation53::lensFrame.store(formation53::lens.load());
 using namespace formation53;
 int v=request.load();
 if(v>=0 && GetTickCount64()>until.load()){request=-1;v=-1;}
 int q=v<0?steps:std::min(steps,(v*steps+500)/1000);
 int old=frame.exchange(q);
 if((q>=38)!=(old>=38))g_hurry=true;
 if(q!=old && (q==0 || q==steps || old==steps || old==0 || (q>=38)!=(old>=38)))
    trace641(q>old?"forward":"reverse",q,formation53::ready.load());
}
static bool nanoRow(Row& w,int stage){
 const auto& n=w.nano;
 if(!n.cover || stage>=formation53::steps)return true;
 if(stage<=0)return false;
 bool both=stage<n.cover;
 if(!n.frames)return w.plain || w.extra || !both;
 u64 d=both?n.frames->pair[stage]:n.frames->solo[stage];
 if(w.extra && stage>=38)return true;
 if(!d){
  if(both)return false;
  w.pick=w.ours=w.extra=w.eye=0;w.hide=true;w.plain=false;return true;
 }
 if(n.frames->source[0]){
   formation53::Source58 cur{};
   if(!formation53::source58(w.was,cur) || cur!=n.frames->source){g_hurry=true;return false;}
 }
 if(both){
  w.ours=d;w.pick=w.extra=w.eye=0;w.hide=false;w.plain=true;
 }else{
  w.ours=w.pick=d;w.extra=w.eye=0;w.plain=w.hide=true;
 }
 return true;
}
static bool lives0(const Live* l) {
    __try { if (l->free) return !l->program[0] || (*(volatile u32*)(l->program[0] + 0xD10) == 0x7574B09B && *(volatile u64*)(l->program[0] + 0xC68));  // the kind of material is still in the game
        for (int i = 0; i < 3; i++) { u64 o = *(volatile u64*)l->at[i]; if (o != l->own[i]) return false; u64 s = **(u64* volatile*)(o + 0x10); if (s != l->shader[i] || *(volatile u64*)s != l->program[i] || !*(volatile u64*)(l->program[i] + 0xC68)) return false; } return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool lives(const Live* l) { if (!l || lives0(l)) return true; g_goneN.fetch_add(1, std::memory_order_relaxed); g_hurry = true; return false; }
static std::atomic<u32> g_eyeN{ 0 }, g_hoodN{ 0 }, g_suit{ 0 };  // how often a part of a costume was drawn from the list of what is seen
typedef void (*PlainFn)(u64 drawable, u64 place, u32 mask, u64 level, u16 zero, u64 material);
static void plainDraw(u64 d, u64 place, u32 mask, u64 material) { u32 b = *(u32*)(d + 0x80) & mask; if (b < 0x100 || !(b & 255)) return; ((PlainFn)*(u64*)(*(u64*)d + 0x18))(d, place, mask, 0, 0, material); }
// Right after "pick" the game looks up which triangles of the ORIGINAL mesh can be seen, and one of its two ways of drawing then draws the mesh "pick" gave by
// that list, without asking onVisible: with a suit those are any triangles at all (24 Dec: flicker). So for a suit there is no such list: drawn whole, the plain way.
static thread_local bool t_whole = false; static std::atomic<u32> g_wholeN{ 0 };
typedef u64 (*SeenFn)(u64 first, u32 pass, u32 dist); static SeenFn g_seenList;
// Whose part is being drawn: what "pick" was last asked on this thread. The game asks "pick", then for the list, then draws, one right after the other on one
// thread (27A5B30, the only place that calls the two). Until 0.12.6 the person was read behind the list itself (+0x38), but there the NEXT thing in memory
// begins, often another person's: men who share a mesh with the lead further away were drawn in the suit (24 Dec: "costum flashing on NPCs").
struct Asked { bool on = false; Row r{}; }; static thread_local Asked t_asked, t_draws;
// A freed slot may be reused by another pedestrian before the next wardrobe tick.
static bool owner661(const Row& q,u64 entry){
    if(!q.wearer)return true;
    if(!q.list || !q.person || q.index>=64 || faceDepth661)return false;
    __try{
        auto at=[](u64 a){return *(volatile const u64*)a;};
        if(at(q.wearer+DRAW)!=q.person || (at(q.person+0x150)!=q.list && at(q.person+0x158)!=q.list))return false;
        const u32 n=*(volatile const u32*)(q.list+RD_COUNT);
        if(q.index>=n || n>64 || at(q.list+RD_ENTRY)+q.index*(u64)ENTRY!=q.entry)return false;
        if(entry!=q.entry && (!q.first || entry!=q.first || at(q.list+RD_FIRST)+q.index*(u64)FIRST!=entry))return false;
        const u64 records=at(q.list+RD_REC);
        return records && *(volatile const u32*)(records+q.index*(u64)REC+16)==q.piece;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static u64 onSeen(u64 first,u32 pass,u32 dist){
    const bool whole=t_whole && t_asked.on;
    t_whole=false;t_draws.on=false;
    if(whole){
        t_asked.on=false;
        if(first)g_wholeN.fetch_add(1,std::memory_order_relaxed);
        return 0;
    }
    if(t_asked.on)t_draws=t_asked;
    t_asked.on=false;
    return g_seenList(first,pass,dist);
}
static u64 onPick(u64 e, u8 dist, u64* d, u64* m, u8* level, u8* close) {
    t_whole = t_asked.on = t_draws.on = false; u64 r = g_pick(e, dist, d, m, level, close); const Rows* t = g_live.load(std::memory_order_acquire);
    if (t && e >= t->lo && e <= t->hi) if (u64 was = *d) for (u32 i = 0; i < t->n; i++) if ((t->r[i].entry == e || t->r[i].first == e) && t->r[i].was == was) {
        if (t->r[i].first == e) g_moved.fetch_add(1, std::memory_order_relaxed);
        Row w = t->r[i];
        if(!owner661(w,e))continue;
        if(w.nano.cover){
            int phase=formation53::frame.load();
            if(phase<38 && w.first==e)break;
            if(!nanoRow(w,phase))break;
        }
        if(w.live && !lives(w.live))break; // retain the engine answer during material reload
        // A null drawable ends this request. There may be no onSeen call to consume its state.
        if(w.hide && !w.eye && !w.pick && !w.extra && !w.ours){*d=0;*close=0;break;}
        t_asked.r = w; t_asked.on = true; t_whole = !w.eye && (w.pick || w.extra || (w.plain && w.nano.frames)); if (!w.eye && (w.pick || w.hide)) { *d = w.pick; if (*d) *m = w.material, *level = 0; else *close = 0; break; }
        if (w.eye) { if (lives(w.live)) { *m = w.eye; if (w.pick) *d = w.pick, t_whole = true; } break; }
        *d = w.ours; g_drawn.fetch_add(1, std::memory_order_relaxed); if (*close) g_near.fetch_add(1, std::memory_order_relaxed); break;
    }
    return r;
}
// From close by the game does not draw what "pick" said, but a list it made of what can be seen of each part, and that list names
// the original mesh. One function draws from it (at once, on the calling thread, and keeps nothing), so it gets a list naming ours.
struct Visible { u64 next, seen, part; u32 level[2]; u64 more[4]; };  // the beginning of the game's own. It does not say whose it is
static_assert(sizeof(Visible) == 0x40);
typedef void (*VisibleFn)(const Visible* v, u64 place, u32 mask, u64 material);
static VisibleFn g_visible; static std::atomic<u32> g_seenDrawn{ 0 };
static void onVisible(const Visible* v, u64 place, u32 mask, u64 material) {
    const Asked& a = g_seenList ? t_draws : t_asked;
    if (v && a.on && (a.r.was == v->part || ((a.r.extra || a.r.plain) && a.r.ours == v->part))) {  // a head stands in the list by our mesh's name: the list was made with the first of the person's two lists, where "pick" already answered with ours
        const Row& w = a.r; if (w.eye && lives(w.live)) { g_eyeN.fetch_add(1, std::memory_order_relaxed); if (w.pick && ptr(w.pick + 0x50)) return plainDraw(w.pick, place, mask, w.eye); return g_visible(v, place, mask, w.eye); }  // his own part with a material of ours
        if (w.plain || w.hide || w.extra) {
            if(w.nano.frames && !w.pick && !w.extra && w.plain){
                formation53::Source58 now{};
                if(!lives(w.live)||!formation53::source58(w.was,now)||now!=w.nano.frames->source){
                    g_hurry=true;return;
                }
                return plainDraw(w.ours,place,mask,material);
            }
            u64 x = w.extra ? w.extra : w.ours; g_suit.fetch_add(1, std::memory_order_relaxed);
            if (w.extra) { Visible c = *v; c.part = w.ours; g_visible(&c, place, mask, material); } if (x && lives(w.live)) { if (w.extra) g_hoodN.fetch_add(1, std::memory_order_relaxed); plainDraw(x, place, mask, w.material); } return; }
        Visible c = *v; c.part = w.ours; g_seenDrawn.fetch_add(1, std::memory_order_relaxed); return g_visible(&c, place, mask, material);
    }
    g_visible(v, place, mask, material);
}
static void publish() {
    const Rows* now = g_live.load(); if (g_rows.empty()) { if (now) g_live.store(nullptr, std::memory_order_release); return; }
    if (g_rows.size()>maxRows63)g_rows.resize(maxRows63);
    if (now && now->n == g_rows.size() && !memcmp(now->r, g_rows.data(), g_rows.size() * sizeof(Row))) return;
    Rows& t = g_table[g_turn = (g_turn + 1) % 8]; t.n = (u32)g_rows.size(); t.lo = ~0ull; t.hi = 0;
    for (u32 i = 0; i < t.n; i++) { t.r[i] = g_rows[i]; const Row& w = t.r[i]; t.lo = std::min(t.lo, w.entry); t.hi = std::max(t.hi, w.entry); if (w.first) { t.lo = std::min(t.lo, w.first); t.hi = std::max(t.hi, w.first); } }
    g_live.store(&t, std::memory_order_release);
}
// A lead is not always one person: Modmee's editor hides the played one and shows a copy, and scenes may do the same. So a lead's
// choice also goes on everybody who has the very head piece it was made on (own: its number, learned from the played lead).
static u32 pieceOf(u64 ped, u32 want) {  // want, if one of the person's parts is that piece
    u64 draw=ptr(ped+DRAW);
    for(u64 off:{0x150,0x158}){
        u64 r=ptr(draw+off),rec=ptr(r+RD_REC);u32 n=get<u32>(r+RD_COUNT);
        if(!r||!rec||!n||n>64)continue;
        for(u32 i=0;i<n;++i)if(get<u32>(rec+i*(u64)REC+16)==want)return want;
    }
    return 0;
}
static u64 g_testCopy = 0;  // tests only
static bool native(u64 h, std::initializer_list<u64> a, u64* r);  // wear.h
// Somebody with a lead's head is not always that lead: companions can be made from Jason too. While the lead is played and to be seen,
// and no scene runs, there is no copy: whoever has that head then for two seconds is a person of their own, for as long as they are there.
static std::map<u64, double> g_ownPerson;
static u64 person(const Wearer& w);
// The user's companions stand on other people's models, also when they have a lead's head and body: such a one is never the lead.
static std::set<u64> g_bodies; typedef void (*GuidFn)(u64 ped, u64* out, int kind); static GuidFn g_guid;
static bool companionBody(u64 ped) { if (!g_guid || g_bodies.empty()) return false; alignas(16) u64 h[2] = {}; u64 r[2] = {}; g_guid(ped, h, 2); return (h[0] || h[1]) && native(0x6DEF2C9A2589560C, { h[0], h[1] }, r) && g_bodies.count(r[0]); }
static std::vector<u64> findCopies(const Wearer& w, u64 played, double dt) { if(formation53::own(w.look))return {}; // A shared head is not an identity.
    if (g_testCopy) return { g_testCopy };  // the game's own list of people: storage, bytes for one, how many places; which are taken
    std::vector<u64> all, o; struct { u64 at; u32 each, places, used, z; u64 y, x, taken; u32 mask; } p{}; if (!w.lead || !w.own || !rd(ptr(V.peds), &p, sizeof p)) return o;
    if (!good(p.at) || p.each < 0x40 || p.each > 0x4000 || !p.places || p.places > 16384 || !p.mask) return o;
    static std::vector<u32> tag; tag.resize(p.places); if (!rd(p.taken, tag.data(), p.places * 4ull)) return o;
    for (u32 i = 0; i < p.places && all.size() < 32; i++) if ((tag[i] & p.mask) == p.mask) if (u64 q = p.at + i * (u64)p.each; q != played && pieceOf(q, w.own) && !companionBody(q)) all.push_back(q);
    u64 h[2] = {}, r[2] = {}; bool usual = played && pieceOf(played, w.own) && native(0x6471F11FF69D8A77, {}, h) && native(0x805BFB3500369134, { h[0], h[1] }, r) && (r[0] & 0xFF) && native(0x5729033625EDA6F2, {}, r) && !(r[0] & 0xFF);
    if (usual) { for (auto i = g_ownPerson.begin(); i != g_ownPerson.end();) i = std::find(all.begin(), all.end(), i->first) == all.end() ? g_ownPerson.erase(i) : std::next(i); for (u64 q : all) g_ownPerson[q] += dt; return o; }
    for (u64 q : all) { auto f = g_ownPerson.find(q); if (f != g_ownPerson.end() && f->second >= 2) continue;
        if (o.size() < 8 && std::none_of(g_who.begin(), g_who.end(), [&](const Wearer& x) { return !x.lead && !x.player && !x.off && person(x) == q; })) o.push_back(q); }  // a head of their own was asked for
    return o;
}
static const std::vector<u64>& copiesOf(const Wearer& w) { static std::vector<u64> t; if (g_testCopy) { t = { g_testCopy }; return t; } return w.others; }
static bool cosDress(Wearer& w, u64 ped, size_t start); static bool hasCostume(const std::string& look);
// Keep the last complete skinned replacement for a briefly unavailable list.
// Never replay a row across an entity, material, original mesh or bone table change.
namespace suit65 {
struct Seen {
 Row row{};formation53::Source58 source{};
 u64 model=0,palette=0,until=0;
};
struct History {u64 person=0;std::string look;std::vector<Seen> rows;};
static std::map<std::string,History> history;
static bool stamp(const Row& q,Seen& s){
 if(!formation53::source58(q.was,s.source))return false;
 s.model=ptr(ptr(s.source[2]));s.palette=s.model?ptr(s.model+0x28):0;
 return s.model && s.palette;
}
static bool valid(const Seen& a,u64 dh,u64 now){
 const Row& q=a.row;
 if(q.person!=dh || now>a.until || !q.entry || !q.was || !q.live || !lives0(q.live))return false;
 bool found=false;
 for(u64 off:{0x150,0x158}){
    u64 r=ptr(dh+off),base=ptr(r+RD_ENTRY);
    u32 n=get<u32>(r+RD_COUNT);
    if(!r || !base || n>64 || q.entry<base || (q.entry-base)%ENTRY || (q.entry-base)/ENTRY>=n)continue;
    for(int k:SLOT)if(ptr(q.entry+k)==q.was)found=true;
 }
 if(!found)return false;
 Seen b{};return stamp(q,b) && b.source==a.source && b.model==a.model && b.palette==a.palette;
}
static void keep(const Wearer& w,u64 dh,size_t start,u64 now){
 auto& h=history[w.who];
 if(h.person!=dh || h.look!=w.look)h={dh,w.look,{}};
 std::vector<Seen> next;
 const auto end=g_rows.size();
 for(size_t i=start;i<end;i++){
    auto& row=g_rows[i];if(row.person!=dh || !row.live || row.eye || row.extra)continue;
    Seen a{};if(!stamp(row,a))continue;
    a.row=row;a.until=now+1250;next.push_back(a);
 }
 auto from=g_rows.begin()+start;
 std::vector<Row> reuse;
 for(auto& a:h.rows){
    auto& q=a.row;
    if(std::any_of(from,g_rows.end(),[&](const Row& x){return x.entry==q.entry && x.was==q.was;}))continue;
    if(!valid(a,dh,now))continue;
    if(q.first && std::none_of(std::begin(SLOT),std::end(SLOT),[&](int k){return ptr(q.first+k)==q.was;}))q.first=0;
    reuse.push_back(q);next.push_back(a);
 }
 if(!reuse.empty() && (end>start || std::any_of(reuse.begin(),reuse.end(),[](const Row& q){return q.pick && q.plain && !q.nano.helmet;})))
    g_rows.insert(g_rows.end(),reuse.begin(),reuse.end());
 h.rows.swap(next);
}
}
static int dress(Wearer& w, u64 ped) {
    // Closed helmets have their own complete mesh. Do not run legacy face cloning or eyesOnly.
    if((w.lead && formation53::own(w.look)) || (!w.lead && formation53::squad(w.look))){
        const size_t start=g_rows.size();const u64 dh=ptr(ped+DRAW);
        if(!dh || (w.lead && !pieceOf(ped,0x1FFA54DC)) || !cosDress(w,ped,start))g_rows.resize(start);
        if(!w.lead && dh)suit65::keep(w,dh,start,GetTickCount64());
        return int(g_rows.size()-start);
    }
    static std::vector<std::array<u64, 2>> swaps; swaps.clear();  // the game's body pictures and ours, those of this look that are loaded
    for (auto& p : g_paint) if (p.like && p.look == w.look && readyKey(p.color) == 1) if (u64 a = F.find(p.like), b = F.find(p.color); a && b && a != b) swaps.push_back({ a, b });
    auto& seen = g_seen[w.look]; u64 dh = ptr(ped + DRAW), before = 0; int parts = 0; u32 module = get<u32>(V.dwd + 8); static std::vector<u32> held;
    static std::vector<std::pair<u64, std::string>> later; later.clear(); size_t start = g_rows.size(); bool skin = false;  // painted at the end: a lead's choice is only for the lead whose head it was made on
    for (u64 o : { 0x158, 0x150 }) {
        u64 r = ptr(dh + o), en = ptr(r + RD_ENTRY), fi = ptr(r + RD_FIRST), rec = ptr(r + RD_REC); u32 n = get<u32>(r + RD_COUNT); if (!r || r == before || !en || !n || n > 64) continue;
        before = r;
        for (u32 i = 0; i < n; i++) for (int k = 0; k < 3; k++) {
            u64 e = en + i * (u64)ENTRY, a = e + SLOT[k], d = ptr(a); if (!d) continue;
            if (!swaps.empty()) later.emplace_back(a, "");
            auto s = seen.find(d); u64 lod = ptr(d + 0x50), cpu = firstMesh(d);
            if (s == seen.end() || s->second.lod != lod || s->second.cpu != cpu || (!s->second.c.ours && ++s->second.looks > 25)) {  // (a head being reshaped by Modmee may fit a little later)
                if (seen.size() > 2000) seen.clear(); s = seen.insert_or_assign(d, Seen{ lod, cpu, clone(d, w.look) }).first; }
            const Copy& c = s->second.c; if (!c.ours) continue;
            u32 slot = rec ? get<u32>(rec + i * (u64)REC + RECOBJ[k]) & 0x3FFFFF : 0;  // the original stays loaded while our copy borrows from it
            if (slot && slot != 0x3FFFFF && std::find(held.begin(), held.end(), slot) == held.end() && held.size() < 256) { F.hold(module, slot, 2); held.push_back(slot); }
            { u64 f = fi ? fi + i * (u64)FIRST : 0; Row q{}; q.entry = e; q.was = d; q.ours = c.ours; q.person = dh; q.first = f && ptr(f + SLOT[k]) == d ? f : 0; g_rows.push_back(q); } parts++; if (c.kind == "skin" || c.kind == "face" || c.kind == "open") { skin = true; if (u32 own = rec ? get<u32>(rec + i * (u64)REC + 16) : 0) w.own = own; } later.emplace_back(a, c.kind);
        }
    }

    if (w.lead && !skin) { g_rows.resize(start); return 0; }
    for (auto& [a, kind] : later) if (kind.empty()) paintLike(w, a, swaps); else paint(w, a, kind);
    if (hasCostume(w.look) && !cosDress(w, ped, start)) { g_rows.resize(start); return 0; }  // no tucked head without its mask
    return parts;
}
static void unpaint(Wearer& w, u64 ped) {  // only materials the person still has: others are gone
    u64 dh = ptr(ped + DRAW);
    for (u64 o : { 0x158, 0x150 }) { u64 r = ptr(dh + o), en = ptr(r + RD_ENTRY); u32 n = get<u32>(r + RD_COUNT); if (!en || n > 64) continue;
        for (u32 i = 0; i < n; i++) for (int k = 0; k < 3; k++) for (u64 own = ptr(en + i * (u64)ENTRY + SLOT[k] + 8), m = 0; own && m < std::min<u32>(get<u16>(own + 0x18), 8); m++) { u64 s = ptr(ptr(own + 0x10) + m * 8), v = ptr(s + 0x10);
            for (auto& x : w.skins) if (s && x.shader == s && get<u64>(v + x.slot * 8ull) == (OURS | x.ours)) F.setSlot(s, x.slot, 0, OURS | x.was, x.was); } }
}
// For people who make characters: with a file companion-parts\\export.txt the head pieces of whoever is played are written once to
// companion-parts\\export, so that everyone starts from their own copy of the game. File: "MCX1", length and bytes of the points, length and
// bytes of the triangles. Only what is above the shoulders, and only read, never changed.
static void exportHead() {
    std::wstring go = g_dir + L"export.txt"; if (GetFileAttributesW(go.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    u64 r = ptr(ptr(ptr(V.player) + DRAW) + 0x150), en = ptr(r + RD_ENTRY), rec = ptr(r + RD_REC); u32 n = get<u32>(r + RD_COUNT); if (!r || !en || !rec || !n || n > 64) return;
    CreateDirectoryW((g_dir + L"export").c_str(), nullptr); int files = 0; static const char* FAR_[3] = { "near", "middle", "far" };
    for (u32 i = 0; i < n; i++) for (int k = 0; k < 3; k++) {
        u64 lod = ptr(ptr(en + i * (u64)ENTRY + SLOT[k]) + 0x50), ml = ptr(lod); u32 nm = get<u16>(lod + 8), part = 0; if (!ml || nm > 16) continue;
        for (u32 m = 0; m < nm; m++) { u64 mo = ptr(ml + m * 8ull), gl = ptr(mo + 8); u32 ng = get<u16>(mo + 0x10); if (!gl || ng > 32) continue;
            for (u32 g = 0; g < ng; g++, part++) {
                u64 geo = ptr(gl + g * 8ull); Buf v = buf(ptr(geo + 8)), t = buf(ptr(ptr(geo + 0x40))); std::vector<u8> a, b; u32 head[25]; if ((v.stride & 0xFFF) != 4 || !v.n || v.n > (4u << 20) || !rd(v.cpu, head, 100) || head[0] != 0x4042) continue;
                a.resize(v.n * 4ull); if (!rd(v.cpu, a.data(), a.size())) continue; auto u = [&](size_t x) { u32 q; memcpy(&q, &a[x], 4); return q; }; auto f = [&](size_t x) { float q; memcpy(&q, &a[x], 4); return q; };
                u32 first = 0xFFFFFFFF; for (int s = 1; s < 23; s++) if (u32 x = u(s * 4)) if (u32 o = (x >> 8) * 2; o > 0x80) first = std::min(first, o); u32 mode = u(0x6C); if (first > a.size() || mode > 2) continue; u32 np = (first - 0x80) / 8; if (np < 20) continue;
                float low = 1e9f; for (u32 p = 0; p < np; p++) { u16 w[4]; memcpy(w, &a[0x80 + p * 8ull], 8); low = std::min(low, mode == 2 ? f(0x68) + w[3] * f(0x78) : f(0x60) + u32(w[1] << 8 | (w[0] & 255)) * f(0x70)); } if (low < .4f) continue;  // up is the first number, or the last
                u16 c0; u32 c[3]; if (!rd(t.cpu, c, 12)) continue; c0 = (u16)c[0]; size_t len = 12 + c0 * 16ull + c[1] * 4ull + c[2] * 2ull; if (!c0 || c0 > 20000 || len > (32u << 20)) continue; b.resize(len); if (!rd(t.cpu, b.data(), len)) continue;
                char name[80]; sprintf_s(name, "export\\%08x_%s_%u.mesh", get<u32>(rec + i * (u64)REC + 16), FAR_[k], part); FILE* o = nullptr; std::string nm2 = name; if (_wfopen_s(&o, (g_dir + std::wstring(nm2.begin(), nm2.end())).c_str(), L"wb") || !o) continue;
                u32 la = (u32)a.size(), lb = (u32)b.size(); fwrite("MCX1", 1, 4, o); fwrite(&la, 4, 1, o); fwrite(a.data(), 1, la, o); fwrite(&lb, 4, 1, o); fwrite(b.data(), 1, lb, o); files += !fclose(o);
            } }
    }
    if (files) { DeleteFileW(go.c_str()); say("export: %d pieces of the played head written to companion-parts\\export", files); }
}
// ---- Hair of single strands: brows, lashes, beards, hairstyles. The game draws it apart from the meshes. Each such hair names a shared
// record of distances, and is left out beyond the one in its second number. A hidden hair names a copy of its record in which that is below zero.
struct Hidden { u64 was, ours; bool still; }; static std::map<u32, Hidden> g_hidden; static std::map<u64, u64> g_never;  // by the hair's number; by the game's record
static u64 hairOf(u32 number) {
    u64 age = ptr(V.hairAge), all = ptr(V.hairs), i = number & 0xFFFF; if (number == ~0u || !age || !all || ((get<u32>(age + i * 4) ^ number) & 0xFF0000)) return 0; u64 h = ptr(all + i * 8); return h & 7 ? 0 : h;
}
static bool costumeKeeps(const std::string& look, u32 piece);
static void hideOn(u64 ped, const std::string& look, bool lead) {
    if(formation53::own(look) && formation53::frame.load()<38)return;
    bool all = hasCostume(look); if (!g_canHide || (!all && std::none_of(g_hides.begin(), g_hides.end(), [&](Hide& h) { return h.look == look && (lead || !h.lead); }))) return;
    u64 r = ptr(ptr(ped + DRAW) + 0x150), rec = ptr(r + RD_REC), lists = ptr(r + 0xE0); u32 n = get<u32>(r + RD_COUNT); if (!r || !rec || !lists || n > 64) return;
    for (u32 i = 0; i < n; i++) {
        if (!(get<u32>(r + 0x384 + (i >> 5) * 4) >> (i & 31) & 1)) continue; u32 piece = get<u32>(rec + i * (u64)REC + 16); if (all ? costumeKeeps(look, piece) : std::none_of(g_hides.begin(), g_hides.end(), [&](Hide& h) { return h.look == look && h.piece == piece && (lead || !h.lead); }) || (lead && pickedByPlayer(look, piece))) continue;  // under a hood every strand is hidden but those the costume keeps
        u64 l = ptr(lists + i * 16ull); u32 k = get<u16>(lists + i * 16ull + 8); if (!l || k > 64) continue;
        for (u32 q = 0; q < k; q++) {
            u32 number = get<u32>(l + q * 4ull); u64 h = hairOf(number), now = ptr(h + 0x1B8); if (!h || !now) continue;
            auto f = g_hidden.find(number); if (f != g_hidden.end() && now == f->second.ours) { f->second.still = true; continue; }
            u64& c = g_never[now]; if (!c) { u8* m = keep(0x80); if (!m || !rd(now, m, 0x64)) { g_never.erase(now); continue; } float never = -1; memcpy(m + 4, &never, 4); c = (u64)m; }
            if (swap8(h + 0x1B8, now, c)) g_hidden[number] = { now, c, true };
        }
    }
}
static void showAgain() {  // what nobody hides any more
    for (auto i = g_hidden.begin(); i != g_hidden.end();) { if (i->second.still) { i->second.still = false; ++i; continue; } if (u64 h = hairOf(i->first)) swap8(h + 0x1B8, i->second.ours, i->second.was); i = g_hidden.erase(i); }
}
#include "costume.h"
static bool hasCostume(const std::string& look) { return costumeOf(look) != nullptr; }
static bool costumeKeeps(const std::string& look, u32 piece) { Costume* c = costumeOf(look); return c && in(c->keep, piece); }
static void windTick(double dt) {  // the faster the lead goes, the more the cape flies; in a car only a breeze
    if (std::none_of(g_who.begin(), g_who.end(), [](Wearer& w) { return !w.off && hasCostume(w.look); })) return; u64 h[2] = {}, r[2] = {}; double v = 0;
    if (native(0x6471F11FF69D8A77, {}, h) && !(native(0xE2DA35F466854298, { h[0], h[1], 0 }, r) && (r[0] & 0xFF)) && native(0x5ACC207E04945AEF, { h[0], h[1] }, r)) { float f; memcpy(&f, r, 4); if (f >= 0 && f < 200) v = f; } breezeTick(dt, v);
}
static void headsTick(double dt) {
    g_at = "a head"; g_rows.clear(); still(); lists(); static double look = 0; if ((look += dt) > 1) { look = 0; tryFile(); exportHead(); }
    for (auto& w : g_who) if (w.lead) { u64 played = ptr(V.player); w.here = good(played) && w.own && pieceOf(played, w.own); auto now = findCopies(w, good(played) ? played : 0, dt); for (u64 c : w.others) if (std::find(now.begin(), now.end(), c) == now.end()) unpaint(w, c); w.others = now; }  // first: before anybody else is dressed
    for (size_t i = 0; i < g_who.size();) {
        Wearer& w = g_who[i]; u64 ped = person(w); if (!good(ped) || !ptr(ped + DRAW)) ped = 0;
        if (w.off) { if (ped) unpaint(w, ped); for (u64 c : copiesOf(w)) unpaint(w, c); suit65::history.erase(w.who);tell("head off " + w.who); g_who.erase(g_who.begin() + i); continue; }
        if (!ped) { if ((w.gone += dt) > (!w.lead && formation53::squad(w.look) && !person(w) ? .75 : 10.)) { suit65::history.erase(w.who);tell("head gone " + w.who); g_who.erase(g_who.begin() + i); continue; } i++; continue; }
        w.gone = 0; int n = dress(w, ped), k = 0; if (n) hideOn(ped, w.look, w.lead); for (u64 c : copiesOf(w)) if (int m = dress(w, c)) n += m, k++, hideOn(c, w.look, w.lead);
        if (k != w.copies) { w.copies = k; w.told = false; w.on = 0; w.drawn = g_drawn; w.close = g_near; w.seen = g_seenDrawn; w.moved = g_moved; w.faces = g_faces; say("head %s: also on %d other of the same person", w.look.c_str(), k); }
        if (w.parts < 0 || (n > 0) != (w.parts > 0)) { tell((n ? "head on " : "head waits ") + w.who + " " + w.look + " " + std::to_string(n)); w.drawn = g_drawn; w.close = g_near; w.seen = g_seenDrawn; w.moved = g_moved; w.faces = g_faces; w.on = 0; }
        w.parts = n; if (n && !w.told && (w.on += dt) > 3) { w.told = true; say("head %s: %d parts, drawn %u times in 3 seconds, %u of them from close by, %u from the list of what is seen, asked %u times for the face's movement, %u faces ours (%u lists of zeros, begun again %u times)", w.look.c_str(), n, g_drawn - w.drawn, g_near - w.close, g_seenDrawn - w.seen, g_moved - w.moved, g_faces - w.faces, g_stills.load(), g_again.load()); }
        i++;
    }
    if (!g_costumes.empty()) { banksTick(); windTick(dt); cosCount(dt); clothSay(dt); }
    showAgain(); publish();
    bool head=false,body=false;
    for(const auto& row:g_rows)if(row.nano.cover && (row.nano.frames || formation53::request.load()<0)){
        if(row.extra || row.nano.helmet)head=true;else if(row.plain && row.pick)body=true;
    }
    int available=head && body;
    if(formation53::ready.exchange(available)!=available && available && formation53::request.load()>=0)
        say("Aegis V6.6.1: %u steps, band %d, formation %.2f MiB, costume buffers %.2f MiB (%zu), reused %.2f MiB (%zu), excluding textures and driver overhead",unsigned(formation53::steps),formation53::bandSteps,formation53::bytes/1048576.,g_cosBytes/1048576.,g_newBuf,g_reuseBytes/1048576.,g_sharedBuf);
}

#include "wear.h"
// ---- Asked for by the companions
static bool hasHead(const std::string& look) { return hasCostume(look) || std::any_of(g_points.begin(), g_points.end(), [&](Points& x) { return x.look == look; }); }
static bool canHeads() { return g_pick && g_visible && g_face; }
// ---- The leads' own choice: Jason and Lucia each keep a modded character until another is chosen. Kept in companion-parts\chosen.txt.
static std::map<std::string, std::string> g_choice; static double g_saveIn = -1;
// A suit that has never been worn for 25 seconds leaves a note on the disk before it is drawn for the first time (24 Dec: one made the whole computer stand still).
// Is the note still there when the game is started, the game or the computer stopped with it on: then it is not put on by itself again. "worn.txt": those that went well,
// each with a mark of its file, so that a suit that was changed counts as new. Choosing it by hand is always possible.
static double g_trying = 0; static std::string g_tried; static std::set<std::string> g_wornWell; static bool g_wornRead = false;
static bool safeFile(const wchar_t* name, const std::string& t) {  // on the disk before it returns, not only in the computer's memory
    HANDLE h = CreateFileW((g_dir + name).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = 0; bool ok = WriteFile(h, t.data(), (DWORD)t.size(), &n, nullptr) && n == t.size(); FlushFileBuffers(h); CloseHandle(h); return ok;
}
static std::string suitName(const std::string& look) { Costume* c = costumeOf(look); if (!c) return ""; char b[64]; sprintf_s(b, " %016llx", mark((u8*)c->v.data(), c->v.size() * sizeof(CosVert)) ^ mark((u8*)c->t.data(), c->t.size() * 2) ^ (c->cloth ? 0xC1074ull : 0)); return look + b; }
static void readWorn() {
    if (g_wornRead) return; g_wornRead = true; std::vector<u8> d; if (!file("worn.txt", d)) return; std::string l; for (u8 x : d) if (x == '\n') { if (l.size() > 17) g_wornWell.insert(l); l.clear(); } else if (x != '\r') l += (char)x;
}
static void trying(const std::string& look) {  // called before it is drawn
    std::string n = suitName(look); readWorn(); if (g_trying > 0) DeleteFileW((g_dir + L"trying suit.txt").c_str()); g_trying = 0; if (n.empty() || g_wornWell.count(n)) return;
    if (safeFile(L"trying suit.txt", n + "\n")) { g_tried = n; g_trying = 25; }
}
static void tryingTick(double dt) {
    if (g_trying <= 0 || (g_trying -= dt) > 0) return; g_wornWell.insert(g_tried); std::string t; for (auto& x : g_wornWell) t += x + "\n"; safeFile(L"worn.txt", t); DeleteFileW((g_dir + L"trying suit.txt").c_str()); say("%s: worn for 25 seconds, all is well", g_tried.substr(0, g_tried.find(' ')).c_str());
}
static bool stoppedWith() {  // at the start: is there a note from last time?
    std::vector<u8> d; if (!file("trying suit.txt", d)) return false; std::string s(d.begin(), d.end()), look = s.substr(0, s.find(' ')); DeleteFileW((g_dir + L"trying suit.txt").c_str()); bool any = false;
    for (auto i = g_choice.begin(); i != g_choice.end();) if (i->second == look) i = g_choice.erase(i), any = true; else ++i;
    say("%s: the game or the computer stopped within 25 seconds after it was put on for the first time. It is not put on by itself now", look.c_str()); return any;
}
static void wearLead(const std::string& lead, const std::string& look) {
    if (look.empty() || hasCostume(look)) trying(look);
    for (auto& x : g_who) if (x.who == lead && !x.off) { if (x.look == look) return; x.off = true; }
    if (!look.empty() && g_who.size() < 32) { Wearer w; w.who = lead; w.look = look; w.player = w.lead = true; w.own = lead == "lucia" ? 0x144E6EE3 : 0x1FFA54DC; g_who.push_back(w); }  // (own: the head piece of each, so that the one who is not played is known too)
}
static bool allowed(const std::string& lead, const std::string& look) { const auto& c = character(look); return hasHead(look) && (c.whose == lead || c.whose == "anyone"); }
static void readChoice() {
    std::vector<u8> d; if (!file("chosen.txt", d)) return; std::string s(d.begin(), d.end()); char a[16], b[48]; const char* p = s.c_str(); int n = 0;
    while (sscanf_s(p, "%15s %47s%n", a, 16, b, 48, &n) == 2) { p += n; std::string lead = a, look = b; if ((lead == "jason" || lead == "lucia") && plain(look) && allowed(lead, look)) g_choice[lead] = look; }
}
static bool saveChoice() {  // written beside, then exchanged: never half a file
    std::string t; for (auto& [a, b] : g_choice) t += a + " " + b + "\r\n"; std::wstring to = g_dir + L"chosen.txt", tmp = to + L".new"; if (t.empty()) return DeleteFileW(to.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
    FILE* f = nullptr; if (_wfopen_s(&f, tmp.c_str(), L"wb") || !f) return false; bool ok = fwrite(t.data(), 1, t.size(), f) == t.size(); ok &= !fclose(f); return ok && MoveFileExW(tmp.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING);
}
// "companion_parts:characters": "<jason's look or -> <lucia's look or -> <1 heads can be put on, 0 not>|look;whose;name|look;whose;name ..."
static void tellCharacters() {
    auto of = [](const char* l) { auto f = g_choice.find(l); return f == g_choice.end() ? std::string("-") : f->second; };
    std::string s = "\"" + of("jason") + " " + of("lucia") + " " + (canHeads() && !g_broken ? "1" : "0"); for (auto& c : g_characters) if (c.look!="aegisonyx" && c.look!="aegispolar" && c.look!="aegisruby" && c.look!="aegisclassic" && c.whose != "companion" && hasHead(c.look) && s.size() < 12000) s += "|" + c.look + ";" + c.whose + ";" + c.name; s += "\"";
    H->emit_event(H->ctx, { "companion_parts:characters", 26 }, { s.data(), s.size() }, VISE_EVENT_EMIT_EXCLUDE_SELF);
}
static void people();  // people.h
static void VISE_CALL onChoose(void*, vise_str_view_t, vise_str_view_t p) {  // "<jason or lucia> <look, or off>"
    char t[96], who[16] = "", look[48] = ""; if (g_broken || p.len < 2 || p.len - 2 >= sizeof t || p.data[0] != '"') return;
    memcpy(t, p.data + 1, p.len - 2); t[p.len - 2] = 0; if (sscanf_s(t, "%15s %47s", who, 16, look, 48) != 2) return; std::string lead = who, l = look; if (lead != "jason" && lead != "lucia") return;
    people(); hairChosen(); if (l == "off") { g_choice.erase(lead); wearLead(lead, ""); }
    else { if (!canHeads()) return tell("stopped: the game's choice of what to draw could not be joined"); if (!plain(l) || !hasHead(l)) return tell("head unknown " + (plain(l) ? l : std::string("?"))); if (!allowed(lead, l)) return tell("head waits " + lead + " " + l + " 0"); g_choice[lead] = l; wearLead(lead, l); }
    g_saveIn = 1; tellCharacters();
}
static void VISE_CALL onHead(void*, vise_str_view_t, vise_str_view_t p) {
    char t[128], who[40] = "", look[48] = ""; if (g_broken || p.len < 2 || p.len - 2 >= sizeof t || p.data[0] != '"') return;
    memcpy(t, p.data + 1, p.len - 2); t[p.len - 2] = 0; char role[12]{};
    const int fields=sscanf_s(t,"%39s %47s %11s",who,40,look,48,role,12);
    if(fields<2)return;
    Wearer w; w.who = who; w.look = look; w.player = w.who == "player";
    if (!w.player && !personOf(who, w.h)) return;
    w.rival=!w.player && fields==3 && !strcmp(role,"rival") && formation53::squad(w.look);
    auto f = std::find_if(g_who.begin(), g_who.end(), [&](Wearer& x) { return x.who == w.who && !x.off; });
    if (f != g_who.end()) { if (f->look == w.look) {
        if(f->rival!=w.rival){f->rival=w.rival;suit65::history.erase(w.who);g_hurry=true;}
        return;
    } f->off = true; }
    if (w.look == "off") return;
    if (!g_pick || !g_visible || !g_face) return tell("stopped: the game's choice of what to draw could not be joined");
    if (!hasHead(w.look)) return tell("head unknown " + w.look);
    if (g_who.size() < 32) {g_who.push_back(w);g_hurry=true;}
}
static void VISE_CALL onAsk(void*, vise_str_view_t, vise_str_view_t) { tell(g_broken ? "stopped" : "here"); if (!g_broken) people(); tellCharacters(); }
#include "hair.h"
#include "people.h"
static double g_wait = 0, g_world = 0;
static void letGo() {  // the loading screen is there: nothing of the game's store of pictures stays in our hands
    g_at = "giving the pictures back"; g_world = 0; g_hurry = false;
    for (auto& w : g_who) { if (u64 p = person(w); p && ptr(p + DRAW)) unpaint(w, p); w.skins.clear(); }
    g_rows.clear(); suit65::history.clear(); publish(); cosForget();
    if (auto& o = g_ownPrints; o.mem) { if (ptr(V.prints) == o.t && ptr(o.t + 0x10) == o.mem) { swap4(o.t + 8, o.m, o.n); swap8(o.t + 0x10, o.mem, o.rows); if (o.cap < o.m) swap4(o.t + 0xC, o.m, o.cap); } o = {}; }  // shorter first, then the shorter table
    size_t n = g_picRefs.size(); auto b = std::move(g_bound); auto k = std::move(g_picRefs); g_bound.clear(); g_picRefs.clear();  // never twice, whatever happens
    for (u64 x : b) F.level(x, 3, 4); for (u64 x : k) F.release(x, 1);
    for (auto& p : g_pics) if (p.state >= 0) p.state = 0, p.mounted = false, p.looks = 0;
    for (auto& p : g_put) if (p.state == 1) p.state = 0;  // looked for in the list again
    g_leaves = 0; say("load: %u pictures given back", (u32)n);
}
static bool loadScreen() { u64 r[2] = {}; return native(0x6F9A64F38E2B40A7, {}, r) && (r[0] & 0xFF); }
static void loadTick(double) { static bool on = false; bool now = loadScreen(); if (now && !on) hairNew(); if (now && (!g_picRefs.empty() || !g_bound.empty() || g_ownPrints.mem)) letGo(); if (now) g_world = 0; on = now; }
static void work(double dt) {
    if (!ptr(ptr(V.player) + DRAW)) { g_world = 0; hairNew(); g_rows.clear(); publish(); formation53::ready=0; return; }  // nobody is played: the game is loading
    if ((g_world += dt) < 10) return;
    static double cloth = 0; cloth -= dt; if (cloth <= 0) { cloth = 1; clothesTick(); }
    static bool begun = false; if (!begun) { begun = true; if (stoppedWith()) g_saveIn = 1; if (canHeads()) for (auto& [a, b] : g_choice) wearLead(a, b); }
    if (g_saveIn > 0 && (g_saveIn -= dt) <= 0 && !saveChoice()) say("the choice of character could not be kept: chosen.txt cannot be written");
    tryingTick(dt); headsTick(dt); wearTick(dt); hairTick(dt);
}
static bool tryRun(void (*f)(double), double dt) { __try { f(dt); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static void VISE_CALL onTick(void*, double dt) {
    if (g_broken) return; if (!tryRun(loadTick, dt)) { g_broken = true; g_live = nullptr; tell("stopped until the game is started again: something was not where it was expected"); say("it happened in: %s", g_at); return; }
    nanoFrame();windFrame(); if ((g_wait += dt) < 0.2 && !g_hurry.load()) return; g_hurry = false;
    double d = g_wait; g_wait = 0; if (tryRun(work, d)) return;
    g_broken = true; g_live = nullptr; tell("stopped until the game is started again: something was not where it was expected"); say("it happened in: %s", g_at);
}
static bool build() {
    u8 h[0x400]; if (!rd(G, h, sizeof h) || h[0] != 'M' || h[1] != 'Z') return false;
    u32 pe = *(u32*)(h + 0x3C); return pe < 0x300 && *(u32*)(h + pe + 8) == BUILD_STAMP;
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || host->abi_major != 1 || host->abi_minor < 3 || host->size < offsetof(vise_host_api_v1, register_script)) return VISE_ERR_ABI_MISMATCH;
    H = host; memset(info, 0, sizeof *info); info->size = sizeof *info; info->abi_major = 1; info->abi_minor = 6;
    info->name = { "Modded Characters framework", 27 }; info->version = { "0.17", 4 }; info->author = { "The Plug", 8 };
    vise_target_image_info_v1 im{}; im.size = sizeof im; if (host->target_image(host->ctx, &im) == VISE_OK) G = im.base_address;
    if (!G || !build()) { say("not started: this game build does not match"); return VISE_OK; }
    if (const char* w = locate()) { say("not started: not found in the game: %s", w); return VISE_OK; } say("Aegis V6.8.1: movement-driven cloth, gold shoulders and crimson boots"); locateMaterials(); if (!g_matMake) say("real metal: not on this game build");
    wchar_t p[1024]; HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&build, &self);
    GetModuleFileNameW(self, p, 1024); g_dir = p; g_dir.resize(g_dir.find_last_of(L"\\/") + 1); g_dir += L"companion-parts\\";
    std::string why; bool list = readList(why); if (!list) why.clear();  // list.txt is only needed for clothes and older heads
    if (!readCharacters(why) && !list) say("no characters yet: put their folders into companion-parts\\characters");
    if (!why.empty()) say("not understood: %s", why.c_str());
    if (starts(G + 0x002A6520, "4156 56 57 53 4883ec38 c5f857c0 4889d6")) g_guid = (GuidFn)(G + 0x002A6520); people(); readChoice(); readStyled(); locateWear(); std::string bad; readWear(words(text("list.txt")), bad); if (!bad.empty()) say("not understood:%s", bad.c_str()); if (g_noWear) say("no dressing: not found in the game: %s", g_noWear);
    static const u8 PICK[] = { 0x56, 0x57, 0x53, 0x48, 0x8B, 0x44, 0x24, 0x48, 0x4C, 0x8B, 0x54, 0x24, 0x40, 0x84, 0xD2, 0x74 }; static vise_handle_t hook;
    if (host->abi_minor >= 6 && host->size >= offsetof(vise_host_api_v1, register_hook) + sizeof(void*) && host->register_hook) {
        vise_hook_desc_v1 d{}; d.size = sizeof d; d.target_rva = 0x2A8970; d.detour = (void*)onPick; d.original = (void**)&g_pick; d.expected = PICK; d.expected_len = sizeof PICK;
        vise_status_t r = host->register_hook(host->ctx, &d, &hook); if (r != VISE_OK) g_pick = nullptr;
        static const u8 SEEN[] = { 0x48, 0x83, 0xEC, 0x58, 0x48, 0x89, 0xC8, 0x48, 0x8B, 0x49, 0x10, 0x44, 0x0F, 0xB6, 0x50, 0x18 }; static vise_handle_t hook2;
        d.target_rva = 0x4E3FAB0; d.detour = (void*)onVisible; d.original = (void**)&g_visible; d.expected = SEEN; d.expected_len = sizeof SEEN;
        if (r == VISE_OK) { r = host->register_hook(host->ctx, &d, &hook2); if (r != VISE_OK) g_visible = nullptr; }
        static const u8 FACE[] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B }; static vise_handle_t hook3;
        d.target_rva = 0x2A8730; d.detour = (void*)onFace; d.original = (void**)&g_face; d.expected = FACE; d.expected_len = sizeof FACE;
        if (r == VISE_OK) { r = host->register_hook(host->ctx, &d, &hook3); if (r != VISE_OK) g_face = nullptr; }
        static const u8 LIST[] = { 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0x44, 0x89, 0xC1, 0x44, 0x89, 0xC3 }; static vise_handle_t hook4;
        d.target_rva = 0x27A6230; d.detour = (void*)onSeen; d.original = (void**)&g_seenList; d.expected = LIST; d.expected_len = sizeof LIST;
        if (r == VISE_OK && host->register_hook(host->ctx, &d, &hook4) != VISE_OK) { g_seenList = nullptr; say("suits: the list of what is seen cannot be left out, they may flicker"); }
        say(r == VISE_OK ? "heads: ready" : "heads: not possible (%d)", (int)r);
    } else say("heads: not possible, VISE is too old");
    vise_handle_t h; vise_status_t s = host->subscribe_event(host->ctx, { "companion_parts:head", 20 }, onHead, nullptr, &h);
    if (s == VISE_OK) s = host->subscribe_event(host->ctx, { "companion_parts:wear", 20 }, onWear, nullptr, &h);
    if (s == VISE_OK) s = host->subscribe_event(host->ctx, { "companion_parts:ask", 19 }, onAsk, nullptr, &h);
    if (s == VISE_OK) s = host->subscribe_event(host->ctx, { "companion_parts:choose", 22 }, onChoose, nullptr, &h);
    if (s == VISE_OK) s = host->register_tick(host->ctx, onTick, nullptr, &h);
    if (s == VISE_OK) say("started: %u characters, %u pieces of clothing, %u head files, %u picture files", (u32)g_characters.size(), (u32)g_cloth.size(), (u32)g_points.size(), (u32)g_pics.size());
    return s;
}
#ifdef PARTS_TEST
#include "test.h"
#endif
