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
static void hangPlace(const Costume& c, const Net& n, const Hang& s, const std::vector<BoneMix>& skin, const M34* m, Placed* o) {  // skin and o: one for each tie
    static thread_local Rot now[Net::N], turn[Net::N]; frames(s.x, now); for (int i = 0; i < Net::N; i++) turn[i] = mul(now[i], flip(n.frame[i]));
    for (size_t k = 0; k < n.ties.size(); k++) { const auto& t = n.ties[k]; const CosVert& v = c.v[t.vert]; V3 p = { v.p[0], v.p[1], v.p[2] }, nn = { v.n[0], v.n[1], v.n[2] }, tt = { v.t[0], v.t[1], v.t[2] }; Placed a{}, b{};
        if (t.hang < 1) { const M34 x = mixed(skin[k], m); a = { x.at(p), x.turn(nn), x.turn(tt) }; }
        if (t.hang > 0) for (int i = 0; i < 9; i++) { u16 q = t.node[i]; float w = t.w[i]; b.p += (s.x[q] + turn[q] * (p - n.rest[q])) * w; b.n += (turn[q] * nn) * w; b.t += (turn[q] * tt) * w; }
        float g = t.hang; o[k] = { a.p * (1 - g) + b.p * g, unit(a.n * (1 - g) + b.n * g), unit(a.t * (1 - g) + b.t * g, { 1, 0, 0 }) }; }
}

