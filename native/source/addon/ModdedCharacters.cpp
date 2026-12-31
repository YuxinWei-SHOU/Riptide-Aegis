// SPDX-License-Identifier: GPL-3.0-or-later
// ModdedCharacters: a "Custom" section in the character list of Modmee's editor, under Jason and Lucia.
// Everything here is our own code, and no file of Modmee is changed. Modmee paints its editor as one picture and hands it to Windows
// (UpdateLayeredWindow). We are asked first: when the picture shows the character list, the part from the heading above "Any person"
// on is moved down and our section is painted in between. Mouse clicks are moved by as much, so everything of Modmee's still works.
// If the picture is not the list, or looks different some day, it goes on to Windows untouched.
// Choosing somebody sends one line of text to the framework (CompanionParts.asi):
//   "companion_parts:choose"  "<jason or lucia> <character, or off>"
// and what there is to choose comes from the framework in "companion_parts:characters" (see READ ME of the framework).
// vise.h is VISE's own header (MIT, (c) 2026 letilav0).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>
#include "vise.h"

// ---- What the framework told
struct Entry { std::string look, whose, name; };
struct State { std::vector<Entry> all; std::string on[2]; bool can = false, heard = false; };  // on: Jason's, Lucia's
static const char* const LEAD[2] = { "jason", "lucia" };
static std::vector<std::string> cut(std::string_view s, char by) {
    std::vector<std::string> o; while (true) { size_t p = s.find(by); o.emplace_back(s.substr(0, p)); if (p == s.npos) return o; s.remove_prefix(p + 1); }
}
static bool plain(const std::string& s) { return !s.empty() && s.size() <= 40 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }); }
static bool understand(std::string_view j, State& s) {  // "<jason's or -> <lucia's or -> <1 or 0>|look;whose;name|..."
    if (j.size() < 2 || j.size() > 20000 || j.front() != '"' || j.back() != '"') return false;
    auto parts = cut(j.substr(1, j.size() - 2), '|'); auto h = cut(parts[0], ' '); if (h.size() != 3) return false;
    State n; n.heard = true; n.can = h[2] == "1"; for (int i = 0; i < 2; i++) if (plain(h[i])) n.on[i] = h[i];
    for (size_t i = 1; i < parts.size() && n.all.size() < 200; i++) { auto e = cut(parts[i], ';'); if (e.size() == 3 && plain(e[0]) && !e[2].empty() && e[2].size() <= 40 && (e[1] == "jason" || e[1] == "lucia" || e[1] == "anyone")) n.all.push_back({ e[0], e[1], e[2] }); }
    s = n; return true;
}
// ---- The cards: one for every lead a character can be put on, or one that says what is wrong
struct Card { int lead = 0; std::string look, name, sub; bool on = false, press = false; bool operator==(const Card&) const = default; };
static std::vector<Card> cardsOf(const State& s, bool waited) {
    static const char* const LEADS[2] = { "Jason", "Lucia" }; std::vector<Card> r;
    if (!s.heard) return { { 0, "", waited ? "Framework missing" : "One moment", waited ? "Install the Modded Characters Framework, then restart the game" : "Asking for the characters" } };
    if (!s.can) return { { 0, "", "Not in this game version", "The framework cannot put heads on here. See vise.log" } };
    for (int l = 0; l < 2; l++) for (auto& e : s.all) if (e.whose == LEAD[l] || e.whose == "anyone") { bool on = s.on[l] == e.look; r.push_back({ l, e.look, e.name, on ? std::string("On ") + LEADS[l] + " now - press to take off" : std::string("Press to put on ") + LEADS[l], on, true }); }
    if (r.empty()) r.push_back({ 0, "", "No characters yet", "Put their folders into companion-parts\\characters" });
    return r;
}

static const vise_host_api_v1* H;
static std::mutex g_mx; static State g_state; static std::vector<std::string> g_send; static std::atomic<bool> g_quit{ false }, g_waited{ false }; static std::atomic<DWORD> g_seen{ 0 }; static std::atomic<int> g_found{ 0 }; static HANDLE g_thread;
static void log1(const std::string& s) { H->log(H->ctx, VISE_LOG_INFO, { s.data(), s.size() }); }
static std::vector<Card> cardsNow() { std::lock_guard<std::mutex> l(g_mx); return cardsOf(g_state, g_waited); }

