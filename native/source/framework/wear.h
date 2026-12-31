// SPDX-License-Identifier: GPL-3.0-or-later
// Clothes for a companion: our pieces join the game's list of clothes, and one person is dressed in them.
// A new piece is a copy of one of the game's own ("like"), with our meshes. The game only finds meshes by names it knows, so ours
// are served under the name of a spare cutscene piece nobody in the list uses (companion-parts\hosts.txt). In memory only:
// after a restart everything is the game's again. Learned from Modmee's local_garment.inc and trial_stream.inc (its "add a new item").
// Somebody is only ever undressed into a whole look with its clothes: if an "always" piece is refused, they keep what they wear.
struct Put { u32 kit = 0, like = 0; std::string look, dir, stem, part; std::vector<u64> from; bool always = false; int state = 0; double said = 0; };  // 1 in the list, -1 not possible
struct Host { std::string stem; u64 n[3] = {}; bool used = false; };
struct Bare { std::string look; u32 h = 0; bool must = false; };  // the body under the clothes
static std::vector<Put> g_put; static std::vector<Host> g_hosts; static std::vector<Bare> g_bare;
static const u32 BASE = 0x44E21C90; static const char* const LOD3[3] = { "", "+hi", "+lo" };
static u64 pairOf(u32 h) { return (u64)BASE << 32 | h; }
static struct { u64 reader = 0x07BC7FC0, readerKind = 0x0631CDD0, handles = 0x0ABCC598, bits = 0x0ABCC5B0, objA = 0x0655B740, objC = 0x0655B780, tags = 0x078A94D8, outfitLock = 0x07895AB8; } W;
static struct {
    u64 (*store)(u32); u32* (*index)(u32, u32*, u32); u8 (*loaded)(u32); void (*setHandle)(u32*, u32); void (*setKind)(u32, u8);
    u64 (*piece)(u32, u32, u32); void (*allow)(u64); u64 (*outfit)(u32); bool (*request)(u32, i32, const u64*, const u64*);
} D;
static const struct { u32 at; const char* starts; void** to; const char* name; } WSITES[] = {
    { 0x055AEC90, "81f9ff000000740f4863c1488d15", (void**)&D.store, "store" }, { 0x04D9EDB0, "", (void**)&D.index, "number" }, { 0x04E51F40, "", (void**)&D.loaded, "loaded" },
    { 0x05561790, "", (void**)&D.setHandle, "file of a piece" }, { 0x055AEC40, "", (void**)&D.setKind, "kind of a file" },
    { 0x03E49960, "565753 4883ec20 89d6 89ca 4489c3", (void**)&D.piece, "piece" }, { 0x02776A40, "4157 4156 56 57 53 4883ec20 488b058e2a1305", (void**)&D.allow, "allow" },
    { 0x02772490, "0fb7c1 3b053b101305 7321 c1e007 488d", (void**)&D.outfit, "outfit" }, { 0x027993D0, "4156 56 57 53 4881ec98000000 89ce 488d", (void**)&D.request, "outfit request" } };