// ---- The chain: links one after the other between two clasps, each stiff in itself
// What it lies on: the front of the chest in small fields, each with a point of the suit that says how it bends (a chain that only knew its own line sank into him as
// soon as he leaned or it swung, its maker, 25 Dec)
struct Front { enum { W = 15, H = 11, N = W * H }; float x0 = 0, z0 = 0, dx = 1, dz = 1, y[N]; u32 from[N]; bool ok = false; };
static void frontOf(const Costume& c, const std::vector<u16>& links, V3 lo, V3 hi, Front& o) {
    o = {}; std::map<u16, std::pair<V3, V3>> box; for (auto& v : c.v) { V3 p{ v.p[0], v.p[1], v.p[2] }; auto f = box.emplace(v.isl, std::make_pair(p, p)); V3 &a = f.first->second.first, &b = f.first->second.second; a = { std::min(a.x, p.x), std::min(a.y, p.y), std::min(a.z, p.z) }; b = { std::max(b.x, p.x), std::max(b.y, p.y), std::max(b.z, p.z) }; }
    o.x0 = lo.x - .01f; o.dx = (hi.x - lo.x + .02f) / (Front::W - 1); o.z0 = lo.z - .10f; o.dz = (hi.z - lo.z + .14f) / (Front::H - 1); for (int i = 0; i < Front::N; i++) o.y[i] = 9;
    for (size_t t = 0; t + 2 < c.t.size(); t += 3) { const CosVert* q[3] = { &c.v[c.t[t]], &c.v[c.t[t + 1]], &c.v[c.t[t + 2]] }; if (q[0]->kind != 0 || std::find(links.begin(), links.end(), q[0]->isl) != links.end()) continue; auto& b = box[q[0]->isl]; if (len(b.second - b.first) < .2f) continue;  // not the clasps
        V3 p[3]; float x0 = 9, x1 = -9, z0 = 9, z1 = -9; for (int k = 0; k < 3; k++) p[k] = { q[k]->p[0], q[k]->p[1], q[k]->p[2] }, x0 = std::min(x0, p[k].x), x1 = std::max(x1, p[k].x), z0 = std::min(z0, p[k].z), z1 = std::max(z1, p[k].z); if (x1 < o.x0 - o.dx || x0 > hi.x + .01f + o.dx || z1 < o.z0 - o.dz || z0 > hi.z + .04f + o.dz) continue;
        int many = 1 + (int)(std::max(x1 - x0, z1 - z0) / .003f); many = std::min(many, 40); for (int i = 0; i <= many; i++) for (int j = 0; i + j <= many; j++) { float u = (float)i / many, v = (float)j / many; V3 g = p[0] * (1 - u - v) + p[1] * u + p[2] * v; int a = (int)floorf((g.x - o.x0) / o.dx + .5f), e = (int)floorf((g.z - o.z0) / o.dz + .5f); if (a < 0 || a >= Front::W || e < 0 || e >= Front::H) continue; int n = e * Front::W + a; if (g.y < o.y[n]) o.y[n] = g.y, o.from[n] = c.t[t + (u > .5f ? 1 : v > .5f ? 2 : 0)]; } }
    int have = 0; for (int i = 0; i < Front::N; i++) have += o.y[i] < 5; if (have < Front::N * 9 / 10) return; for (int turn = 0; turn < 4; turn++) for (int i = 0; i < Front::N; i++) if (o.y[i] > 5) for (int d : { -1, 1, -(int)Front::W, (int)Front::W }) { int j = i + d; if (j >= 0 && j < Front::N && o.y[j] < 5) { o.y[i] = o.y[j]; o.from[i] = o.from[j]; break; } }
    o.ok = true;
}
static void frontNow(const Costume& c, const Front& f, const BoneMix* mix, const M34* m, const M34& back, V3* d) {  // how far each field has moved this frame, as the chest's bone sees it
    for (int i = 0; i < Front::N; i++) { const CosVert& v = c.v[f.from[i]]; V3 p{ v.p[0], f.y[i], v.p[2] }; d[i] = capped(back.at(skinned(mix[i], m, p)) - p, .08f); }
}
static float frontAt(const Front& f, const V3* d, float x, float z) {  // it slides up and down under the chain as well: so ask for the place that has come here
    auto spot = [&](float x, float z, int& n, float& a, float& b) { a = std::min(Front::W - 1.001f, std::max(0.f, (x - f.x0) / f.dx)); b = std::min(Front::H - 1.001f, std::max(0.f, (z - f.z0) / f.dz)); int i = (int)a, j = (int)b; a -= i; b -= j; n = j * Front::W + i; }; int n; float a, b; V3 e; float x1 = x, z1 = z;
    for (int k = 0; k < 2; k++) { spot(x1, z1, n, a, b); e = (d[n] * (1 - a) + d[n + 1] * a) * (1 - b) + (d[n + Front::W] * (1 - a) + d[n + Front::W + 1] * a) * b; x1 = x - e.x; z1 = z - e.z; }
    spot(x1, z1, n, a, b); const float* q = f.y + n; return (q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[Front::W] * (1 - a) + q[Front::W + 1] * a) * b + e.y;
}
struct Chain { Front front; std::vector<V3> mid, dir, node; std::vector<float> size; std::vector<std::pair<u32, u16>> verts; std::vector<u32> first; bool ok = false; };  // verts: point, link; first: one point of each link, for its bones
static bool chainOf(const Costume& c, const std::vector<u16>& islands, const std::vector<u32>& verts, Chain& o) {  // verts: its points, in the order they are wanted
    if (islands.size() < 3 || islands.size() > 60) return false; o = {}; for (size_t k = 0; k < islands.size(); k++) { V3 s; int n = 0; for (u32 i = 0; i < c.v.size(); i++) if (c.v[i].isl == islands[k]) { if (!n) o.first.push_back(i); s += { c.v[i].p[0], c.v[i].p[1], c.v[i].p[2] }; n++; } if (!n) return false; o.mid.push_back(s * (1.f / n)); }
    size_t n = o.mid.size(); o.node.resize(n + 1); for (size_t i = 1; i < n; i++) o.node[i] = (o.mid[i - 1] + o.mid[i]) * .5f; o.node[0] = o.mid[0] * 2 - o.node[1]; o.node[n] = o.mid[n - 1] * 2 - o.node[n - 1]; for (size_t i = 0; i < n; i++) { V3 d = o.node[i + 1] - o.node[i]; o.size.push_back(len(d)); o.dir.push_back(unit(d)); if (o.size.back() < .002f || o.size.back() > .1f) return false; } for (u32 i : verts) { size_t k = 0; while (k < islands.size() && islands[k] != c.v[i].isl) k++; if (k == islands.size()) return false; o.verts.push_back({ i, (u16)k }); } V3 lo = o.node[0], hi = lo; for (V3 p : o.node) lo = { std::min(lo.x, p.x), 0, std::min(lo.z, p.z) }, hi = { std::max(hi.x, p.x), 0, std::max(hi.z, p.z) }; frontOf(c, islands, lo, hi, o.front); return o.ok = true;
}
struct Dangle { std::vector<V3> x, v; V3 end[2]; double t = 0; bool begun = false; };
static void chainStep(const Chain& c, Dangle& s, const M34& chest, const V3* ends, const Air& air, float dt, const V3* front = nullptr) {  // it lies on the chest, and cannot go into it. front: where that is now
    size_t n = c.node.size(); M34 back; if (!inverse(chest, back)) return; bool fresh = !s.begun || s.x.size() != n || !(dt < .25f) || len(s.end[0] - ends[0]) > .5f;
    if (fresh) { s.x.resize(n); s.v.assign(n, {}); for (size_t i = 0; i < n; i++) s.x[i] = chest.at(c.node[i]); s.end[0] = ends[0]; s.end[1] = ends[1]; s.begun = true; }
    dt = std::min(.05f, std::max(.0005f, fresh ? .016f : dt)); int steps = std::min(10, std::max(1, (int)ceilf(dt / .005f))); float h = dt / steps; V3 felt = air.down - capped(air.pull, 28) * (air.calm ? .25f : .9f), spin = capped(air.spin, 9); static thread_local V3 old[64];
    for (int st = 0; st < steps; st++) { float part = (st + 1.f) / steps; s.t += h; V3 a = s.end[0] + (ends[0] - s.end[0]) * part, b = s.end[1] + (ends[1] - s.end[1]) * part;
        for (size_t i = 1; i + 1 < n; i++) { s.x[i] += cross(spin, s.x[i]) * -h; old[i] = s.x[i]; V3 u = air.calm ? V3{} : air.wind - s.v[i]; s.v[i] += (felt + u * (.05f * len(u))) * h; s.v[i] = s.v[i] * (1 - 1.6f * h); s.x[i] += s.v[i] * h; } s.x[0] = a; s.x[n - 1] = b;
        for (int it = 0; it < 14; it++) { for (size_t k = 0; k + 1 < n; k++) { size_t i = it & 1 ? n - 2 - k : k; V3 d = s.x[i + 1] - s.x[i]; float e = len(d); if (e < 1e-6f) continue; V3 m = d * ((e - c.size[i]) / e); bool pa = !i, pb = i + 2 == n; if (pa) s.x[i + 1] += m * -1.f; else if (pb) s.x[i] += m; else s.x[i] += m * .5f, s.x[i + 1] += m * -.5f; }
            if (it & 1) for (size_t i = 1; i + 1 < n; i++) { V3 p = back.at(s.x[i]); float x = std::min(c.node[n - 1].x, std::max(c.node[0].x, p.x)), y = 9; for (size_t k = 0; k + 1 < n; k++) if (x <= c.node[k + 1].x || k + 2 == n) { float w = (x - c.node[k].x) / std::max(1e-5f, c.node[k + 1].x - c.node[k].x); y = c.node[k].y + (c.node[k + 1].y - c.node[k].y) * w; break; } if (front) y = frontAt(c.front, front, p.x, p.z) - .0095f; if (p.y > y) { p.y = y; V3 q = chest.at(p); old[i] += (q - old[i]) * .15f; s.x[i] = q; } } }
        for (size_t i = 1; i + 1 < n; i++) s.v[i] = capped((s.x[i] - old[i]) * (1 / h), 8); }
    s.end[0] = ends[0]; s.end[1] = ends[1]; if (!sound(s.x.data(), (int)n)) s.begun = false;
}
static void chainPlace(const Costume& c, const Chain& n, const Dangle& s, const M34& chest, Placed* o) {
    static thread_local Rot r[64]; Rot body = straight(chest); size_t k = n.mid.size(); for (size_t i = 0; i < k; i++) r[i] = mul(between(unit(body * n.dir[i]), unit(s.x[i + 1] - s.x[i], body * n.dir[i])), body);
    for (size_t i = 0; i < n.verts.size(); i++) { const CosVert& v = c.v[n.verts[i].first]; u16 l = n.verts[i].second; o[i] = { (s.x[l] + s.x[l + 1]) * .5f + r[l] * (V3{ v.p[0], v.p[1], v.p[2] } - n.mid[l]), r[l] * V3{ v.n[0], v.n[1], v.n[2] }, r[l] * V3{ v.t[0], v.t[1], v.t[2] } }; }
}