// ---- Where things are in the editor's picture (sizes at a height of 1080, as seen on screen)
enum { HEADING = 44, CARD = 84 };
struct Place { float s = 1; int x0 = 0, x1 = 0, a = 0, b = 0, top = 0, bottom = 0, wide = 0; int px(float v) const { return (int)std::lround(v * s); } };  // x0..x1: the cards; a..b: what is moved; top..bottom: the list
static Place placeOf(int W, int H1) {
    Place p; p.s = std::clamp(H1 / 1080.f, .75f, 2.5f); p.wide = std::clamp(W * 37 / 100, p.px(640), p.px(860)); p.x0 = p.px(96) + p.px(28); p.x1 = p.wide - p.px(34); p.a = p.x0 - p.px(6); p.b = p.x1 + p.px(5); p.top = p.px(124) + p.px(44); p.bottom = H1 - p.px(96) - p.px(44) - p.px(14); return p;
}
struct Pic { uint32_t* p = nullptr; int W = 0, H = 0; uint32_t at(int x, int y) const { return p[(size_t)y * W + x]; } };
static bool isGold(uint32_t c) { int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255; return r > 195 && g > 145 && g < 225 && b < 125 && r - b > 100; }
static bool isPink(uint32_t c) { int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255; return r > 150 && r - g > 70 && r - b > 40 && b > g; }
static bool isLine(uint32_t c) { int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255; return std::min({ r, g, b }) > 170; }
// The heading above "Any person": its circle is the only golden one, and a short pink line closes the heading above it. -1: not this page.
static int findHeading(const Pic& p, const Place& L) {
    if (p.H <= L.bottom || L.bottom <= L.top || L.wide > p.W) return -1; int x = L.x0 + L.px(23), run = 0;
    for (int y = L.top; y <= L.bottom; y++) {
        if (y < L.bottom && isGold(p.at(x, y)) && isGold(p.at(x + L.px(1), y))) { run++; continue; }
        if (run >= L.px(18) && run <= L.px(44)) {
            int mid = y - run / 2; if (isGold(p.at(x + L.px(42), mid))) for (int k = 0; k < 2; k++) {  // (a card of an edited person may stand in between)
                int end = mid - L.px(CARD / 2) - k * L.px(CARD), hit = 0; for (int q = end - L.px(7); q <= end; q++) if (q >= L.top && isPink(p.at(L.x0 + L.px(8), q)) && isPink(p.at(L.x0 + L.px(28), q)) && !isPink(p.at(L.x0 + L.px(38), q))) hit = q;
                if (hit) return hit + 1 + L.px(2) - L.px(HEADING);
            }
        }
        run = 0;
    }
    return -1;
}
static bool atTop(const Pic& p, const Place& L) {  // the search box stands where the list begins
    int n = 0; for (int y = L.top + L.px(46); y <= L.top + L.px(66); y++) { bool all = true; for (int k = 1; k < 10 && all; k++) all = isLine(p.at(L.x0 + (L.x1 - L.x0) * k / 10, y)); n += all; } return n > 0 && n <= L.px(5);
}

