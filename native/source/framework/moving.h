// SPDX-License-Identifier: GPL-3.0-or-later
// What moves by itself on a suit: the cape and the chain (cloth.h), brought together with the game. The meshes are ours, in memory both the processor and the
// graphics card can reach. When the game draws a part, the places of its bones for that very frame are handed over with it: from those the points of this frame
// are worked out and written into the next of a few buffers. All passes of one frame show the same one. If anything is missing, the still cape is drawn.
static double clockNow();
// Where the bones of this very frame are. Not in what is handed over with a part (0.13 took them from there and never moved, 24 Dec), but in the drawing thread's
// own notes: a count, this frame's list and the last frame's. One list is for the whole person, 451 bones for Jason; "Places" says where a part's bone is in it.
struct Bones { u64 list = 0; u32 count = 0; }; static std::atomic<u64> g_notes{ 0 }; static std::atomic<u32> g_notesAt{ 0 };
static bool notesOf(u64 draw) {  // read from the game's own drawing step: a call for the notes, then the place of the part being drawn in them
    if (g_notes) return true; u8 b[96], h[17]; static const u8 H[17] = { 0x65, 0x48, 0x8B, 0x04, 0x25, 0x58, 0, 0, 0, 0x48, 0x8D, 0x80, 0, 0, 0, 0, 0xC3 }; if (!rd(draw, b, sizeof b)) return false; u64 call = 0; i32 v;
    for (int i = 0; i < 90; i++) { if (!call && b[i] == 0xE8 && i < 80) { memcpy(&v, b + i + 1, 4); call = draw + i + 5 + v; if (!rd(call, h, 17) || memcmp(h, H, 12) || h[16] != 0xC3) return false; }
        else if (call && b[i] == 0x4C && b[i + 1] == 0x8D && b[i + 2] == 0xB8 && i < 89) { memcpy(&v, b + i + 3, 4); if (v <= 0 || v > 0x4000) return false; g_notesAt = (u32)v; g_notes = call; return true; } } return false;
}
static Bones bonesNow() { u64 f = g_notes.load(); if (!f) return {}; u64 s = *((u64*(*)())f)(); if (!s) return {}; s += g_notesAt.load(); return { *(u64*)(s + 16), *(u32*)(s + 12) }; }
struct Places { u32 count = 0, n = 0; u16 of[256]; bool operator==(const Places& o) const { return count == o.count && n == o.n && !memcmp(of, o.of, n * 2); } };
struct Where { std::atomic<const Places*> now{ nullptr }, before{ nullptr }; const Places* fits(u32 count) const { const Places* p = now.load(std::memory_order_acquire); if (p && p->count == count) return p; p = before.load(std::memory_order_acquire); return p && p->count == count ? p : nullptr; } };
struct Folk {  // a person in a suit: how they move, the air around them, and where their limbs are
    std::atomic<u64> ped{ 0 }, dh{ 0 }; std::atomic_flag lock = ATOMIC_FLAG_INIT; Air air; Limbs limbs; u32 have = 0;
    bool known = false, car = false, room = false; V3 r[3], at, v, spin; double now = 0, seen = -9; float floor1 = -1e9f;
};
static Folk g_folk[33];
struct Hold { std::atomic_flag& f; Hold(std::atomic_flag& x) : f(x) { while (f.test_and_set(std::memory_order_acquire)) YieldProcessor(); } ~Hold() { f.clear(std::memory_order_release); } };
// V6.8 uses movement and acceleration for cloth, with no raw weather-memory direction.
#include "clothmotion68.h"
static V3 windOutside(){return {};}
static void folkTick() {  // the game's turn, every frame
    double now = clockNow(); V3 wind; bool asked = false;
    for (auto& f : g_folk) { u64 ped = f.ped.load(); if (!ped) continue; if (now - f.seen > 2 || ptr(ped + DRAW) != f.dh.load()) { if (now - f.seen > 2) f.ped = 0; f.known = false; continue; }
        float m[16]; if (!rd(ped + 0x140, m, 64)) continue; V3 r[3] = { { m[0], m[1], m[2] }, { m[4], m[5], m[6] }, { m[8], m[9], m[10] } }, at = { m[12], m[13], m[14] }; bool fine = true; for (auto& x : r) fine &= fabsf(len(x) - 1) < .05f; if (!fine || !(fabsf(at.x) < 1e6f && fabsf(at.y) < 1e6f && fabsf(at.z) < 1e5f)) continue;
        if (!asked) wind = windOutside(), asked = true; float dt = (float)(now - f.now); if (f.known && dt < .0008f) continue; V3 pull;
        if (!f.known || dt > .3f) { f.known = true; f.v = {}; f.spin = {}; }
        else { f.v=clothVelocity68(f.v,at-f.at,dt,pull);
            float e[3][3]; for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) e[i][k] = dot(r[i], f.r[k]); V3 s = V3{ e[1][2] - e[2][1], e[2][0] - e[0][2], e[0][1] - e[1][0] } * (.5f / dt); if (len(s) < 25) f.spin += (s - f.spin) * (1 - expf(-dt / .05f)); }
        for (int k = 0; k < 3; k++) f.r[k] = r[k]; f.at = at; f.now = now; auto in1 = [&](V3 w) { return V3{ dot(r[0], w), dot(r[1], w), dot(r[2], w) }; };
        V3 v = f.v; float l = len(v); if (l > 10) v = v * ((10 + (l - 10) * .25f) / l);  // very fast: the cape is long since straight out
        Air a; a.up = in1({ 0, 0, 1 }); a.down = a.up * -9.81f; a.wind = capped(in1(v * -1.f),34.f); a.pull = in1(pull); a.spin = f.spin; a.ground = f.floor1 > -1e8f ? f.floor1 - at.z : -9; a.calm = f.car; Hold h(f.lock); f.air = a; }
}
static void folkHere(Folk& f, u64 ped, u64 dh) {  // every fifth of a second: where the ground is, and whether they sit in a car
    if (f.dh != dh || f.ped != ped) { f.known = false; f.floor1 = -1e9f; f.car = f.room = false; Hold h(f.lock); f.have = 0; f.limbs = {}; for (int k = 0; k < CAPS; k++) f.limbs.a[k] = f.limbs.b[k] = { 0, 0, 60 }; f.air = {}; }
    f.dh = dh; f.seen = clockNow(); f.ped = ped; if (!g_guid) return; alignas(16) u64 h[2] = {}; u64 r[2] = {}; g_guid(ped, h, 2); if (!h[0] && !h[1]) return;
    r[0] = 0; f.room = native(0xA89B909E4BE89767, { h[0], h[1] }, r) && (u32)r[0]; r[0] = 0;  // in a room there is no wind
    f.car = native(0xE2DA35F466854298, { h[0], h[1], 0 }, r) && (r[0] & 0xFF); float z = 0, m[3]; if (native(0x5F709C16F2C4A451, { h[0], h[1] }, r) && rd(ped + 0x170, m, 12)) { memcpy(&z, r, 4); f.floor1 = z > .2f && z < 40 ? m[2] - z : -1e9f; } else f.floor1 = -1e9f;
}
enum { RING = 8 };
enum { CAPE, CHAIN, HOOD, SKIRT, MAIL }; static const char* const LOOSE[] = { "cape", "chain", "hood", "skirt", "chainmail" };
struct Loose { const Costume* c = nullptr; CMesh m; CGeo calm; u64 like = 0, vcl = 0, md = 0; u32 sheet = 0, bones = 0; u8 solo = 0, chest = 0, mask = 0; std::vector<BoneMix> front; int what = 0; Net net; Chain chain; Soft soft; std::vector<BoneMix> skin; std::vector<std::vector<std::pair<u8, float>>> spots; BoneMix ends[2]; std::vector<BoneMix> node; int thigh[2] = { -1, -1 }; std::vector<u32> hand; };
struct Motion { std::atomic_flag lock = ATOMIC_FLAG_INIT; double at = -9; u32 have = 0, frame=~0u; Hang hang; Dangle dangle; Swing swing; };
struct Joint { Folk* folk; Where* where = nullptr; std::vector<std::pair<u8, u8>> caps; std::atomic<u64> key{ 0 }; std::atomic<u32> no{ 0 }; };  // caps: which limb, and the place of its bone in this part
struct Run { Folk* folk = nullptr; Where* where = nullptr; struct One { std::shared_ptr<Loose> l; Motion* mo; u64 cpu[RING]; }; std::vector<One> ones; std::vector<u64> draw; std::atomic_flag lock = ATOMIC_FLAG_INIT; struct { u64 key; u32 no; int i; } seen[8] = {}; int next = 0; };
static std::atomic<u32> g_clothN{ 0 }, g_clothBad{ 0 }, g_clothUs{ 0 }, g_clothMost{ 0 }, g_clothWhy{ 0 };
static BoneMix skinOf(const CosVert& v, const Stand& s) { BoneMix o{}; for (int k = 0; k < 8; k++) o.pick[k] = s.pick[v.b[k]], o.w[k] = v.w[k] / 255.f; return o; }
struct F4x3 { __m128 x, y, z; };  // four at once
static inline __m128 pickF(__m128 m, __m128 a, __m128 b) { return _mm_or_ps(_mm_and_ps(m, a), _mm_andnot_ps(m, b)); }
static inline F4x3 load4(const V3* a, const V3* b, const V3* c, const V3* d) { return { _mm_set_ps(d->x, c->x, b->x, a->x), _mm_set_ps(d->y, c->y, b->y, a->y), _mm_set_ps(d->z, c->z, b->z, a->z) }; }
static inline F4x3 turn4(const M34& m, const F4x3& p, bool move) { auto row = [&](int r) { __m128 v = _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_set1_ps(m.m[r][0]), p.x), _mm_mul_ps(_mm_set1_ps(m.m[r][1]), p.y)), _mm_mul_ps(_mm_set1_ps(m.m[r][2]), p.z)); return move ? _mm_add_ps(v, _mm_set1_ps(m.m[r][3])) : v; }; return { row(0), row(1), row(2) }; }
static inline __m128i steps4(__m128 v, float top) { return _mm_cvttps_epi32(_mm_min_ps(_mm_set1_ps(top), _mm_max_ps(_mm_setzero_ps(), v))); }
static bool clothWrite(const Loose& l, const Placed* p, const M34& back, u64 to) {  // as if one bone alone held all of it. The same sums as cosNormal and cosTangent
    static thread_local std::vector<u64> a; static thread_local std::vector<u32> nn, tt; u32 n = l.m.n, n4 = (n + 3) & ~3u; a.resize(n4); nn.resize(n4); tt.resize(n4); if (l.hand.size() != n) return false;
    const __m128 no = _mm_set1_ps(-0.f), one = _mm_set1_ps(1), half = _mm_set1_ps(.5f), k1023 = _mm_set1_ps(1023), zero = _mm_setzero_ps(), tiny = _mm_set1_ps(1e-12f), big1 = _mm_set1_ps(9); auto A = [&](__m128 v) { return _mm_andnot_ps(no, v); }; auto sign = [&](__m128 v) { return pickF(_mm_cmpge_ps(v, zero), one, _mm_set1_ps(-1)); };
    __m128 lo[3], k[3]; for (int i = 0; i < 3; i++) lo[i] = _mm_set1_ps(l.m.lo[i]), k[i] = _mm_set1_ps((float)(1. / l.m.sc[i]));
    for (u32 i = 0; i < n; i += 4) { const Placed* e[4]; u32 h[4]; for (u32 j = 0; j < 4; j++) { u32 q = std::min(i + j, n - 1); e[j] = p + q; h[j] = l.hand[q]; }
        F4x3 q = turn4(back, load4(&e[0]->p, &e[1]->p, &e[2]->p, &e[3]->p), true), d = turn4(back, load4(&e[0]->n, &e[1]->n, &e[2]->n, &e[3]->n), false), t = turn4(back, load4(&e[0]->t, &e[1]->t, &e[2]->t, &e[3]->t), false);
        if (_mm_movemask_ps(_mm_and_ps(_mm_and_ps(_mm_cmplt_ps(A(q.x), big1), _mm_cmplt_ps(A(q.y), big1)), _mm_cmplt_ps(A(q.z), big1))) != 15) return false;
        __m128i z0 = steps4(_mm_add_ps(_mm_mul_ps(_mm_sub_ps(q.z, lo[0]), k[0]), half), 16777215), z1 = steps4(_mm_add_ps(_mm_mul_ps(_mm_sub_ps(q.y, lo[1]), k[1]), half), 16777215), z2 = steps4(_mm_add_ps(_mm_mul_ps(_mm_sub_ps(q.x, lo[2]), k[2]), half), 65535), ff = _mm_set1_epi32(255);
        __m128i w0 = _mm_or_si128(_mm_or_si128(_mm_and_si128(z0, ff), _mm_slli_epi32(_mm_and_si128(z1, ff), 8)), _mm_slli_epi32(_mm_srli_epi32(z0, 8), 16)), w1 = _mm_or_si128(_mm_srli_epi32(z1, 8), _mm_slli_epi32(z2, 16)); _mm_storeu_si128((__m128i*)&a[i], _mm_unpacklo_epi32(w0, w1)); _mm_storeu_si128((__m128i*)&a[i + 2], _mm_unpackhi_epi32(w0, w1));
        __m128 s2 = _mm_add_ps(_mm_add_ps(_mm_mul_ps(t.x, t.x), _mm_mul_ps(t.y, t.y)), _mm_mul_ps(t.z, t.z)), good = _mm_cmpgt_ps(s2, tiny), in1 = _mm_div_ps(one, _mm_sqrt_ps(_mm_max_ps(s2, tiny))); t = { pickF(good, _mm_mul_ps(t.x, in1), one), _mm_and_ps(good, _mm_mul_ps(t.y, in1)), _mm_and_ps(good, _mm_mul_ps(t.z, in1)) };
        good = _mm_cmpgt_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(d.x, d.x), _mm_mul_ps(d.y, d.y)), _mm_mul_ps(d.z, d.z)), tiny); d = { _mm_and_ps(good, d.x), _mm_and_ps(good, d.y), pickF(good, d.z, one) };
        auto ten = [&](__m128 v) { return steps4(_mm_add_ps(_mm_mul_ps(_mm_mul_ps(_mm_add_ps(v, one), half), k1023), half), 1023); };
        __m128 il = _mm_div_ps(one, _mm_add_ps(_mm_add_ps(A(d.x), A(d.y)), A(d.z))), x = _mm_mul_ps(d.x, il), y = _mm_mul_ps(d.y, il), under = _mm_cmplt_ps(d.z, zero), fx = _mm_mul_ps(_mm_sub_ps(one, A(y)), sign(x)), fy = _mm_mul_ps(_mm_sub_ps(one, A(x)), sign(y)); __m128i Na = ten(pickF(under, fx, x)), Nb = ten(pickF(under, fy, y));
        const __m128 two = _mm_set1_ps(2 / 1023.f); x = _mm_sub_ps(_mm_mul_ps(_mm_cvtepi32_ps(Na), two), one); y = _mm_sub_ps(_mm_mul_ps(_mm_cvtepi32_ps(Nb), two), one); __m128 z = _mm_sub_ps(_mm_sub_ps(one, A(x)), A(y)), g = _mm_max_ps(zero, _mm_xor_ps(no, z)); x = _mm_sub_ps(x, _mm_mul_ps(sign(x), g)); y = _mm_sub_ps(y, _mm_mul_ps(sign(y), g));
        il = _mm_div_ps(one, _mm_sqrt_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)))); x = _mm_mul_ps(x, il); y = _mm_mul_ps(y, il); z = _mm_mul_ps(z, il); __m128 s = sign(z), c = _mm_div_ps(_mm_set1_ps(-1), _mm_add_ps(s, z)), dd = _mm_mul_ps(_mm_mul_ps(x, y), c);
        __m128 b1 = _mm_sub_ps(_mm_add_ps(_mm_mul_ps(t.x, _mm_add_ps(one, _mm_mul_ps(_mm_mul_ps(s, c), _mm_mul_ps(x, x)))), _mm_mul_ps(_mm_mul_ps(t.y, s), dd)), _mm_mul_ps(_mm_mul_ps(t.z, s), x)), b2 = _mm_sub_ps(_mm_add_ps(_mm_mul_ps(t.x, dd), _mm_mul_ps(t.y, _mm_add_ps(s, _mm_mul_ps(_mm_mul_ps(y, y), c)))), _mm_mul_ps(t.z, y));
        b1 = _mm_xor_ps(no, b1); __m128 ax = A(b1), ay = A(b2), top = _mm_max_ps(_mm_max_ps(ax, ay), _mm_set1_ps(1e-20f)), r = _mm_div_ps(_mm_min_ps(ax, ay), top), rr = _mm_mul_ps(r, r), o = _mm_set1_ps(-.01172120f); for (float f : { .05265332f, -.11643287f, .19354346f, -.33262347f, .99997726f }) o = _mm_add_ps(_mm_mul_ps(o, rr), _mm_set1_ps(f)); r = _mm_mul_ps(r, o);
        r = pickF(_mm_cmpgt_ps(ay, ax), _mm_sub_ps(_mm_set1_ps(1.57079633f), r), r); r = pickF(_mm_cmplt_ps(b1, zero), _mm_sub_ps(_mm_set1_ps(3.14159265f), r), r); r = pickF(_mm_cmplt_ps(b2, zero), _mm_xor_ps(no, r), r);
        __m128i R = _mm_and_si128(_mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(_mm_mul_ps(_mm_add_ps(r, _mm_set1_ps(3.14159265f)), _mm_set1_ps(1 / 6.2831853f)), k1023), half)), _mm_set1_epi32(1023)), H = _mm_set_epi32(h[3], h[2], h[1], h[0]);  // H: which way the picture is laid on
        _mm_storeu_si128((__m128i*)&nn[i], _mm_or_si128(_mm_or_si128(_mm_or_si128(_mm_set1_epi32((int)0x80000000), _mm_slli_epi32(H, 30)), _mm_slli_epi32(R, 20)), _mm_or_si128(_mm_slli_epi32(Nb, 10), Na)));
        _mm_storeu_si128((__m128i*)&tt[i], _mm_or_si128(_mm_or_si128(_mm_slli_epi32(H, 30), _mm_slli_epi32(H, 31)), _mm_or_si128(_mm_or_si128(ten(t.x), _mm_slli_epi32(ten(t.y), 10)), _mm_slli_epi32(ten(t.z), 20)))); }
    memcpy((void*)(to + 128), a.data(), n * 8ull); if (l.m.off[2]) memcpy((void*)(to + l.m.off[2]), nn.data(), n * 4ull); if (l.m.off[18]) memcpy((void*)(to + l.m.off[18]), tt.data(), n * 4ull); return true;
}
static void limbsOf(Joint& j, const Bones& bones) {  // where the limbs of this part are now
    u64 key = bones.list; const Places* w = j.where->fits(bones.count); if (!key || !w) return; u32 no = g_frameNo.load(); if (j.key.load() == key && no - j.no.load() < 2) return; j.key = key; j.no = no; const Cap* cp = caps(); for (auto& c : j.caps) { M34 m; if (c.second >= w->n || w->of[c.second] >= w->count) continue; if (!rd(key + w->of[c.second] * 48ull, &m, 48)) return; V3 a = m.at(cp[c.first].a), b = m.at(cp[c.first].b); if (!(len(a) < 5 && len(b) < 5)) continue; Hold h(j.folk->lock); j.folk->limbs.a[c.first] = a; j.folk->limbs.b[c.first] = b; j.folk->have |= 1u << c.first; }
}
static int g_clothTold = 0;  // lines in the log
static std::atomic<u64> g_clothPart[6];  // time for each kind of cloth, and for writing
struct Timed { std::atomic<u64>& to; LARGE_INTEGER a; Timed(std::atomic<u64>& t) : to(t) { QueryPerformanceCounter(&a); } ~Timed() { LARGE_INTEGER b; QueryPerformanceCounter(&b); to += b.QuadPart - a.QuadPart; } };
static bool clothOne(Run::One& o, Folk& folk, const M34* m, const M34& back, int i) {
    const Loose& l = *o.l; Air air; Limbs limbs; u32 have; { Hold h(folk.lock); air = folk.air; limbs = folk.limbs; have = folk.have; } static thread_local std::vector<Placed> p; p.resize(l.m.n);
    { Timed tm(g_clothPart[l.what]); Hold h(o.mo->lock); double now = clockNow(); bool& begun = l.what == CHAIN ? o.mo->dangle.begun : l.what >= HOOD ? o.mo->swing.begun : o.mo->hang.begun; const u32 frame=g_frameNo.load();
        const bool first=o.mo->frame!=frame;
        if(first && l.what==CAPE && o.mo->have!=have)begun=false;
        if(first)o.mo->have=have; float dt = (float)(now - o.mo->at);  // near and far, light and shadow: whoever comes first moves it on
        if (l.what >= HOOD) { for (int k = 0; k < 2; k++) if (l.thigh[k] >= 0) limbs.a[4 + k] = m[l.thigh[k]].at(caps()[4 + k].a), limbs.b[4 + k] = m[l.thigh[k]].at(caps()[4 + k].b);
            if (!begun || dt > .002f) softStep(l.soft, o.mo->swing, l.node.data(), m, air, dt, &limbs), o.mo->at = now; if (!begun) return false; softPlace(*l.c, l.soft, o.mo->swing, l.skin, m, p.data(), &limbs, l.soft.shell.ok ? &m[l.mask] : nullptr); }
        else if (l.what == CHAIN) { V3 e[2] = { skinned(l.ends[0], m, l.chain.node.front()), skinned(l.ends[1], m, l.chain.node.back()) }; if (!begun || dt > .002f) { V3 y[Front::N]; M34 in; bool f = l.chain.front.ok && inverse(m[l.chest], in); if (f) frontNow(*l.c, l.chain.front, l.front.data(), m, in, y); chainStep(l.chain, o.mo->dangle, m[l.chest], e, air, dt, f ? y : nullptr); o.mo->at = now; } if (!begun) return false; chainPlace(*l.c, l.chain, o.mo->dangle, m[l.chest], p.data()); }
        else { if (!begun || first) { static thread_local V3 pose[Net::N]; for (int k = 0; k < Net::N; k++) { pose[k] = {}; for (auto& x : l.spots[k]) pose[k] += m[x.first].at(l.net.rest[k]) * x.second; } hangStep(l.net, o.mo->hang, pose, limbs, air, dt); o.mo->at = now; o.mo->frame=frame; } if (!begun) return false; hangPlace(*l.c, l.net, o.mo->hang, l.skin, m, p.data()); } }
    Timed tm(g_clothPart[5]); return clothWrite(l, p.data(), back, o.cpu[i]);
}
static int clothFrame(Run& r, const Bones& bones) {  // which of the buffers this frame shows, or none. Every frame has a list in another place
    u64 key = bones.list; const Places* w = r.where->fits(bones.count); if (!key || !w) { g_clothBad++; g_clothWhy = !key ? 1 : 2; return -1; } u32 no = g_frameNo.load(); Hold h(r.lock); int at = 0; for (int i = 0; i < 8; i++) { if (r.seen[i].key == key) { at = i; break; } if (no - r.seen[i].no > no - r.seen[at].no) at = i; } auto& s = r.seen[at]; if (s.key == key && no == s.no) return s.i; s = { key, no, -1 };
    static thread_local M34 m[256]; u32 n = r.ones[0].l->bones; M34 back; static thread_local std::vector<M34> all; bool fine = n <= 256 && n == w->n && w->count <= 2048; if (fine) { all.resize(w->count); fine = rd(key, all.data(), w->count * 48ull); } const auto& cloth=*r.ones[0].l;
    if(fine && (cloth.solo>=n || w->of[cloth.solo]>=w->count))fine=false;
    for(u32 i=0;fine && i<n;i++){
        if(w->of[i]<w->count)m[i]=all[w->of[i]];
        else if(r.ones.size()==1 && cloth.what==CAPE)m[i]=all[w->of[cloth.solo]];
        else fine=false;
    }
    if (!fine || !inverse(m[r.ones[0].l->solo], back)) { g_clothBad++; g_clothWhy = 3; return -1; } LARGE_INTEGER t0, t1, fq; QueryPerformanceCounter(&t0); int i = r.next; r.next = (i + 1) % RING;
    for (auto& o : r.ones) if (!clothOne(o, *r.folk, m, back, i)) { g_clothBad++; g_clothWhy = 4; return -1; } QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq); u32 us = (u32)((t1.QuadPart - t0.QuadPart) * 1000000 / fq.QuadPart); g_clothN++; g_clothUs += us; if (us > g_clothMost) g_clothMost = us; return s.i = i;
}
static void clothSay(double dt) { static double t = 0; int& n = g_clothTold; if (n >= 6 || (!g_clothN && !g_clothBad) || (t += dt) < 15) return; t = 0; n++; static const char* const WHY[] = { "", "the game shows no bones", "his bones are in another order than expected", "his bones cannot be read", "the points went astray" }; if (!g_clothN) { say("cloth: NEVER worked in 15 seconds, %u tries: %s", g_clothBad.exchange(0), WHY[g_clothWhy.load()]); return; } V3 w = windOutside(); u32 k = std::max(1u, g_clothN.exchange(0)); say("cloth: %u times in 15 seconds, %u microseconds each, %u at most, %u times not possible; last failure %s; wind %.1f %.1f", k, g_clothUs.exchange(0) / k, g_clothMost.exchange(0), g_clothBad.exchange(0), WHY[g_clothWhy.exchange(0)], w.x, w.y); }
static Motion* motionOf(u64 who, const std::string& look, int what) { static std::map<std::pair<u64, std::string>, std::unique_ptr<Motion>> all; auto& m = all[{ who, look + "#" + LOOSE[what] }]; if (!m) m = std::make_unique<Motion>(); return m.get(); }
static std::shared_ptr<Loose> looseOf(const Costume& c, const CPiece& p, const Stand& st, u32 bones, u64 geo, u32 sheet, const CGeo& calm, int what) {
    auto o = std::make_shared<Loose>(); o->c = &c; o->calm = calm; o->sheet = sheet; o->bones = bones; o->what = what; bool chain = what == CHAIN; auto pick = [&](const char* n) { auto f = c.of.find(joaatOf(n)); return f == c.of.end() ? st.pick[c.v[p.from[0]].b[0]] : st.pick[f->second]; }; o->solo = pick(what == HOOD ? "SKEL_Head" : "SKEL_Spine4"); o->chest = pick("SKEL_Spine6"); auto no = [&](const char* w) { say("costume %s: its %s stays still: %s", c.look.c_str(), LOOSE[what], w); return nullptr; };
    if (chain ? !chainOf(c, c.links, p.from, o->chain) : what == HOOD ? !softOf(c, p.from, p.tri, o->soft) : what == SKIRT ? !skirtOf(c, p.from, p.tri, o->soft) : what == MAIL ? !mailOf(c, p.from, p.tri, o->soft) : !netOf(c, p.from, o->net)) return no("its shape is not understood");
    if (what == HOOD && o->soft.shell.ok) o->mask = st.pick[o->soft.shell.bone]; if (chain && o->chain.front.ok) for (u32 i : o->chain.front.from) o->front.push_back(skinOf(c.v[i], st));
    if (chain) for (int k = 0; k < 2; k++) o->ends[k] = skinOf(c.v[k ? o->chain.first.back() : o->chain.first.front()], st);
    else { for (int k = 0; k < o->soft.n; k++) o->node.push_back(skinOf(c.v[o->soft.from[k]], st)); if (what == SKIRT) for (int k = 0; k < 2; k++) { auto f = c.of.find(caps()[4 + k].bone); if (f != c.of.end() && st.cost[f->second] < 12) o->thigh[k] = st.pick[f->second]; }  // from this very frame; else from wherever the legs were drawn last
        for (u32 i : p.from) o->skin.push_back(skinOf(c.v[i], st)); if (what == CAPE) for (int i = 0; i < Net::N; i++) { std::map<u8, float> w; for (auto& x : o->net.of[i]) for (int k = 0; k < 8; k++) if (c.v[x.first].w[k]) w[st.pick[c.v[x.first].b[k]]] += c.v[x.first].w[k] / 255.f * x.second; o->spots.emplace_back(w.begin(), w.end()); } }
    u64 like = ptr(geo + 8); u32 head[32]; if (!like || !rd(get<u64>(like + 0x18), head, 128) || !cosMesh(c, p, head, o->m, o->solo)) return no("no mesh"); o->like = like; o->vcl = cosVcl(like, o->m); o->md = o->vcl ? cosMd(geo, o->m) : 0; for (u32 i : o->m.from) o->hand.push_back(c.v[i].hand ? 1 : 0); return o->md ? o : no("no memory");
}