// ---- What is worn close and still gives: a hood, a skirt under a belt, sleeves of chainmail. The bones carry it as always; a few dozen places of it swing around
// where the bones hold them, each as far as it may, and the points in between follow those near them. Layers that lie on each other move together.
struct Give { float hold, near1, slow, face, along, lag, soft, out, in1, rough, gust, pull, down; };  // hold: spring back; near1: with its neighbors; slow: damping; face, along: air; lag: left behind when it moves; soft: from this part of its reach it gets stiff; in1: towards the body; down: gravity when it no longer hangs as it was made
static const Give HOOD_GIVE = { 85, 150, 7.5f, .42f, .12f, .45f, .54f, .065f, .008f, .30f, .36f, .7f, 0 }, SKIRT_GIVE = { 42, 170, 3.2f, .26f, .07f, .40f, .6f, .150f, .003f, .10f, .20f, .75f, .8f }, MAIL_GIVE = { 380, 330, 5.5f, .13f, .03f, .42f, .6f, .018f, .005f, .05f, .10f, .9f, .7f };
// What is under a hood: how far the mask reaches from the middle of the head, in every direction. The hood follows the neck more than the head, so without this the
// mask came out through its side whenever he turned his head
struct Shell { enum { W = 96, H = 48 }; V3 mid; std::vector<float> far1; u32 bone = 0; bool ok = false;
    float at(V3 d, float r) const { float a = (atan2f(d.x, -d.y) / 6.2831853f + .5f) * W - .5f, e = std::min(H - 1.001f, std::max(0.f, (asinf(std::min(1.f, std::max(-1.f, d.z / r))) / 3.1415927f + .5f) * H - .5f)); int i = (int)floorf(a), j = (int)e; a -= i; e -= j; int i0 = (i + W) % W, i1 = (i + 1 + W) % W; const float *p = &far1[j * W], *q = p + W; return (p[i0] * (1 - a) + p[i1] * a) * (1 - e) + (q[i0] * (1 - a) + q[i1] * a) * e; } };