// ---- Painting the section, in the look of the page around it
struct Paint {
    ID2D1Factory* f = nullptr; IDWriteFactory* w = nullptr; ID2D1DCRenderTarget* t = nullptr; IDWriteTextFormat* fmt[5] = {}; float s = 0; HDC dc = nullptr; HBITMAP bmp = nullptr; HGDIOBJ old = nullptr; uint32_t* bits = nullptr; int W = 0, H = 0;
    std::vector<Card> cards; int hover = -2; std::vector<uint32_t> back;
    template <class T> static void drop(T*& p) { if (p) p->Release(); p = nullptr; }
    void close() { for (auto& x : fmt) drop(x); drop(t); drop(w); drop(f); if (dc) { SelectObject(dc, old); DeleteDC(dc); } if (bmp) DeleteObject(bmp); *this = Paint(); }
    bool ready(int w1, int h1, float s1) {
        if (!f && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &f))) return false;
        if (!w && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&w))) return false;
        const auto kind = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96); if (!t && FAILED(f->CreateDCRenderTarget(&kind, &t))) return false;
        if (s != s1) {
            struct F { const wchar_t* n; DWRITE_FONT_WEIGHT b; DWRITE_FONT_STRETCH c; float px; } d[5] = { { L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_NORMAL, 15 }, { L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_CONDENSED, 21 }, { L"Segoe UI", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16 }, { L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_CONDENSED, 17 }, { L"Segoe MDL2 Assets", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16 } };
            for (int i = 0; i < 5; i++) { drop(fmt[i]); if (FAILED(w->CreateTextFormat(d[i].n, nullptr, d[i].b, DWRITE_FONT_STYLE_NORMAL, d[i].c, d[i].px * s1, L"en-us", &fmt[i]))) { s = 0; return false; } fmt[i]->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); fmt[i]->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); }
            s = s1; hover = -2;
        }
        if (w1 != W || h1 != H || !bits) {
            if (dc) { SelectObject(dc, old); DeleteDC(dc); dc = nullptr; } if (bmp) DeleteObject(bmp); bmp = nullptr; bits = nullptr; W = H = 0; hover = -2;
            BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w1, -h1, 1, 32, BI_RGB }; dc = CreateCompatibleDC(nullptr); if (!dc) return false; bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&bits, nullptr, 0); if (!bmp) { DeleteDC(dc); dc = nullptr; return false; } old = SelectObject(dc, bmp); W = w1; H = h1;
        }
        return true;
    }
    // line: one empty line of the page, as the background
    bool draw(const Place& L, const std::vector<Card>& c, int over, const uint32_t* line) {
        int w1 = L.b - L.a, h1 = L.px(HEADING) + (int)c.size() * L.px(CARD); if (!ready(w1, h1, L.s)) return false; if (c == cards && over == hover && back.size() == (size_t)w1 && !memcmp(back.data(), line, w1 * 4ull)) return true;
        GdiFlush(); for (int y = 0; y < h1; y++) memcpy(bits + (size_t)y * w1, line, w1 * 4ull);
        RECT r{ 0, 0, w1, h1 }; if (FAILED(t->BindDC(dc, &r))) { drop(t); return false; } t->BeginDraw(); t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); ID2D1SolidColorBrush* b = nullptr; if (FAILED(t->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &b))) { t->EndDraw(); drop(t); return false; }
        auto ink = [&](float R, float G, float B, float A) { b->SetColor(D2D1::ColorF(R, G, B, A)); return b; }; auto white = [&](float A) { return ink(1, 1, 1, A); };
        auto word = [&](int k, const std::wstring& q, float x, float y, float ww, float hh, DWRITE_TEXT_ALIGNMENT al) { if (ww < 2) return; fmt[k]->SetTextAlignment(al); t->DrawText(q.c_str(), (UINT32)q.size(), fmt[k], D2D1::RectF(x, y, x + ww, y + hh), b, D2D1_DRAW_TEXT_OPTIONS_CLIP); };
        auto wide = [](const std::string& q) { return std::wstring(q.begin(), q.end()); }; auto big = [&](std::string q) { for (char& x : q) if (x >= 'a' && x <= 'z') x -= 32; return wide(q); };
        const float z = L.s, x0 = float(L.x0 - L.a), x1 = float(L.x1 - L.a), wd = x1 - x0, hd = (float)L.px(HEADING), ch = (float)L.px(CARD);
        white(.5f); word(0, L"CUSTOM", x0 + 4 * z, 12 * z, wd - 8 * z, hd - 14 * z, DWRITE_TEXT_ALIGNMENT_LEADING); t->FillRectangle(D2D1::RectF(x0 + 4 * z, hd - 4 * z, x0 + 32 * z, hd - 2 * z), ink(1, .42f, .6f, 1));
        for (size_t i = 0; i < c.size(); i++) {
            const Card& k = c[i]; float y = hd + i * ch; D2D1_ROUNDED_RECT rr{ D2D1::RectF(x0, y + 4 * z, x1, y + ch - 4 * z), 8 * z, 8 * z }; t->FillRoundedRectangle(rr, white(k.press && over == (int)i ? .12f : .045f));
            if (k.on) { D2D1_ROUNDED_RECT e{ D2D1::RectF(x0 + z, y + 5 * z, x1 - z, y + ch - 5 * z), 7 * z, 7 * z }; t->DrawRoundedRectangle(e, white(.55f), 2 * z); }
            float r1 = 26 * z, cx = x0 + 18 * z + r1, cy = y + ch / 2; t->FillEllipse(D2D1::Ellipse({ cx, cy }, r1, r1), k.press ? ink(.62f, .55f, 1, .92f) : white(.25f)); t->FillEllipse(D2D1::Ellipse({ cx, cy - r1 * .22f }, r1 * .3f, r1 * .3f), ink(.06f, .065f, .08f, .55f));
            { ID2D1EllipseGeometry* g = nullptr; if (SUCCEEDED(f->CreateEllipseGeometry(D2D1::Ellipse({ cx, cy }, r1, r1), &g))) { t->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), g), nullptr); t->FillEllipse(D2D1::Ellipse({ cx, cy + r1 * .78f }, r1 * .62f, r1 * .5f), ink(.06f, .065f, .08f, .55f)); t->PopLayer(); g->Release(); } }
            float bw = k.on ? 48 * z : k.press ? 30 * z : 0, bx = x1 - 16 * z - bw, tx = cx + r1 + 20 * z;
            if (k.on) { D2D1_ROUNDED_RECT p{ D2D1::RectF(bx, cy - 14 * z, bx + bw, cy + 14 * z), 14 * z, 14 * z }; t->FillRoundedRectangle(p, white(1)); ink(.06f, .065f, .08f, 1); word(3, L"ON", bx, cy - 14 * z, bw, 28 * z, DWRITE_TEXT_ALIGNMENT_CENTER); } else if (k.press) { white(.6f); word(4, L"\xE76C", bx, y, bw, ch, DWRITE_TEXT_ALIGNMENT_CENTER); }
            white(1); word(1, big(k.name), tx, y + 12 * z, bx - tx - 12 * z, 32 * z, DWRITE_TEXT_ALIGNMENT_LEADING); white(.56f); word(2, wide(k.sub), tx, y + 42 * z, bx - tx - 12 * z, 28 * z, DWRITE_TEXT_ALIGNMENT_LEADING);
        }
        b->Release(); if (FAILED(t->EndDraw())) { drop(t); hover = -2; return false; } GdiFlush(); cards = c; hover = over; back.assign(line, line + w1); return true;
    }
};

