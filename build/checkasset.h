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
// SPDX-License-Identifier: GPL-3.0-or-later
// Cloth: a cape that hangs, drags behind whoever walks, swings when they turn or stop, and flies in the game's own wind; and a chain between two clasps.
// Nothing here knows the game: it gets the places of the bones, how the body moves and the air, and says where the points are. All in the person's own space
// (right, forward, up, in meters). The cape's mesh is a thick shell with pleats; a net through its middle is moved, and the mesh hangs on the net.
#include <immintrin.h>
struct V3 { float x = 0, y = 0, z = 0; };
static inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static inline V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
static inline V3& operator+=(V3& a, V3 b) { a = a + b; return a; }
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static inline float len(V3 a) { return sqrtf(dot(a, a)); }
static inline V3 unit(V3 a, V3 other = { 0, 0, 1 }) { float l = len(a); return l > 1e-7f ? a * (1 / l) : other; }
static inline V3 capped(V3 a, float most) { float l = len(a); return l > most ? a * (most / l) : a; }
struct M34 { float m[3][4]; V3 at(V3 p) const { return { m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3], m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3], m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3] }; }
    V3 turn(V3 p) const { return { m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z, m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z, m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z }; } };
static_assert(sizeof(M34) == 48);
static bool inverse(const M34& a, M34& o) {
    const auto& m = a.m; float c0 = m[1][1] * m[2][2] - m[1][2] * m[2][1], c1 = m[1][2] * m[2][0] - m[1][0] * m[2][2], c2 = m[1][0] * m[2][1] - m[1][1] * m[2][0], det = m[0][0] * c0 + m[0][1] * c1 + m[0][2] * c2; if (!(fabsf(det) > .05f && fabsf(det) < 20)) return false; float d = 1 / det;
    o.m[0][0] = c0 * d; o.m[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * d; o.m[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * d; o.m[1][0] = c1 * d; o.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * d; o.m[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * d;
    o.m[2][0] = c2 * d; o.m[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * d; o.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * d; for (int i = 0; i < 3; i++) o.m[i][3] = 0; V3 t = o.turn({ m[0][3], m[1][3], m[2][3] }); o.m[0][3] = -t.x; o.m[1][3] = -t.y; o.m[2][3] = -t.z; return true;
}
struct Rot { V3 r[3]; V3 operator*(V3 p) const { return { dot(r[0], p), dot(r[1], p), dot(r[2], p) }; } };
static Rot columns(V3 a, V3 b, V3 c) { return { { { a.x, b.x, c.x }, { a.y, b.y, c.y }, { a.z, b.z, c.z } } }; }
static Rot mul(const Rot& a, const Rot& b) { Rot o; for (int i = 0; i < 3; i++) o.r[i] = b.r[0] * a.r[i].x + b.r[1] * a.r[i].y + b.r[2] * a.r[i].z; return o; }
static Rot flip(const Rot& a) { return columns(a.r[0], a.r[1], a.r[2]); }
static Rot straight(const M34& m) { V3 a = unit({ m.m[0][0], m.m[1][0], m.m[2][0] }, { 1, 0, 0 }), b = { m.m[0][1], m.m[1][1], m.m[2][1] }; b = unit(b - a * dot(a, b), { 0, 1, 0 }); return columns(a, b, cross(a, b)); }  // without what is stretched
static Rot between(V3 a, V3 b) {  // the shortest turn from one direction to another
    V3 v = cross(a, b); float c = dot(a, b); if (c < -.999f) { V3 o = unit(fabsf(a.x) < .8f ? cross(a, V3{ 1, 0, 0 }) : cross(a, V3{ 0, 1, 0 })); return { { o * (2 * o.x) - V3{ 1, 0, 0 }, o * (2 * o.y) - V3{ 0, 1, 0 }, o * (2 * o.z) - V3{ 0, 0, 1 } } }; }
    float k = 1 / (1 + c); return { { { v.x * v.x * k + c, v.x * v.y * k - v.z, v.x * v.z * k + v.y }, { v.y * v.x * k + v.z, v.y * v.y * k + c, v.y * v.z * k - v.x }, { v.z * v.x * k - v.y, v.z * v.y * k + v.x, v.z * v.z * k + c } } };
}
// ---- What the cloth is told each frame
struct Air { V3 down{ 0, 0, -9.81f }, wind, pull, spin; V3 up{ 0, 0, 1 }; float ground = -9; bool calm = false; };  // wind: how the air moves past the body, movement and weather together; pull: how the body gains speed; spin: how it turns (radians a second); up and ground: the floor, so far along up; calm: in a car
struct Limbs { V3 a[15], b[15]; };  // the capsules of the body as they lie now
struct Cap { u32 bone; V3 a, b; float ra, rb; };
static u32 joaatOf(const char* t) { u32 h = 0; for (; *t; t++) { h += (u8)(*t >= 'A' && *t <= 'Z' ? *t + 32 : *t); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static const Cap* caps() {  // in the pose the suit is made in: there the back is +y
    static const Cap c[15] = { { joaatOf("SKEL_Spine2"), { -.06f, .025f, .02f }, { -.07f, .045f, .30f }, .125f, .115f }, { joaatOf("SKEL_Spine2"), { .06f, .025f, .02f }, { .07f, .045f, .30f }, .125f, .115f }, { joaatOf("SKEL_Spine6"), { -.13f, .04f, .42f }, { .13f, .04f, .42f }, .122f, .122f }, { joaatOf("SKEL_Pelvis"), { -.09f, .03f, -.10f }, { .09f, .03f, -.10f }, .13f, .13f },
        { joaatOf("SKEL_L_Thigh"), { .10f, .02f, -.08f }, { .124f, .0f, -.482f }, .13f, .09f }, { joaatOf("SKEL_R_Thigh"), { -.10f, .02f, -.08f }, { -.124f, .0f, -.482f }, .13f, .09f }, { joaatOf("SKEL_L_Calf"), { .124f, .022f, -.482f }, { .148f, .058f, -.88f }, .102f, .075f }, { joaatOf("SKEL_R_Calf"), { -.124f, .022f, -.482f }, { -.148f, .058f, -.88f }, .102f, .075f },
        { joaatOf("SKEL_L_UpperArm"), { .186f, .038f, .451f }, { .41f, .007f, .255f }, .065f, .05f }, { joaatOf("SKEL_R_UpperArm"), { -.186f, .038f, .451f }, { -.41f, .007f, .255f }, .065f, .05f }, { joaatOf("SKEL_L_Forearm"), { .41f, .007f, .255f }, { .58f, -.12f, .10f }, .05f, .045f }, { joaatOf("SKEL_R_Forearm"), { -.41f, .007f, .255f }, { -.58f, -.12f, .10f }, .05f, .045f },
        { joaatOf("SKEL_L_Foot"), { .15f, .08f, -.935f }, { .19f, -.10f, -.945f }, .078f, .062f }, { joaatOf("SKEL_Pelvis"), { -.10f, .035f, -.24f }, { .10f, .035f, -.24f }, .137f, .137f }, { joaatOf("SKEL_R_Foot"), { -.15f, .08f, -.935f }, { -.19f, -.10f, -.945f }, .078f, .062f } }; return c;
}
enum { CAPS = 15 };
// leg: the cape belongs behind the legs. What a leg has caught on its front is let go to the back, or a step would tear at it
static inline bool isLeg(int k) { return (k >= 4 && k <= 7) || k == 12 || k == 13; }
static inline bool outOf(V3& p, V3 a, V3 b, float ra, float rb, bool leg = false) {
    V3 d = b - a; float l2 = dot(d, d), t = l2 > 1e-9f ? std::min(1.f, std::max(0.f, dot(p - a, d) / l2)) : 0, r = ra + (rb - ra) * t; V3 q = p - (a + d * t); float e = dot(q, q); if (e >= r * r) return false; e = sqrtf(e); if (e < 1e-5f) { p.y -= r; return true; } if (leg && q.y > .25f * e) { V3 to = unit(V3{ q.x, -q.y - .3f * r, q.z }) * r; p += to - q; return true; } p += q * ((r - e) / e); return true;
}
struct BoneMix { u16 pick[8]; float w[8]; };  // which of the part's bones, and how much
static V3 skinned(const BoneMix& s, const M34* m, V3 p) { V3 o; for (int k = 0; k < 8; k++) if (s.w[k] > 0) o += m[s.pick[k]].at(p) * s.w[k]; return o; }
static V3 skinTurn(const BoneMix& s, const M34* m, V3 p) { V3 o; for (int k = 0; k < 8; k++) if (s.w[k] > 0) o += m[s.pick[k]].turn(p) * s.w[k]; return o; }
static M34 mixed(const BoneMix& s, const M34* m) {  // all its bones in one: then a point, its normal and its tangent cost one turn each
    __m128 a = _mm_setzero_ps(), b = a, c = a; for (int k = 0; k < 8; k++) if (s.w[k] > 0) { __m128 w = _mm_set1_ps(s.w[k]); const M34& q = m[s.pick[k]]; a = _mm_add_ps(a, _mm_mul_ps(w, _mm_loadu_ps(q.m[0]))); b = _mm_add_ps(b, _mm_mul_ps(w, _mm_loadu_ps(q.m[1]))); c = _mm_add_ps(c, _mm_mul_ps(w, _mm_loadu_ps(q.m[2]))); }
    M34 o; _mm_storeu_ps(o.m[0], a); _mm_storeu_ps(o.m[1], b); _mm_storeu_ps(o.m[2], c); return o;
}
struct Placed { V3 p, n, t; };

// ---- The cape
struct Net {
    enum { W = 17, H = 22, N = W * H };  // across, down
    struct Link { u16 a, b; float len, pull, push; }; struct Tie { u32 vert; u16 node[9]; float w[9], hang; };
    V3 rest[N]; Rot frame[N]; float thick[N], tether[N]; std::vector<Link> links; std::vector<Tie> ties; std::vector<std::pair<u16, float>> of[N]; bool ok = false;  // of: which points of the mesh a place of the net took its bones from
};
static const float NET_TOP = .50f;
static void frames(const V3* p, Rot* o) {
    for (int r = 0; r < Net::H; r++) for (int c = 0; c < Net::W; c++) { int i = r * Net::W + c; V3 a = p[r * Net::W + std::min(c + 1, Net::W - 1)] - p[r * Net::W + std::max(c - 1, 0)], b = p[std::min(r + 1, Net::H - 1) * Net::W + c] - p[std::max(r - 1, 0) * Net::W + c], n = unit(cross(a, b), { 0, 1, 0 }); b = unit(b - n * dot(n, b), { 0, 0, -1 }); o[i] = columns(cross(b, n), b, n); }
}
static bool netOf(const Costume& c, const std::vector<u32>& verts, Net& o) {  // verts: the points of the cape
    float low = 9, wide1 = 0; std::vector<u32> hang; for (u32 i : verts) { const CosVert& v = c.v[i]; low = std::min(low, v.p[2]); if (v.p[2] < NET_TOP + .03f && v.p[1] > .09f) hang.push_back(i); } if (hang.size() < 100 || low > .1f || low < -1.1f) return false; (void)wide1;
    float half1[Net::H]; for (int r = 0; r < Net::H; r++) { float z = NET_TOP + (low - NET_TOP) * r / (Net::H - 1); half1[r] = 0; for (u32 i : hang) if (fabsf(c.v[i].p[2] - z) < .10f) half1[r] = std::max(half1[r], fabsf(c.v[i].p[0])); if (half1[r] < .05f) return false; }
    for (int k = 0; k < 6; k++) for (int r = 1; r + 1 < Net::H; r++) half1[r] = (half1[r - 1] + half1[r] * 2 + half1[r + 1]) / 4;
    for (int r = 0; r < Net::H; r++) for (int q = 0; q < Net::W; q++) {
        float z = NET_TOP + (low - NET_TOP) * r / (Net::H - 1), u = 2.f * q / (Net::W - 1) - 1, x = u * half1[r], sum = 0, y = 0; int i = r * Net::W + q; std::vector<std::pair<float, u32>> best;
        for (float far1 = 1; far1 < 9 && sum < 1e-6f; far1 *= 2) { sum = y = 0; best.clear(); for (u32 k : hang) { const float* p = c.v[k].p; float dx = (p[0] - x) / (.05f * far1), dz = (p[2] - z) / (.06f * far1), e = dx * dx + dz * dz; if (e < 30) { float w = expf(-.5f * e); sum += w; y += w * p[1]; best.push_back({ e, k }); } } } if (sum < 1e-6f) return false;  // wider where the cape has few points, or a hem cut in points
        o.rest[i] = { x, y / sum, z }; std::sort(best.begin(), best.end()); float t = 0; o.of[i].clear(); for (size_t k = 0; k < best.size() && k < 12; k++) { float w = 1 / (.05f + best[k].first); o.of[i].push_back({ (u16)0, w }); o.of[i].back().first = (u16)best[k].second; t += w; } for (auto& k : o.of[i]) k.second /= t; }
    frames(o.rest, o.frame); auto at = [](int r, int q) { return (u16)(r * Net::W + q); }; o.links.clear();
    auto link = [&](u16 a, u16 b, float pull, float push) { o.links.push_back({ a, b, len(o.rest[a] - o.rest[b]), pull, push }); };
    for (int r = 0; r < Net::H; r++) for (int q = 0; q < Net::W; q++) {  // cloth gives way when it is pushed together, not when it is pulled
        if (r + 1 < Net::H) link(at(r, q), at(r + 1, q), 1, .55f); if (q + 1 < Net::W && r) link(at(r, q), at(r, q + 1), .9f, .5f); if (r + 1 < Net::H && q + 1 < Net::W) link(at(r, q), at(r + 1, q + 1), .35f, .10f), link(at(r, q + 1), at(r + 1, q), .35f, .10f);
        if (r + 2 < Net::H) link(at(r, q), at(r + 2, q), 0, .10f); if (q + 2 < Net::W && r) link(at(r, q), at(r, q + 2), 0, .22f); }
    for (int q = 0; q < Net::W; q++) { float l = 0; o.tether[q] = 0; for (int r = 1; r < Net::H; r++) o.tether[at(r, q)] = l += len(o.rest[at(r, q)] - o.rest[at(r - 1, q)]) * 1.01f; }
    for (int i = 0; i < Net::N; i++) o.thick[i] = .012f; o.ties.clear();
    for (u32 k : verts) { const float* p = c.v[k].p; Net::Tie t{}; t.vert = k; float up = std::min(1.f, std::max(0.f, (NET_TOP - p[2]) / .09f)), back = std::min(1.f, std::max(0.f, (p[1] - .08f) / .05f)); t.hang = up * up * (3 - 2 * up) * back * back * (3 - 2 * back);
        if (t.hang > 0) { float fr = std::min(Net::H - 1.f, std::max(0.f, (NET_TOP - p[2]) / (NET_TOP - low) * (Net::H - 1))); int r0 = std::min(Net::H - 1, (int)(fr + .5f)); float hw = half1[r0], fq = std::min(Net::W - 1.f, std::max(0.f, (p[0] / hw + 1) / 2 * (Net::W - 1))); int q0 = std::min(Net::W - 1, (int)(fq + .5f));
            float a = fr - r0, b = fq - q0, wr[3] = { .5f * (.5f - a) * (.5f - a), .75f - a * a, .5f * (.5f + a) * (.5f + a) }, wq[3] = { .5f * (.5f - b) * (.5f - b), .75f - b * b, .5f * (.5f + b) * (.5f + b) };
            for (int i = 0; i < 9; i++) { int r = std::min(Net::H - 1, std::max(0, r0 + i / 3 - 1)), q = std::min(Net::W - 1, std::max(0, q0 + i % 3 - 1)); t.node[i] = at(r, q); t.w[i] = wr[i / 3] * wq[i % 3]; float in1 = o.rest[t.node[i]].y - p[1]; if (t.w[i] > .1f) o.thick[t.node[i]] = std::max(o.thick[t.node[i]], in1 * .9f); } }
        o.ties.push_back(t); }
    for (int i = 0; i < Net::N; i++) { float room = 9; for (int k = 0; k < CAPS; k++) { const Cap& q = caps()[k]; V3 d = q.b - q.a; float t = std::min(1.f, std::max(0.f, dot(o.rest[i] - q.a, d) / dot(d, d))); room = std::min(room, len(o.rest[i] - (q.a + d * t)) - (q.ra + (q.rb - q.ra) * t)); } o.thick[i] = std::max(.008f, std::min(std::min(.048f, o.thick[i]), room - .002f + .05f * std::min(1.f, std::max(0.f, (i / Net::W - 3) / 5.f)))); }  // as it is made it touches nothing
    return o.ok = true;
}
struct Hang { V3 x[Net::N], v[Net::N], pin[Net::W], ca[CAPS], cb[CAPS]; double t = 0; bool begun = false; bool back[Net::N] = {}; int astray = 0; };  // back: hangs in front of him, and is on its way back
static float gustAt(double t) { return 1 + .32f * (float)sin(t * .73) + .22f * (float)sin(t * 1.9 + 1.1) + .14f * (float)sin(t * 4.3 + .4); }
static bool sound(const V3* p, int n) { for (int i = 0; i < n; i++) if (!(fabsf(p[i].x) < 6 && fabsf(p[i].y) < 6 && fabsf(p[i].z) < 6)) return false; return true; }
static void hangStep(const Net& n, Hang& s, const V3* pose, const Limbs& body, const Air& air, float dt) {  // pose: where the bones alone would put every place of the net
    enum { W = Net::W, H = Net::H, N = Net::N }; bool fresh = !s.begun || !(dt < .25f); if (!fresh && len(s.pin[W / 2] - pose[W / 2]) > .8f) fresh = true;
    if (fresh) { for (int i = 0; i < N; i++) s.x[i] = pose[i], s.v[i] = {}; for (int q = 0; q < W; q++) s.pin[q] = pose[q]; for (int k = 0; k < CAPS; k++) s.ca[k] = body.a[k], s.cb[k] = body.b[k]; for (bool& g : s.back) g = false; s.begun = true; }
    dt = std::min(.05f, std::max(.0005f, fresh ? .016f : dt)); int steps = std::min(8, std::max(1, (int)ceilf(dt / .0085f))); if (fresh) steps = 10, dt = steps * .006f; float h = dt / steps; const Cap* cp = caps();
    float blow = len(air.wind), gust = air.calm ? 0 : gustAt(s.t); V3 past = air.calm ? V3{} : air.wind * (1 + (gust - 1) * std::min(1.f, 2.5f / (blow + .01f))), felt = air.down - capped(air.pull, 28) * (air.calm ? .25f : .8f), spin = capped(air.spin, 9) * .9f; float rough = air.calm ? 0 : .10f + .22f * std::min(blow, 9.f), run = 1 + .22f * std::min(blow, 10.f), hold1 = 16 / (1 + .2f * blow * blow);
    // Which way his back looks, however he lies in the air. A dead stop out of fast flight threw the cape over his head, and there it hung down his front for good
    V3 mid = (body.a[0] + body.a[1] + body.b[0] + body.b[1]) * .25f, up1 = unit(body.b[0] + body.b[1] - body.a[0] - body.a[1]), side1 = unit(body.b[2] - body.a[2], { 1, 0, 0 }), behind = unit(cross(up1, side1), { 0, -1, 0 });
    { V3 throwIt = felt - air.down; float ahead = -dot(throwIt, behind), over = dot(throwIt, up1); if (ahead > 4) throwIt += behind * (ahead - 4); if (over > 6) throwIt += up1 * (6 - over); felt = air.down + throwIt; }
    if (float ahead = -dot(past, behind); ahead > 3) past += behind * ((ahead - 3) * .85f);  // a storm from behind presses it against him, and must not wrap it around his legs
    static thread_local Rot fr[N]; static thread_local V3 old[N];
    for (int st = 0; st < steps; st++) {
        s.t += h; float part = (st + 1.f) / steps, te = (float)fmod(s.t, 1000.); frames(s.x, fr); V3 a[CAPS], b[CAPS]; for (int k = 0; k < CAPS; k++) a[k] = s.ca[k] + (body.a[k] - s.ca[k]) * part, b[k] = s.cb[k] + (body.b[k] - s.cb[k]) * part;
        for (int i = 0; i < N; i++) { old[i] = s.x[i]; int r = i / W, q = i % W; if (!r) { s.x[i] = s.pin[q] + (pose[q] - s.pin[q]) * part; continue; }
            // (f.x at the end: a light pull to where it hangs across the back, or it would creep off a boot that is held up)
            V3 &x = s.x[i], &v = s.v[i], nn = { fr[i].r[0].z, fr[i].r[1].z, fr[i].r[2].z }; x += cross(spin, x) * -h; old[i] = x; v += cross(spin, v) * -h;
            float d = r * .064f, c = (q - W / 2) * .045f, wave = sinf(7 * d - 6.5f * run * te + 3 * c) + .6f * sinf(12.5f * d - 10.3f * run * te - 6 * c + 1.3f) + .45f * sinf(9 * c + 3.7f * run * te + 2 * d), side = sinf(5 * d - 4.6f * run * te + 1.7f);
            V3 u = past + nn * (rough * wave) + V3{ fr[i].r[0].x, fr[i].r[1].x, fr[i].r[2].x } * (rough * .5f * side) - v; float un = dot(u, nn); V3 f = capped(nn * (.30f * fabsf(un) * un) + (u - nn * un) * (.15f * std::min(5.f, len(u))), 70); f.x += (pose[i].x - x.x) * hold1; v += (felt + f) * h; v = v * (1 - .55f * h);
            V3 on = x - mid; float deep = dot(on, behind), high = dot(on, up1); bool& gone = s.back[i];  // in front of his chest, belly or thighs: through him to the back, nothing there holds it
            if (!gone) gone = deep < -.13f && high > -.75f && high < .42f && fabsf(dot(on, side1)) < .30f; else if (deep > .12f || high < -.95f || fabsf(dot(on, side1)) > .55f) gone = false;
            if (gone) { float to = dot(v, behind); if (to < 5) v += behind * (5 - to); } x += v * h; }
        for (int it = 0; it < 5; it++) {
            for (const auto& l : n.links) { V3 d = s.x[l.b] - s.x[l.a]; float e = len(d); if (e < 1e-6f) continue; float k = e > l.len ? l.pull : l.push; if (k <= 0) continue; bool pa = l.a < W, pb = l.b < W; if (pa && pb) continue; V3 m = d * (k * (e - l.len) / e); if (pa) s.x[l.b] += m * -1.f; else if (pb) s.x[l.a] += m; else s.x[l.a] += m * .5f, s.x[l.b] += m * -.5f; }
            for (int i = W; i < N; i++) { V3 d = s.x[i] - s.x[i % W]; float e = len(d); if (e > n.tether[i]) s.x[i] = s.x[i % W] + d * (n.tether[i] / e); }
            // it clings to what holds it up, and slides when it is pulled
            if (it == 2 || it == 4) for (int i = W; i < N; i++) { bool hit = false; V3 with; for (int k = 0; k < CAPS && !s.back[i]; k++) if (outOf(s.x[i], a[k], b[k], cp[k].ra + n.thick[i], cp[k].rb + n.thick[i], isLeg(k))) { hit = true; with = ((body.a[k] - s.ca[k]) + (body.b[k] - s.cb[k])) * (.5f / steps); } if (float low = air.ground + .012f - dot(s.x[i], air.up); low > 0) s.x[i] += air.up * low, hit = true, with = {}; if (hit && it == 4) { V3 d = s.x[i] - old[i] - with; float l = len(d); old[i] += d * (l < .004f ? .96f : .45f); } }
        }
        for (int it = 0; it < 2; it++) for (const auto& l : n.links) if (l.pull >= .9f) { V3 d = s.x[l.b] - s.x[l.a]; float e = len(d), top = l.len * 1.12f; if (e <= top) continue; V3 m = d * ((e - top) / e); if (l.a < W) s.x[l.b] += m * -1.f; else s.x[l.a] += m * .5f, s.x[l.b] += m * -.5f; }  // cloth never stretches: rather a boot shows for a moment
        for (int i = W; i < N; i++) s.v[i] = capped((s.x[i] - old[i]) * (1 / h), 16);
    }
    for (int q = 0; q < W; q++) s.pin[q] = pose[q]; for (int k = 0; k < CAPS; k++) s.ca[k] = body.a[k], s.cb[k] = body.b[k]; if (!sound(s.x, N)) s.begun = false;
}