static void shellOf(const Costume& c, Shell& o) {
    o = {}; V3 lo{ 9, 9, 9 }, hi{ -9, -9, -9 }; std::map<u32, float> w; int n = 0; for (auto& v : c.v) if (v.kind == 2) { n++; lo = { std::min(lo.x, v.p[0]), std::min(lo.y, v.p[1]), std::min(lo.z, v.p[2]) }; hi = { std::max(hi.x, v.p[0]), std::max(hi.y, v.p[1]), std::max(hi.z, v.p[2]) }; for (int k = 0; k < 8; k++) w[v.b[k]] += v.w[k]; } if (n < 100 || len(hi - lo) > .6f) return;
    float best = 0; for (auto& x : w) if (x.second > best) best = x.second, o.bone = x.first; o.mid = { (lo.x + hi.x) * .5f, (lo.y + hi.y) * .5f, (lo.z + hi.z) * .5f }; const int W = Shell::W, H = Shell::H; std::vector<float> a(W * H), b(W * H);
    for (size_t t = 0; t + 2 < c.t.size(); t += 3) { if (c.v[c.t[t]].kind != 2 || c.v[c.t[t + 1]].kind != 2 || c.v[c.t[t + 2]].kind != 2) continue; V3 p[3]; for (int k = 0; k < 3; k++) { const CosVert& v = c.v[c.t[t + k]]; p[k] = V3{ v.p[0], v.p[1], v.p[2] } - o.mid; } int many = std::min(30, 1 + (int)(std::max(len(p[1] - p[0]), len(p[2] - p[0])) / .002f));
        for (int i = 0; i <= many; i++) for (int j = 0; i + j <= many; j++) { float u = (float)i / many, v = (float)j / many; V3 g = p[0] * (1 - u - v) + p[1] * u + p[2] * v; float r = len(g); if (r < .01f) continue; int x = std::min(W - 1, (int)((atan2f(g.x, -g.y) / 6.2831853f + .5f) * W)), y = std::min(H - 1, (int)((asinf(std::min(1.f, std::max(-1.f, g.z / r))) / 3.1415927f + .5f) * H)); a[y * W + x] = std::max(a[y * W + x], r); } }
    // the farthest around, then the average of that: never less than what is there, and no steps
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { float m = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) m = std::max(m, a[std::min(H - 1, std::max(0, y + j)) * W + (x + i + W) % W]); b[y * W + x] = m; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { float m = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) m += b[std::min(H - 1, std::max(0, y + j)) * W + (x + i + W) % W]; a[y * W + x] = m / 9; } o.far1 = a; o.ok = true;
}
struct Soft { Shell shell; std::vector<float> room; enum { N = 64 }; int n = 0; Give g{}; u32 from[N]; V3 rest[N], out[N]; float most[N], leg[N][2]; bool legs = false; std::vector<u16> near1[N]; struct Tie { u32 vert; u8 node[4]; float w[4], give, deep, leg[2]; }; std::vector<Tie> ties; std::vector<u32> tri; bool ok = false; };
static V3 pointOf(const CosVert& v) { return { v.p[0], v.p[1], v.p[2] }; }
static float smooth(float a, float b, float x) { x = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return x * x * (3 - 2 * x); }
// How a place lies to a thigh, and how far off it has to stay: the leg itself, without the room the cape keeps from it
static V3 fromLeg(V3 p, V3 a, V3 b, float& r) { V3 d = b - a; float t = std::min(1.f, std::max(0.f, dot(p - a, d) / std::max(1e-6f, dot(d, d)))); r = .138f - .034f * t; return p - (a + d * t); }
// verts: its points in the order they are wanted; tri: triangles over those; loose: which of them give at all; reach: how much of the full way a place may go; out: away from the body; deep: how far below where it hangs from
template <class L, class R, class O, class D> static bool softNodes(const Costume& c, const std::vector<u32>& verts, const std::vector<u32>& tri, Soft& o, const Give& g, int many, L loose, R reach, O out, D deep) {
    std::vector<u32> in; for (u32 i : verts) if (loose(i)) in.push_back(i); if ((int)in.size() < many * 2 || many > Soft::N) return false; o.n = many; o.g = g; std::vector<float> far1(in.size(), 9); size_t next = 0;
    for (int k = 0; k < many; k++) { o.from[k] = in[next]; V3 p = o.rest[k] = pointOf(c.v[in[next]]); o.out[k] = unit(out(p)); o.most[k] = g.out * reach(p); size_t best = 0; for (size_t i = 0; i < in.size(); i++) { far1[i] = std::min(far1[i], len(pointOf(c.v[in[i]]) - p)); if (far1[i] > far1[best]) best = i; } next = best; }
    for (int k = 0; k < many; k++) { std::vector<std::pair<float, u16>> d; for (int j = 0; j < many; j++) if (j != k) d.push_back({ len(o.rest[j] - o.rest[k]), (u16)j }); std::sort(d.begin(), d.end()); o.near1[k].clear(); for (int j = 0; j < 6; j++) o.near1[k].push_back(d[j].second); }
    for (int k = 0; k < many; k++) for (int q = 0; q < 2; q++) { const Cap& cp = caps()[4 + q]; float rr, e = len(fromLeg(o.rest[k], cp.a, cp.b, rr)); o.leg[k][q] = std::min(1.f, e / rr); }
    std::vector<char> may(c.v.size()); for (u32 i : in) may[i] = 1; o.ties.clear();
    for (u32 i : verts) { V3 p = pointOf(c.v[i]); Soft::Tie t{}; t.vert = i; t.give = may[i] ? smooth(0, .25f, reach(p)) : 0; t.deep = std::max(.05f, deep(p)); for (int q = 0; q < 2; q++) { const Cap& cp = caps()[4 + q]; float rr, e = len(fromLeg(p, cp.a, cp.b, rr)); t.leg[q] = std::min(1.f, e / rr); } std::vector<std::pair<float, int>> d; for (int j = 0; j < many; j++) d.push_back({ len(o.rest[j] - p), j }); std::partial_sort(d.begin(), d.begin() + 5, d.end()); float sum = 0; for (int j = 0; j < 4; j++) { t.node[j] = (u8)d[j].second; float q = 1 - d[j].first / (d[4].first + 1e-5f); t.w[j] = q * q + 1e-6f; sum += t.w[j]; } for (auto& w : t.w) w /= sum; o.ties.push_back(t); }
    o.tri.clear(); for (size_t q = 0; q + 2 < tri.size(); q += 3) if (o.shell.ok || o.ties[tri[q]].give > 0 || o.ties[tri[q + 1]].give > 0 || o.ties[tri[q + 2]].give > 0) o.tri.insert(o.tri.end(), { tri[q], tri[q + 1], tri[q + 2] });  // whose light changes
    return o.ok = true;
}
static bool softOf(const Costume& c, const std::vector<u32>& verts, const std::vector<u32>& tri, Soft& o) {  // a hood: nailed at the crown, and its hem lies under the cape's collar
    V3 top{ 0, 0, -9 }; float low = 9; for (u32 i : verts) if (c.v[i].kind == 3) { V3 p = pointOf(c.v[i]); if (p.z > top.z) top = p; low = std::min(low, p.z); } if (top.z - low < .15f || top.z - low > .7f) return false; top.x = 0; V3 mid = { 0, top.y - .01f, top.z - .15f }; shellOf(c, o.shell);
    if (o.shell.ok) {  // how much room each point keeps: layers that lie on each other stay in their order
        std::vector<float> gap(verts.size(), 9); o.room.assign(verts.size(), 9); for (size_t i = 0; i < verts.size(); i++) { V3 d = pointOf(c.v[verts[i]]) - o.shell.mid; float l = len(d), f = o.shell.at(d, l); if (f > .03f) gap[i] = l - f; }
        for (size_t i = 0; i < verts.size(); i++) { V3 p = pointOf(c.v[verts[i]]); float least = 9; for (size_t j = 0; j < verts.size(); j++) if (gap[j] < least && len(pointOf(c.v[verts[j]]) - p) < .02f) least = gap[j]; o.room[i] = least > 5 ? .003f : std::min(.003f + std::min(.012f, std::max(0.f, (gap[i] > 5 ? 0 : gap[i]) - least)), std::max(.0005f, gap[i])); } }
    return softNodes(c, verts, tri, o, HOOD_GIVE, 56, [&](u32 i) { return c.v[i].kind == 3; }, [&](V3 p) { return smooth(.045f, .17f, len(p - top)) * smooth(low + .015f, low + .10f, p.z); }, [&](V3 p) { return p - mid; }, [](V3) { return 9.f; });
}
static bool skirtOf(const Costume& c, const std::vector<u32>& verts, const std::vector<u32>& tri, Soft& o) {  // a skirt: fast under the belt, the lower the freer. It swings on its upper edge, so its hem rises when it goes out
    float top = -9, low = 9; V3 mid; for (u32 i : verts) { V3 p = pointOf(c.v[i]); top = std::max(top, p.z); low = std::min(low, p.z); mid += p; } mid = mid * (1.f / std::max<size_t>(1, verts.size())); float belt = top - .025f; if (top - low < .12f || top - low > .9f) return false;
    o.legs = true; return softNodes(c, verts, tri, o, SKIRT_GIVE, 60, [](u32) { return true; }, [=](V3 p) { return std::min(1.f, std::max(0.f, (belt - p.z) / .36f)); }, [=](V3 p) { return V3{ p.x, (p.y - mid.y) * 1.4f, 0 }; }, [=](V3 p) { return belt - p.z; });
}
static bool mailOf(const Costume& c, const std::vector<u32>& verts, const std::vector<u32>& tri, Soft& o) {  // sleeves of chainmail: fast under the shoulder plates and in the gauntlets, loose between them
    V3 a[2], b[2]; for (int k = 0; k < 2; k++) { a[k] = caps()[8 + k].a; b[k] = caps()[8 + k].b; } auto along = [=](V3 p) { int k = p.x < 0; V3 d = b[k] - a[k]; return dot(p - a[k], d) / dot(d, d); };
    return softNodes(c, verts, tri, o, MAIL_GIVE, 48, [&](u32 i) { V3 p = pointOf(c.v[i]); float t = along(p); return fabsf(p.x) > .18f && t > .1f && t < 1.02f; }, [=](V3 p) { float t = along(p); return fabsf(p.x) < .18f ? 0 : smooth(.12f, .5f, t) * smooth(1.f, .72f, t); }, [=](V3 p) { int k = p.x < 0; return p - (a[k] + (b[k] - a[k]) * along(p)); }, [](V3) { return 9.f; });
}
struct Swing { V3 d[Soft::N], v[Soft::N], was[Soft::N]; double t = 0; bool begun = false; };
static void softStep(const Soft& s, Swing& w, const BoneMix* mix, const M34* m, const Air& air, float dt, const Limbs* body = nullptr) {  // mix: the bones of each place; body: the thighs push a skirt
    static thread_local V3 at[Soft::N], out[Soft::N], old[Soft::N], sag[Soft::N]; const Give& g = s.g; const int N = s.n; for (int k = 0; k < N; k++) at[k] = skinned(mix[k], m, s.rest[k]), out[k] = unit(skinTurn(mix[k], m, s.out[k])), sag[k] = g.down > 0 && !air.calm ? (air.down - skinTurn(mix[k], m, { 0, 0, -9.81f })) * g.down : V3{};
    bool fresh = !w.begun || !(dt < .25f) || len(at[0] - w.was[0]) > .6f; if (fresh) { for (int k = 0; k < N; k++) w.d[k] = w.v[k] = {}, w.was[k] = at[k]; w.begun = true; }
    dt = std::min(.05f, std::max(.0005f, fresh ? .016f : dt)); int steps = std::min(10, std::max(1, (int)ceilf(dt / .0055f))); float h = dt / steps, blow = len(air.wind), rough = air.calm ? 0 : g.rough + g.gust * std::min(blow, 9.f), run = 1 + .20f * std::min(blow, 10.f); V3 spin = capped(air.spin, 9), pull = capped(air.pull, 28) * (air.calm ? .2f : g.pull);
    for (int st = 0; st < steps; st++) { w.t += h; float te = (float)fmod(w.t, 1000.), gust = gustAt(w.t + 3); V3 past = air.calm ? V3{} : air.wind * (1 + (gust - 1) * std::min(1.f, 2.5f / (blow + .01f))); memcpy(old, w.d, sizeof old);
        for (int k = 0; k < N; k++) { V3 &d = w.d[k], &v = w.v[k], r = s.rest[k], n = out[k]; float most = s.most[k]; if (most < .0004f) { d = v = {}; continue; } V3 lag = ((at[k] - w.was[k]) * (1.f / steps) + cross(spin, at[k]) * h) * g.lag; d += lag * -1.f;
            float wave = sinf(17 * r.y + 9 * r.z - 8.5f * run * te + 5 * r.x) + .7f * sinf(26 * r.y - 14 * r.z - 13.1f * run * te - 11 * r.x + 1.f) + .4f * sinf(31 * r.x + 5.3f * run * te); V3 u = past + n * (rough * wave) - v; float un = dot(u, n); V3 near2; for (u16 j : s.near1[k]) near2 += old[j]; near2 = near2 * (1.f / s.near1[k].size()) - d;
            V3 f = capped(n * (g.face * fabsf(un) * un) + (u - n * un) * (g.along * std::min(4.f, len(u))), 60) - pull + sag[k] - d * g.hold + near2 * g.near1; float l = len(d), stiff = most * g.soft; if (l > stiff) f = f - d * ((900 + g.hold) * (l - stiff) / l); v += f * h; v = v * (1 - std::min(.5f, g.slow * h)); d += v * h;
            float in1 = -dot(d, n); if (in1 > g.in1) { d += n * (in1 - g.in1); float vi = dot(v, n); if (vi < 0) v += n * -vi; } if (len(d) > most) { V3 e = unit(d); d = e * most; float ve = dot(v, e); if (ve > 0) v += e * -ve; }
            if (s.legs && body) for (int q = 0; q < 2; q++) { float rr; V3 e = fromLeg(at[k] + d, body->a[4 + q], body->b[4 + q], rr); float l2 = len(e); rr *= s.leg[k][q]; if (l2 >= rr || l2 < 1e-4f) continue; e = unit(e * (1 / l2) + n * .35f); d += e * (rr - l2); d = capped(d, .30f); float ve = dot(v, e); if (ve < 0) v += e * -ve; } } }  // the body is under it
    for (int k = 0; k < N; k++) w.was[k] = at[k]; if (!sound(w.d, N)) w.begun = false;
}
static void softPlace(const Costume& c, const Soft& s, const Swing& w, const std::vector<BoneMix>& skin, const M34* m, Placed* o, const Limbs* body = nullptr, const M34* head = nullptr) {  // head: the bone the mask is on
    size_t n = s.ties.size(); M34 back; bool shell = s.shell.ok && head && inverse(*head, back); static thread_local std::vector<V3> p, a, b; p.resize(n); a.assign(n, {}); b.assign(n, {}); for (size_t i = 0; i < n; i++) { const auto& t = s.ties[i]; const CosVert& v = c.v[t.vert]; const M34 x = mixed(skin[i], m); p[i] = x.at(pointOf(v)); V3 d; if (t.give > 0) { for (int k = 0; k < 4; k++) d += w.d[t.node[k]] * t.w[k]; if (t.deep < 5) d += x.turn({ 0, 0, 1 }) * (dot(d, d) / (2 * t.deep)); } d = p[i] + d * t.give; if (s.legs && body && t.give > 0) for (int q = 0; q < 2; q++) { float rr; V3 e = fromLeg(d, body->a[4 + q], body->b[4 + q], rr); float l2 = len(e); rr *= t.leg[q]; if (l2 < rr && l2 > 1e-4f) d += e * ((rr - l2) / l2 * t.give); }
        if (shell) { V3 q = back.at(d) - s.shell.mid; float l = len(q); if (l > .02f && l < .30f) { float f = s.shell.at(q, l); if (f > .03f && l < f + s.room[i]) d = head->at(s.shell.mid + q * ((f + s.room[i]) / l)); } }
        o[i] = { d, x.turn({ v.n[0], v.n[1], v.n[2] }), x.turn({ v.t[0], v.t[1], v.t[2] }) }; }
    for (size_t t = 0; t + 2 < s.tri.size(); t += 3) { u32 x = s.tri[t], y = s.tri[t + 1], z = s.tri[t + 2]; V3 q = cross(p[y] - p[x], p[z] - p[x]), r = cross(o[y].p - o[x].p, o[z].p - o[x].p); a[x] += q; a[y] += q; a[z] += q; b[x] += r; b[y] += r; b[z] += r; }  // the light on it turns as much as its surface does
    for (size_t i = 0; i < n; i++) { V3 nn = unit(o[i].n); if ((shell || s.ties[i].give > 0) && dot(a[i], a[i]) > 0 && dot(b[i], b[i]) > 0) nn = unit(nn + unit(b[i]) - unit(a[i]), nn); o[i].n = nn; o[i].t = unit(o[i].t - nn * dot(nn, o[i].t), { 1, 0, 0 }); }
}