// ---- What is on screen now. Only the editor's own window thread uses this.
struct Now { bool on = false, top = false, down = false; int heading = 0, D = 0, E = 0, hover = -1, W = 0, H = 0; Place L; std::vector<Card> cards; std::vector<uint32_t> was; Paint paint; } n;
// Scrolling: E is how far our own section has been scrolled over, 0 to its height D. Down: first ours, then Modmee's list. Up: the other way
// around. So the list always has every line that is needed: above the section it is moved up by E, below it down by D - E.
static int split() { return n.heading - n.E; }  // where the section begins on screen
static int toList(int y) { return y < split() ? y + n.E : y - n.D + n.E; }
static bool inList(int x, int y) { return n.on && x >= n.L.a && x < n.L.b && y >= n.L.top && y < n.L.bottom; }
static bool inSection(int x, int y) { return inList(x, y) && y >= split() && y < split() + n.D; }
static int cardAt(int x, int y) { if (!inSection(x, y) || x < n.L.x0 || x >= n.L.x1) return -1; int q = y - split() - n.L.px(HEADING); if (q < 0) return -1; q /= n.L.px(CARD); return q < (int)n.cards.size() ? q : -1; }
static std::atomic<bool> g_there{ false }; static std::atomic<int> g_focus{ -1 };  // the section is on screen; the card the keys or the pad are on, -1: none
static void put(const Pic& p) {
    Place L = placeOf(p.W, p.H); int y = findHeading(p, L); bool was = n.on; n.on = false; if (y < L.top) { if (y == -1 || y + L.px(HEADING) <= L.top) return; }
    int empty = y + L.px(3); if (empty < L.top) empty = L.top; if (empty >= y + L.px(10)) return;  // (the heading is all but gone: nothing of ours to see)
    n.cards = cardsNow(); if (!was || p.W != n.W || p.H != n.H) n.E = 0, n.hover = -1; n.L = L; n.W = p.W; n.H = p.H; n.heading = y; n.D = L.px(HEADING) + (int)n.cards.size() * L.px(CARD); n.top = atTop(p, L); n.E = n.top ? std::min(n.E, n.D) : n.D; if (n.hover >= (int)n.cards.size()) n.hover = -1;
    int w = L.b - L.a, h = L.bottom - L.top; if (!n.paint.draw(L, n.cards, n.hover, p.p + (size_t)empty * p.W + L.a)) return;
    n.was.resize((size_t)w * h); for (int i = 0; i < h; i++) memcpy(&n.was[(size_t)i * w], p.p + (size_t)(L.top + i) * p.W + L.a, w * 4ull); n.on = true;
    for (int i = 0; i < h; i++) { int at = L.top + i, q = at - split(); const uint32_t* from; if (q >= 0 && q < n.D) from = n.paint.bits + (size_t)q * w; else { int o = toList(at) - L.top; if (o < 0 || o >= h) continue; from = &n.was[(size_t)o * w]; } memcpy(p.p + (size_t)at * p.W + L.a, from, w * 4ull); }
    g_seen = GetTickCount() | 1; g_found++;
}
static void press(const Card& c) { std::lock_guard<std::mutex> l(g_mx); if (c.press && g_send.size() < 8) g_send.push_back(std::string("\"") + LEAD[c.lead] + " " + (c.on ? "off" : c.look) + "\""); }