static const char* g_noWear = nullptr;  // clothes not possible in this game: what is missing
static void locateWear() {
    for (auto& s : WSITES) { u64 a = G + s.at; if (!get<u8>(a) || !starts(a, s.starts)) { g_noWear = s.name; return; } *s.to = (void*)a; }
    for (u64* p = (u64*)&W; p < (u64*)(&W + 1); p++) *p += G;
}
static bool quick(u64 a, void* o, size_t n) { if (!good(a)) return false; __try { memcpy(o, (void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
template <class T> static T look(u64 a) { T v{}; if (!quick(a, &v, sizeof v)) v = T{}; return v; }

// ---- What each piece's folder says (additem.txt, manifest.txt: the same files Modmee's converter makes)
static std::string text(const std::string& name) { std::vector<u8> d; return file(name, d) ? std::string(d.begin(), d.end()) : std::string(); }
static std::vector<std::vector<std::string>> words(const std::string& s) {
    std::vector<std::vector<std::string>> r; std::vector<std::string> w; std::string q;
    for (char c : s + "\n") { if (c > ' ') { q += c; continue; } if (!q.empty()) w.push_back(q); q.clear(); if (c == '\n') { if (!w.empty() && w[0][0] != '#') r.push_back(w); w.clear(); } }
    return r;
}
static long long number(const std::string& man, const std::string& stem, const char* key) {
    size_t a = man.find("\"" + stem + "\""), e = a == std::string::npos ? a : man.find('}', a), b = a == std::string::npos ? a : man.find(std::string("\"") + key + "\"", a);
    if (b == std::string::npos || b > e) return -1; b = man.find(':', b); return b == std::string::npos ? -1 : atoll(man.c_str() + b + 1);
}
static bool readPut(Put& p) {
    for (auto& w : words(text(p.dir + "/additem.txt"))) {
        if (w[0] == "kit" && w.size() > 2) { p.kit = strtoul(w[1].c_str(), nullptr, 16); if (joaat(w[2].c_str()) != p.kit) return false; }
        if (w[0] == "donor" && w.size() > 1) p.like = strtoul(w[1].c_str(), nullptr, 16);
        if (w[0] == "map" && w.size() > 3) { if (!p.stem.empty() && p.stem != w[2]) return false; p.stem = w[2]; p.from.push_back(strtoull(w[1].c_str(), nullptr, 16)); }
    }
    return p.kit && p.like && !p.stem.empty() && !p.from.empty();
}
static void readWear(const std::vector<std::vector<std::string>>& lines, std::string& why) {
    for (auto& w : lines) {  // piece <look> <folder> <part> [always]   |   body <look> <hash> [must]
        if (w[0] == "piece") { Put p; if (w.size() > 3) { p.look = w[1]; p.dir = w[2]; p.part = w[3]; p.always = w.size() > 4 && w[4] == "always"; } if (w.size() > 3 && readPut(p)) g_put.push_back(p); else why += " piece " + (w.size() > 2 ? w[2] : ""); }
        if (w[0] == "body" && w.size() > 2) g_bare.push_back({ w[1], (u32)strtoul(w[2].c_str(), nullptr, 16), w.size() > 3 && w[3] == "must" });
    }
    for (auto& w : words(text("hosts.txt"))) if (w.size() > 5 && w[0] == "host") { Host h; h.stem = w[2]; for (int i = 0; i < 3; i++) h.n[i] = strtoull(w[3 + i].c_str(), nullptr, 16); if (h.stem.rfind("cs_", 0) == 0 && h.n[0] && h.n[1] && h.n[2]) g_hosts.push_back(h); }
}

// ---- Files. A spare piece's three files become ours; the numbers they had are only needed to take a half change back.
template <class F2> static F2 fn(u64 vt, u32 off) { return (F2)ptr(vt + off); }
static bool names(std::vector<u64>& out) {  // every mesh a piece in the list uses, in order
    Lock l(V.catLock); Cat c; if (!cat(c)) return false; std::vector<u8> all(c.n * (size_t)0x58), st, mp; if (!quick(c.dense, all.data(), all.size())) return false;
    for (u32 i = 0; i < c.n; i++) {
        u32 n = *(u32*)&all[i * 0x58ull + 8]; u64 s = *(u64*)&all[i * 0x58ull + 0x10]; if (!n || n > 64) continue; st.resize(n * (size_t)0xB8); if (!quick(s, st.data(), st.size())) continue;
        for (u32 k = 0; k < n; k++) {
            u8* q = &st[k * 0xB8ull]; if (*(u64*)(q + 8)) out.push_back(*(u64*)(q + 8)); u32 m = *(u16*)(q + 0x38); if (!m || m > 64) continue; mp.resize(m * 16ull); if (!quick(*(u64*)(q + 0x30), mp.data(), mp.size())) continue;
            for (u32 e = 0; e < m; e++) { u64 o[2]; if (quick(*(u64*)&mp[e * 16 + 8], o, 16) && (o[0] == W.objA || o[0] == W.objC) && o[1]) out.push_back(o[1]); }
        }
    }
    std::sort(out.begin(), out.end()); return true;
}
static bool copyFile(const Put& p, const Host& h, int lod, const std::string& man, std::wstring& to, std::string& why) {
    std::string stem = p.stem + LOD3[lod]; std::vector<u8> d; auto no = [&](const char* s) { why = stem + ": " + s; return false; };
    if (!file(p.dir + "/" + stem + ".zdd", d) || d.size() < 64 || memcmp(d.data(), "RSC8", 4)) return no("the file cannot be read");
    long long at = number(man, stem, "joaat_at"); u32 was = joaat(p.stem.c_str()), now = joaat(h.stem.c_str());
    if (number(man, stem, "bytes") != (long long)d.size()) return no("its size is not the expected one");
    if (at < 16 || at + 4 > (long long)d.size() || memcmp(&d[(size_t)at], &was, 4)) return no("its name is not where it should be");
    memcpy(&d[(size_t)at], &now, 4);  // the mesh carries the spare piece's name inside too
    std::wstring dir = g_dir + L"live"; CreateDirectoryW(dir.c_str(), 0); dir += L"\\" + std::wstring(p.part.begin(), p.part.end()); CreateDirectoryW(dir.c_str(), 0);
    std::string name = h.stem + LOD3[lod] + ".zdd"; to = dir + L"\\" + std::wstring(name.begin(), name.end());
    FILE* f = nullptr; if (_wfopen_s(&f, to.c_str(), L"wb") || !f) return no("the copy could not be written");
    bool ok = fwrite(d.data(), 1, d.size(), f) == d.size(); ok = !fclose(f) && ok; return ok ? true : no("the copy could not be written");
}
struct Slot { u32 at = ~0u, old = 0, ours = 0; u8 oldKind = 0, kind = 0; };
static bool serve(const Put& p, const Host& h, std::string& why) {
    u64 rs = ptr(W.reader), vt = rs ? ptr(rs) : 0; if (vt != W.readerKind) { why = "the game's file reader is not the known one"; return false; }
    using N = u16 (*)(u64, const char*); using I = u32 (*)(u64, u32); using L = u64 (*)(u64, u32); using B = u8 (*)(u64, u32); std::string man = text(p.dir + "/manifest.txt"); Slot s[3];
    for (int i = 0; i < 3; i++) {
        std::wstring path; auto no = [&](const char* t) { why = h.stem + LOD3[i] + ": " + t; return false; }; if (!copyFile(p, h, i, man, path, why)) return false;
        std::string q; for (wchar_t c : path) { if (c >= 128) return no("the folder's name has special letters"); q += (char)c; } if (q.size() > 250) return no("the folder's name is too long");
        u32 raw = fn<N>(vt, 0x2A8)(rs, q.c_str()); if (raw == 0xFFFF) { for (char& c : q) if (c == '\\') c = '/'; raw = fn<N>(vt, 0x2A8)(rs, q.c_str()); }
        u32 kind = raw == 0xFFFF ? 0xFF : fn<I>(vt, 0x2C0)(rs, raw); if (kind >= 0xFF) return no("the game did not take the file");
        u32 h32 = fn<I>(vt, 0x2B0)(rs, raw); u64 h64 = fn<L>(vt, 0x2B8)(rs, raw); if (h64 != h.n[i]) return no("the game names the file differently");
        u64 m = D.store(kind), mv = m ? ptr(m) : 0; if (!mv || !ptr(mv + 0xC8) || !ptr(mv + 0x10)) return no("no store for this kind");
        struct { u32 kind, pad; u64 hash; } key{ 4, 0, h64 }; if (!fn<u8 (*)(u64)>(mv, 0xC8)(m)) key.kind = 3, key.hash = h32;
        u32 local = 0x3FFFFF; fn<void (*)(u64, u32*, const void*)>(mv, 0x10)(m, &local, &key); if (local == 0x3FFFFF) return no("the game has no such piece");
        D.index(get<u32>(m + 8), &s[i].at, local); u32 n = s[i].at & 0x0FFFFFFF; if (s[i].at == ~0u || n == 0x0FFFFFFF) return no("no number"); if (D.loaded(s[i].at)) return no("in use now");
        u64 t = ptr(W.handles), b = ptr(W.bits); u32 word = 0; if (!t || !b || !rd(t + n * 4ull, &s[i].old, 4) || !rd(b + (n >> 5) * 4ull, &word, 4)) return no("its file is not known");
        s[i].oldKind = word >> (n & 31) & 1; s[i].ours = raw; s[i].kind = fn<B>(vt, 0x308)(rs, raw);
    }
    int done = 0; for (int i : { 1, 2, 0 }) { if (D.loaded(s[i].at)) break; u32 a = s[i].at; D.setHandle(&a, s[i].ours); D.setKind(s[i].at, s[i].kind); done++; }
    if (done == 3) return true;
    for (int i : { 1, 2, 0 }) if (done-- > 0) { u32 a = s[i].at; D.setHandle(&a, s[i].old); D.setKind(s[i].at, s[i].oldKind); }
    why = h.stem + ": taken by the game meanwhile"; return false;
}
// ---- The copy in the list. Only our copy is written to: anything it shares with the original stops it.
static bool enlist(const Put& p, u64 mesh, std::string& why) {
    Lock l(V.catLock); Cat c; if (!cat(c)) { why = "the list is not ready"; return false; } u64 o = item(c, p.like); u8 r[0x58]; if (!o || !rd(o, r, sizeof r)) { why = "its example is gone"; return false; }
    std::vector<u64> own; auto walk = [&](u64 e, auto&& each) { u32 n = get<u32>(e + 8); u64 s = ptr(e + 0x10); if (!s || !n || n > 64) return; each(s, 0);
        for (u32 k = 0; k < n; k++) { u64 q = s + k * 0xB8ull, m = ptr(q + 0x30); u32 mc = get<u16>(q + 0x38); each(q + 8, 1); if (!m || mc > 64) continue; each(m, 0); for (u32 i = 0; i < mc; i++) if (u64 b = ptr(m + i * 16ull + 8)) { each(b, 0); u64 v = get<u64>(b); if (v == W.objA || v == W.objC) each(b + 8, 2); } } };
    walk(o, [&](u64 a, int k) { if (!k) own.push_back(a); }); memcpy(r, &p.kit, 4); u32 before = c.n; F.insert(0, r); u64 e = 0; if (!cat(c) || !(e = item(c, p.kit)) || c.n != before + 1) { if (e) F.remove(V.mgr, 0, p.kit); why = "the list did not take it"; return false; }
    bool shared = false, wrote = true; std::vector<u64> at; int states = 0;
    walk(e, [&](u64 a, int k) { if (!k) shared |= std::find(own.begin(), own.end(), a) != own.end(); else if (std::find(p.from.begin(), p.from.end(), get<u64>(a)) != p.from.end()) { at.push_back(a); states += k == 1; } });
    if (!shared && states) for (u64 a : at) { u64 was = get<u64>(a); wrote &= swap8(a, was, mesh); }
    if (shared || !states || !wrote) { F.remove(V.mgr, 0, p.kit); why = shared ? "the copy shares parts with its example" : !states ? "its example has other meshes than expected" : "it could not be written"; return false; }
    u32 t = get<u32>(e + 4); for (int d = 0; d < 4 && t && t != p.kit; d++) { u64 x = cat(c) ? item(c, t) : 0; if (!x) break; F.insert(0, (void*)x); x = cat(c) ? item(c, t) : 0; u32 up = x ? get<u32>(x + 4) : 0; if (up == t) break; t = up; }  // what it builds on stays too
    return true;
}
static bool g_free = false;  // the spare pieces have been compared with the list
static int add(Put& p, double now) {
    if (p.state) return p.state;
    { Lock l(V.catLock); Cat c; if (!cat(c)) return 0; if (item(c, p.kit)) return p.state = 1; if (!item(c, p.like)) { if (now - p.said > 60) { p.said = now; say("%s: waits, the game's piece %08x it is made like is not in the list now", p.part.c_str(), p.like); } return 0; } }
    if (!g_free) { std::vector<u64> u; if (!names(u)) return 0; int n = 0; for (auto& h : g_hosts) { for (u64 x : h.n) h.used |= std::binary_search(u.begin(), u.end(), x); n += !h.used; } g_free = true; say("spare pieces: %d of %u free", n, (u32)g_hosts.size()); }
    for (auto& h : g_hosts) if (!h.used) {
        h.used = true; std::string why; g_at = "handing over a file"; say("%s: under the name of %s", p.part.c_str(), h.stem.c_str());
        if (!serve(p, h, why)) { say("%s: not this one, %s", p.part.c_str(), why.c_str()); continue; }
        g_at = "adding a piece"; if (!enlist(p, h.n[0], why)) { say("%s: not added, %s", p.part.c_str(), why.c_str()); return p.state = -1; }
        say("%s: added to the list as %08x", p.part.c_str(), p.kit); return p.state = 1;
    }
    say("%s: not added, no spare piece left", p.part.c_str()); return p.state = -1;
}

// ---- Dressing: the game's own way, over a collection it loads first
static bool native(u64 h, std::initializer_list<u64> a, u64* r = nullptr) {
    vise_native_ctx_v1 c{}; c.size = sizeof c; for (u64 x : a) c.args[c.arg_count++] = x; if (H->invoke_native(H->ctx, h, &c) != VISE_OK) return false; if (r) r[0] = c.returns[0], r[1] = c.returns[1]; return true;
}
static u32 newSet() { u64 r[2]; u32 c = native(0xF3C87E2F9F2FF6B1, {}, r) ? (u32)r[0] : ~0u; return (c & 0xFFFF) == 0xFFFF ? ~0u : c; }
static void endSet(u32& c) { if (c != ~0u) native(0x8D7FC24751107432, { c }); c = ~0u; }
static bool inSet(u32 c, std::vector<u64>& out) { Lock l(W.outfitLock); u64 e = D.outfit(c); u32 n = get<u32>(e + 76); u64 p = ptr(e + 80); out.clear(); if (!e || !p || !n || n > 255) return false; out.resize(n); return rd(p, out.data(), n * 8ull); }
static bool wornBy(const u64* h, std::vector<u64>& out) { u32 c = newSet(); if (c == ~0u) return false; u64 r[2]; bool ok = native(0xB50C7619AE6B8700, { h[0], h[1], c }, r) && (r[0] & 0xFF) && inSet(c, out); endSet(c); return ok; }
static void allow(u64 i) {  // some pieces only go on once the game allows their kind, as it does itself for the one you play
    u64 e = D.piece((u32)i, i >> 32, 0), t = e ? get<u64>(e + 8) : 0; if (!t || t == 0xE70F1EC058679A99) return; u32 n = get<u32>(W.tags + 4); u64 d = ptr(W.tags + 8); if (n > 4096 || (n && !d)) return;
    for (u32 k = 0; k < n; k++) if (get<u64>(d + k * 8ull) == t) return; D.allow(t);
}
struct Dressed { std::string who, look, without; u64 h[2] = {}; std::vector<u64> before; u32 set = ~0u; u64 id[2] = {}; int step = 0, tries = 0, checks = 0; double t = 0, next = 0; bool off = false, back = false; };
static std::vector<Dressed> g_dressed;
static std::vector<u64> wanted(const Dressed& w) {
    std::vector<u64> r; for (auto& b : g_bare) if (b.look == w.look) r.push_back(pairOf(b.h));
    for (auto& p : g_put) if (p.look == w.look && p.state == 1 && (p.always || w.without.find("," + p.part + ",") == std::string::npos)) r.push_back(pairOf(p.kit)); return r;
}
static bool needed(const Dressed& w, u32 h) { for (auto& b : g_bare) if (b.look == w.look && b.h == h && b.must) return true; for (auto& p : g_put) if (p.look == w.look && p.kit == h && p.always) return true; return false; }
static bool whole(const Dressed& w, const std::vector<u64>& on, bool body) {
    auto has = [&](u32 h) { return std::any_of(on.begin(), on.end(), [&](u64 x) { return (u32)x == h; }); };
    for (auto& b : g_bare) if (b.look == w.look && body && b.must && !has(b.h)) return false; for (auto& p : g_put) if (p.look == w.look && p.always && !has(p.kit)) return false; return true;
}
static bool begin(Dressed& w, const std::vector<u64>& items, bool ours, std::string& why) {
    w.set = newSet(); if (w.set == ~0u) { why = "no room for an outfit"; return false; }
    for (u64 i : items) { allow(i); u64 r[2] = {}; if (native(0x702229C7017811F7, { w.set, i }, r) && (r[0] & 0xFF)) continue;
        char t[16]; sprintf_s(t, "%08x ", (u32)i); why += t; if (ours && needed(w, (u32)i)) { why += "refused"; endSet(w.set); return false; } }
    std::vector<u64> got; if (!inSet(w.set, got) || (ours && !whole(w, got, true))) { why += "not all of it went in"; endSet(w.set); return false; }
    u64 none[4] = {}, none2[4] = {}; if (!D.request(w.set, 6, none, none2) || !native(0xAFA09F8BEEEE7FB7, { w.set }, w.id) || !w.id[0] && !(u32)w.id[1]) { why = "the game did not load it"; endSet(w.set); return false; }
    w.id[1] &= 0xFFFFFFFF; return true;
}
static bool dressTick(Dressed& w, double now) {  // false: done with this person
    if (w.off) { endSet(w.set); return false; }
    u64 ped = F.entity(w.h); if (!good(ped) || !ptr(ped + DRAW)) { if (now - w.t > 20) { endSet(w.set); return false; } return true; }
    if (now < w.next) return true; std::string why; auto fail = [&](const std::string& s) { endSet(w.set); tell("wear failed " + w.who + " " + s); w.step = 4; return true; };
    if (w.step == 0) {  // the pieces, one at a time, then their colors
        w.next = now + 0.2; bool wait = false; for (auto& p : g_put) if (p.look == w.look && !p.state) { if (now - w.t < 60 && !add(p, now)) { wait = true; continue; } if (p.state) return true; }
        for (auto& p : g_put) if (p.look == w.look && p.always && p.state != 1 && (p.state < 0 || !wait)) return fail(p.part + " could not be added");
        if (wait) return true; bool colors = true; { Lock l(V.catLock); Cat c; if (cat(c)) for (auto& p : g_put) if (p.look == w.look && p.state == 1) for (auto& k : g_cloth) if (k.kit == p.kit) colors &= tagged(item(c, p.kit), k.print); }
        if (!colors && ++w.checks < 125) return true; if (!colors) say("dressing without all colors"); if (w.before.empty()) wornBy(w.h, w.before); w.step = 1; return true;
    }
    if (w.step == 1) {  // ask
        g_at = "asking for an outfit"; if (!begin(w, w.back ? w.before : wanted(w), !w.back, why)) { say("%s: %s", w.look.c_str(), why.c_str()); if (++w.tries > 8) return fail("the game does not take the outfit"); w.next = now + 2; return true; }
        w.step = 2; w.checks = 0; w.next = now + 0.2; return true;
    }
    if (w.step == 2) {  // on, once loaded
        u64 r[2] = {}; g_at = "putting an outfit on"; if (!native(0xFCB8DFE9665755DB, { w.id[0], w.id[1] }, r) || !(r[0] & 0xFF)) { if (++w.checks < 100) return true; endSet(w.set); if (++w.tries > 3) return fail("the outfit did not load"); w.step = 1; return true; }
        u64 id[2] = {}; bool ok = native(0xAFA09F8BEEEE7FB7, { w.set }, id) && id[0] == w.id[0] && (u32)id[1] == (u32)w.id[1] && native(0x33E80177B03DA5B6, { w.h[0], w.h[1], w.id[0], w.id[1], 0 }, r) && (r[0] & 0xFF);
        endSet(w.set); if (!ok) { if (++w.tries > 8) return fail("the game did not put it on"); w.step = 1; w.next = now + 2; return true; } w.step = w.back ? 4 : 3; w.next = now + 2; if (w.back) tell("wear back " + w.who); return true;
    }
    if (w.step == 3) {  // still on? never left without the clothes that are always worn
        w.next = now + 3; std::vector<u64> on; if (!wornBy(w.h, on)) return true; if (whole(w, on, false)) { if (w.checks != -1) tell("wear on " + w.who + " " + w.look); w.checks = -1; return true; }
        if (++w.tries <= 8) { w.step = 1; w.next = now; return true; } if (w.before.empty()) return fail("it does not stay on"); say("%s: does not stay on, back to what was worn before", w.look.c_str()); w.back = true; w.tries = 0; w.step = 1; w.next = now; return true;
    }
    w.next = now + 5; return true;
}
static void wearTick(double dt) {
    static double now = 0; now += dt; g_at = "clothes for a companion";
    for (size_t i = 0; i < g_dressed.size();) { auto& w = g_dressed[i]; if (w.t == 0) w.t = now; if (F.entity(w.h)) { if (w.step) w.t = now; } if (dressTick(w, now)) i++; else g_dressed.erase(g_dressed.begin() + i); }
}
// "companion_parts:wear" "<person, 32 hex digits> <look, or off> [parts left out: crown,harness_top]"
static void VISE_CALL onWear(void*, vise_str_view_t, vise_str_view_t p) {
    char t[200], who[40] = "", lk[48] = "", no[100] = ""; if (g_broken || p.len < 2 || p.len - 2 >= sizeof t || p.data[0] != '"') return; memcpy(t, p.data + 1, p.len - 2); t[p.len - 2] = 0; Dressed w;
    if (sscanf_s(t, "%39s %47s %99s", who, 40, lk, 48, no, 100) < 2 || !personOf(who, w.h)) return;
    w.who = who; w.look = lk; w.without = std::string(",") + no + ",";
    if (g_noWear) return tell("wear failed " + w.who + " not found in the game: " + g_noWear);
    if (w.look != "off" && std::none_of(g_put.begin(), g_put.end(), [&](Put& x) { return x.look == w.look; })) return tell("wear unknown " + w.look);
    for (auto& x : g_dressed) if (x.who == w.who) { if (x.look == w.look && !x.off) { x.without = w.without; if (x.step) { endSet(x.set); x.step = 1; x.tries = x.checks = 0; x.back = false; x.next = 0; } return; } x.off = true; }
    if (w.look != "off" && g_dressed.size() < 16) g_dressed.push_back(w);
}