// ---- The mouse: ours in the section, moved for Modmee below and above it
static std::atomic<WNDPROC> g_front{ nullptr }; static std::atomic<HWND> g_wnd{ nullptr };
static void again(HWND w) { if (GetCapture() != w) PostMessageW(w, WM_CAPTURECHANGED, 0, 0); }  // "the mouse was let go": the editor paints its page anew at that
enum { FOCUS = WM_APP + 0x5D1 };
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    WNDPROC next = g_front; if (m == WM_NCDESTROY) { n.on = false; g_there = false; g_focus = -1; n.paint.close(); g_wnd = nullptr; }
    if (m == FOCUS) {  // the card the pad is on is lit and scrolled to; past the section Modmee's own list is where it was
        int f = (int)a - 1; if (n.on) { n.hover = f; if (f >= 0) n.E = std::clamp(n.heading + n.L.px(HEADING) + (f + 1) * n.L.px(CARD) - n.L.bottom, 0, n.D); else n.E = b == 1 ? n.D : 0; again(w); } return 0;
    }
    static LPARAM at = -1; if (m == WM_MOUSEMOVE && g_focus >= 0) { if (at == b) return 0; g_focus = -1; }  // Windows also says "moved" when it did not
    if (m == WM_MOUSEMOVE) at = b;
    if (n.on && IsWindowVisible(w)) switch (m) {
    case WM_MOUSEWHEEL: { POINT p{ GET_X_LPARAM(b), GET_Y_LPARAM(b) }; ScreenToClient(w, &p); int d = GET_WHEEL_DELTA_WPARAM(a), step = d * n.L.px(58) / 120; if (p.x < n.L.px(96) || p.x >= n.L.wide || p.y < n.L.top) break;
        if ((step < 0 && n.E < n.D) || (step > 0 && n.top && n.E > 0)) { n.E = std::clamp(n.E - step, 0, n.D); n.hover = -1; again(w); return 0; } break; }
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        int x = GET_X_LPARAM(b), y = GET_Y_LPARAM(b), c = cardAt(x, y); if (m == WM_LBUTTONUP && n.down) { n.down = false; return 0; } if (GetCapture() == w) break;
        if (c >= 0 && !n.cards[c].press) c = -1; if (m == WM_MOUSEMOVE && c != n.hover) { n.hover = c; again(w); }
        if (inSection(x, y)) { if (m != WM_MOUSEMOVE) { if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) { n.down = true; if (c >= 0) press(n.cards[c]), again(w); } return 0; } b = MAKELPARAM(x, std::max(n.L.top, n.heading + n.L.px(4))); }  // (over Modmee's own heading: none of its cards lights up)
        else if (inList(x, y)) b = MAKELPARAM(x, toList(y));
        break; }
    }
    return next ? CallWindowProcW(next, w, m, a, b) : DefWindowProcW(w, m, a, b);
}

// ---- Keys and pad. A Modmee that knows us asks here before it moves its own selection. where: that is above (0) or below (1) our section,
// -1: another page. move: 1 down, -1 up, 0 none; only said when the next step leads into the section, or while we have the focus.
// Answer: 0 not ours, 1 we have the focus, 2 left at the bottom, 3 left at the top.
extern "C" __declspec(dllexport) int modded_characters_step(int where, int move, int press1) {
    HWND w = g_wnd; auto c = cardsNow(); int k = (int)c.size(), f = g_focus; static int last = 0;
    auto next = [&](int i, int d) { while (i >= 0 && i < k && !c[i].press) i += d; return i >= 0 && i < k ? i : -1; };
    if (where < 0 || !w || !g_there || next(0, 1) < 0) { g_focus = -1; last = 0; return 0; }
    if (f >= k) f = -1;
    int to = f;
    if (f < 0) { if (!move) { if (where != last) last = where, PostMessageW(w, FOCUS, 0, where); return 0; } to = move > 0 ? next(0, 1) : next(k - 1, -1); }
    else if (move && (to = next(f + move, move)) < 0) { g_focus = -1; last = move > 0; PostMessageW(w, FOCUS, 0, last); return move > 0 ? 2 : 3; }
    if (to != g_focus) g_focus = to, PostMessageW(w, FOCUS, to + 1, 0);
    if (press1 && f >= 0) press(c[to]), PostMessageW(w, FOCUS, to + 1, 0);
    return 1;
}

// ---- Being asked before the editor's picture goes to Windows
using Show = BOOL(WINAPI*)(HWND, HDC, POINT*, SIZE*, HDC, POINT*, COLORREF, BLENDFUNCTION*, DWORD); static Show g_show = UpdateLayeredWindow;
static void look(HDC from) {
    DIBSECTION d{}; HGDIOBJ o = GetCurrentObject(from, OBJ_BITMAP); if (!o || GetObjectW(o, sizeof d, &d) != sizeof d || !d.dsBm.bmBits || d.dsBm.bmBitsPixel != 32 || d.dsBm.bmWidth < 900 || d.dsBm.bmHeight < 500 || d.dsBm.bmWidthBytes != d.dsBm.bmWidth * 4) { n.on = false; return; }
    GdiFlush(); put({ (uint32_t*)d.dsBm.bmBits, d.dsBm.bmWidth, d.dsBm.bmHeight });
}
static bool careful(HDC from) { __try { look(from); g_there = n.on; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { n.on = false; g_there = false; return false; } }
static BOOL WINAPI show(HWND w, HDC s, POINT* to, SIZE* z, HDC from, POINT* src, COLORREF k, BLENDFUNCTION* f, DWORD how) {
    static int failed = 0; if (w && w == g_wnd && from && !g_quit && failed < 3 && !careful(from)) failed++; return g_show(w, s, to, z, from, src, k, f, how);
}
static int hook(HMODULE m) {  // the one entry in the table of Windows functions that this module was given when it was loaded
    __try {
        auto* b = (BYTE*)m; auto* dos = (IMAGE_DOS_HEADER*)b; if (!m || dos->e_magic != IMAGE_DOS_SIGNATURE) return 0; auto* nt = (IMAGE_NT_HEADERS64*)(b + dos->e_lfanew); auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; if (nt->Signature != IMAGE_NT_SIGNATURE || !dir.VirtualAddress) return 0;
        for (auto* i = (IMAGE_IMPORT_DESCRIPTOR*)(b + dir.VirtualAddress); i->Name; i++) for (auto* t = (void**)(b + i->FirstThunk); *t; t++) { if (*t == (void*)show) return 1; if (*t != (void*)g_show) continue; DWORD old; if (!VirtualProtect(t, 8, PAGE_READWRITE, &old)) return 0; InterlockedExchangePointer(t, (void*)show); VirtualProtect(t, 8, old, &old); return 1; }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return 0;
}
static BOOL CALLBACK editor(HWND w, LPARAM p) {  // the editor's window, of this game, by its name; it need not be open
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid); if (pid != GetCurrentProcessId()) return TRUE; wchar_t c[64] = L"", t[32] = L""; GetClassNameW(w, c, 64); if (wcsncmp(c, L"ModmeeCreator_", 14)) return TRUE; InternalGetWindowText(w, t, 32); if (wcscmp(t, L"Modmee")) return TRUE; *(HWND*)p = w; return FALSE;
}
static DWORD WINAPI watch(void*) {
    HWND bad = nullptr; bool told = false;
    while (!g_quit) {
        Sleep(200); if (!told && g_found) { told = true; log1("Modded Characters: the Custom section is in Modmee's character list"); } if (HWND w = g_wnd) { if (IsWindow(w)) continue; g_wnd = nullptr; }
        HWND e = nullptr; EnumWindows(editor, (LPARAM)&e); if (!e || e == bad) continue; HMODULE m = (HMODULE)GetClassLongPtrW(e, GCLP_HMODULE);
        if (!hook(m)) { bad = e; log1("Modded Characters: this Modmee paints its editor another way, so the Custom section cannot be shown"); continue; }
        g_front = (WNDPROC)GetWindowLongPtrW(e, GWLP_WNDPROC); g_wnd = e; if (!SetWindowLongPtrW(e, GWLP_WNDPROC, (LONG_PTR)proc)) { g_wnd = nullptr; bad = e; log1("Modded Characters: the editor's mouse cannot be followed"); continue; } log1("Modded Characters: found Modmee's editor");
    }
    return 0;
}
// ---- Talking to the framework, always in the game's turn
static void VISE_CALL onCharacters(void*, vise_str_view_t, vise_str_view_t p) { State s; if (!p.data || !understand({ p.data, (size_t)p.len }, s)) return; std::lock_guard<std::mutex> l(g_mx); g_state = s; }
static void emit(const char* name, const std::string& j) { H->emit_event(H->ctx, { name, strlen(name) }, { j.data(), j.size() }, VISE_EVENT_EMIT_EXCLUDE_SELF); }
static void VISE_CALL onTick(void*, double dt) {
    static double ask = 0, open = 0; std::vector<std::string> now; { std::lock_guard<std::mutex> l(g_mx); now.swap(g_send); } for (auto& s : now) { emit("companion_parts:choose", s); log1("Modded Characters asks " + s); ask = std::min(ask, .3); }
    {   // whether the editor is open, for mods that use the same buttons
        static bool was = false; static double say = 0; HWND w = g_wnd; bool is = w && IsWindowVisible(w); if (is != was || (is && (say -= dt) <= 0)) { was = is; say = 1; emit("modded_characters:editor", is ? "true" : "false"); }
    }
    DWORD at = g_seen; bool up = at && (int)(GetTickCount() - at) < 1500; if (!up) { ask = open = 0; return; } if ((ask -= dt) <= 0) { ask = 3; emit("companion_parts:ask", "{}"); } if ((open += dt) > 4) g_waited = true;
}
#ifndef PANEL_TEST
BOOL WINAPI DllMain(HINSTANCE, DWORD why, void* ending) { if (why == DLL_PROCESS_DETACH && !ending) g_quit = true; return TRUE; }
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || host->abi_major != 1 || host->abi_minor < 3 || host->size < offsetof(vise_host_api_v1, register_script)) return VISE_ERR_ABI_MISMATCH;
    H = host; memset(info, 0, sizeof *info); info->size = sizeof *info; info->abi_major = 1; info->abi_minor = 3; info->name = { "Modded Characters", 17 }; info->version = { "2.1", 3 }; info->author = { "Modded Characters", 17 };
    HMODULE self = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&understand, &self);  // stays loaded: the editor's window calls into it
    vise_handle_t h; vise_status_t s = host->subscribe_event(host->ctx, { "companion_parts:characters", 26 }, onCharacters, nullptr, &h); if (s == VISE_OK) s = host->register_tick(host->ctx, onTick, nullptr, &h);
    if (s == VISE_OK && !(g_thread = CreateThread(nullptr, 0, watch, nullptr, 0, nullptr))) log1("Modded Characters could not be started");
    return s;
}
#else
#include "panel_test.h"
#endif
