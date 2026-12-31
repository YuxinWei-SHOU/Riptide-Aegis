// SPDX-License-Identifier: GPL-3.0-or-later
// What a character starts with: "start <id> [hair <hairstyle>] [shaven]" in character.txt.
// Put on ONCE, when the character is equipped. From then on hair and beard are the player's: whatever is picked in a menu stays and is remembered,
// also the lead's own hairstyle or beard. Only when the game itself dresses the lead in the old look again (loading a save) the remembered one goes
// back on. Waits until nothing has changed for a while and no menu shows a copy of the lead (Modmee puts its own choices on first).
// Kept in companion-parts\hair.txt; with another character, or none, the lead gets back what was taken off, unless the player chose something else.
struct Style { std::string look; u32 hair = 0; bool shaven = false, saved = false; }; static std::vector<Style> g_styles;
struct Styled { std::string look; u32 own = 0; bool touched = false; std::vector<u64> off, now; }; static std::map<std::string, Styled> g_styled;  // by lead: hair and beard before, and as they should be now
static const u32 HAIRSTYLE = 0x864B03AE, HAIRCOLOR = 0x83BC550A, BEARD = 0x44D2709F;
static struct { std::vector<u64> last, want, at; Styled to; std::string lead; u32 set = ~0u; u64 id[2] = {}, h[2] = {}; int same = 0, step = 0, checks = 0, tries = 0; double next = 0; bool menu = false, back = false, fresh = false, known = false, picked = false; std::vector<u64> shown, beard; int calm = 0; double look = 0; } g_hair;
static bool readStyle(const std::vector<std::string>& w) {
    Style s; if (w.size() < 3) return false; s.look = w[1];
    for (size_t i = 2; i < w.size(); i++) {
        if (w[i] == "shaven") s.shaven = true;
        else if (w[i] == "hair" && i + 1 < w.size() && w[i + 1].size() == 8) { char* e = nullptr; s.hair = strtoul(w[++i].c_str(), &e, 16); if (*e || !s.hair) return false; }
        else return false;
    }
    if (std::any_of(g_styles.begin(), g_styles.end(), [&](Style& o) { return o.look == s.look; })) return false; g_styles.push_back(s); return true;
}
static u32 placeOf(u32 h) { Lock l(V.catLock); Cat c; u64 e = cat(c) ? item(c, h) : 0; return e ? get<u32>(e + 0x18) : 0; }
static void readStyled() {  // "<lead> <look> <the lead's head> <1: changed by the player> off <piece:variant> ... now <piece:variant> ..."
    for (auto& w : words(text("hair.txt"))) { if (w.size() < 6 || (w[0] != "jason" && w[0] != "lucia") || !plain(w[1]) || w[4] != "off") continue; Styled s; s.look = w[1]; s.own = strtoul(w[2].c_str(), nullptr, 16); s.touched = w[3] == "1"; bool now = false, ok = true;
        for (size_t i = 5; i < w.size() && i < 24; i++) { u32 a = 0, b = 0; if (w[i] == "now") { now = true; continue; } if (sscanf_s(w[i].c_str(), "%x:%x", &a, &b) == 2 && a) (now ? s.now : s.off).push_back((u64)b << 32 | a); else ok = false; } if (s.own && now && ok) g_styled[w[0]] = s; }
}
static void saveStyled() {
    std::string t; char b[64]; auto put = [&](const char* n, const std::vector<u64>& l) { t += n; for (u64 x : l) { sprintf_s(b, " %08x:%08x", (u32)x, (u32)(x >> 32)); t += b; } };
    for (auto& [lead, s] : g_styled) { sprintf_s(b, " %08x %d", s.own, s.touched ? 1 : 0); t += lead + " " + s.look + b; put(" off", s.off); put(" now", s.now); t += "\r\n"; }
    std::wstring to = g_dir + L"hair.txt", tmp = to + L".new"; if (t.empty()) { DeleteFileW(to.c_str()); return; }
    FILE* f = nullptr; if (_wfopen_s(&f, tmp.c_str(), L"wb") || !f) return; bool ok = fwrite(t.data(), 1, t.size(), f) == t.size(); ok &= !fclose(f); if (ok) MoveFileExW(tmp.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING);
}
static void hairChosen() { g_hair.tries = 0; g_hair.fresh = true; g_hair.known = false; }  // another character was clicked
static void hairNew() { endSet(g_hair.set); g_hair = {}; }  // the game is loading
static bool same(std::vector<u64> a, std::vector<u64> b) { std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end()); return a == b; }
static std::vector<u64> stylesOf(const std::vector<u64>& on) { std::vector<u64> o; for (u64 x : on) { u32 p = placeOf((u32)x); if (p == HAIRSTYLE || p == HAIRCOLOR || p == BEARD) o.push_back(x); } std::sort(o.begin(), o.end()); return o; }
static std::vector<u64> atPlace(const std::vector<u64>& l, bool beard) { std::vector<u64> o; for (u64 x : l) if ((placeOf((u32)x) == BEARD) == beard) o.push_back(x); return o; }
// A piece on the "hide" list that the player picked on purpose (the lead's own beard) is drawn all the same
static bool pickedByPlayer(const std::string& look, u32 piece) {
    for (auto& [l, d] : g_styled) if (d.look == look && (g_hair.picked || d.touched) && (g_hair.picked || std::any_of(d.now.begin(), d.now.end(), [&](u64 x) { return (u32)x == piece; }))) return true;
    return false;
}
// While a menu shows a copy of the lead: did the hair or beard on the copy change? Only then it was the player. (Closing a menu can put old pieces on again by itself.)
static std::vector<u64> shownOn(u64 ped) {
    std::vector<u64> o; u64 r = ptr(ptr(ped + DRAW) + 0x150), rec = ptr(r + RD_REC); u32 n = get<u32>(r + RD_COUNT); if (!r || !rec || n > 64) return o;
    for (u32 i = 0; i < n; i++) if (u32 h = get<u32>(rec + i * (u64)REC + 16)) o.push_back(h); return stylesOf(o);
}
static void menuTick(double dt) {
    auto& s = g_hair; if ((s.look -= dt) > 0) return; s.look = .5; u64 played = ptr(V.player);
    for (auto& w : g_who) if (w.lead && !w.off && w.copies && w.here) for (u64 c : copiesOf(w)) {
        std::vector<u64> now = shownOn(c); if (now != s.shown) { s.shown = now; if (s.calm >= 6) s.picked = true; else s.calm = 0; } else if (s.calm < 6) s.calm++; return; }  // the first three quiet seconds: the menu is still dressing the copy
}
static void hairTick(double dt) {
    auto& s = g_hair; if (g_noWear || (g_styles.empty() && g_styled.empty())) return; g_at = "what a character starts with"; u64 r[2] = {};
    if (s.fresh && native(0x6471F11FF69D8A77, {}, r)) if (u64 ped = F.entity(r); good(ped) && ped == ptr(V.player)) if (std::vector<u64> on; wornBy(r, on)) { s.at = stylesOf(on); s.known = true; s.fresh = false; }  // hair and beard at the moment of the click
    int copies = 0; for (auto& w : g_who) if (w.lead && !w.off && w.here) copies += w.copies;  // (the other lead standing by is no menu)
    if (copies) { if (!s.menu) { s.menu = true; s.picked = false; s.calm = 0; s.shown.clear(); } menuTick(dt); s.same = 0; if (s.step == 1) { endSet(s.set); s.step = 0; } return; }
    if ((s.next -= dt) > 0) return; s.next = 1;
    if (!native(0x6471F11FF69D8A77, {}, r)) return; u64 ped = F.entity(r); if (!good(ped) || ped != ptr(V.player)) { s.same = 0; return; } if (s.h[0] != r[0] || s.h[1] != r[1]) { endSet(s.set); s.step = 0; s.same = 0; s.h[0] = r[0]; s.h[1] = r[1]; }
    u64 cut[2] = {}; if (!native(0x5729033625EDA6F2, {}, cut) || (cut[0] & 0xFF)) { endSet(s.set); s.step = 0; s.same = 0; return; }  // scenes keep their own look
    std::vector<u64> on; if (!wornBy(s.h, on)) return; auto has = [&](u32 h) { return h && std::any_of(on.begin(), on.end(), [&](u64 x) { return (u32)x == h; }); };
    if (s.step == 1) {  // asked for; put on once it is loaded, and only if nothing changed meanwhile
        if (!same(on, s.last)) { endSet(s.set); s.step = 0; s.same = 0; return; }
        if (!native(0xFCB8DFE9665755DB, { s.id[0], s.id[1] }, r) || !(r[0] & 0xFF)) { if (++s.checks > 20) { endSet(s.set); s.step = 0; s.same = 0; s.tries++; } return; }
        u64 id[2] = {}; bool ok = native(0xAFA09F8BEEEE7FB7, { s.set }, id) && id[0] == s.id[0] && (u32)id[1] == (u32)s.id[1] && native(0x33E80177B03DA5B6, { s.h[0], s.h[1], s.id[0], s.id[1], 0 }, r) && (r[0] & 0xFF);
        endSet(s.set); s.step = ok ? 2 : 0; s.same = 0; s.next = 2; if (!ok) s.tries++; return;
    }
    if (s.step == 2) {  // did it work?
        s.step = 0; s.same = 0; s.last = on; bool ok = same(stylesOf(on), stylesOf(s.want));  // (Modmee may change other pieces at the same moment)
        if (!ok) { say("start: it does not stay on, %u of %u hair pieces", (u32)stylesOf(on).size(), (u32)stylesOf(s.want).size()); s.tries++; return; }
        s.tries = 0; if (s.back) { g_styled.erase(s.lead); say("start: %s has the own hair and beard back", s.lead.c_str()); } else { g_styled[s.lead] = s.to; say("start: %s has the hair and beard of %s", s.lead.c_str(), s.to.look.c_str()); }
        saveStyled(); return;
    }
    if (same(on, s.last)) s.same++; else { s.same = 0; s.last = on; } if (s.same < 5) return;
    std::vector<u64> cur = stylesOf(on), next; bool ask = false;
    for (auto& [l, d] : g_styled) if (auto c = g_choice.find(l); has(d.own) && (c == g_choice.end() || c->second != d.look)) {  // another character, or none
        auto y = std::find_if(g_styles.begin(), g_styles.end(), [&](Style& x) { return x.look == d.look; }); std::vector<u64> beard = y != g_styles.end() && y->shaven && atPlace(cur, true).empty() ? atPlace(d.off, true) : std::vector<u64>();
        if (c != g_choice.end()) s.beard = beard;  // on to another character: what was shaved off is still the lead's
        else if (!beard.empty() && (d.touched || !same(cur, d.now)) && s.tries <= 3) { next = atPlace(cur, false); next.insert(next.end(), beard.begin(), beard.end()); s.back = true; s.lead = l; ask = true; break; }
        if (d.touched || !same(cur, d.now) || same(cur, d.off)) { s.tries = 0; s.menu = s.picked = false; g_styled.erase(l); saveStyled(); return; }  // the player's own choice stays on
        s.back = true; s.lead = l; next = d.off; ask = true; break; }
    if (!ask) for (auto& w : g_who) if (w.lead && !w.off && w.parts > 0 && has(w.own)) {
        auto y = std::find_if(g_styles.begin(), g_styles.end(), [&](Style& x) { return x.look == w.look; }); if (y == g_styles.end()) continue; auto d = g_styled.find(w.who); s.back = false; s.lead = w.who;
        if (d == g_styled.end()) {  // just equipped: the starting look, except for what the player changed after the click
            Styled n; n.look = w.look; n.own = w.own; n.off = s.known ? s.at : cur; bool hairs = same(atPlace(cur, false), atPlace(n.off, false)), beard = same(atPlace(cur, true), atPlace(n.off, true));
            next = hairs && y->hair ? std::vector<u64>{ pairOf(y->hair) } : atPlace(cur, false); if (!(beard && y->shaven)) for (u64 x : atPlace(cur, true)) next.push_back(x);
            if (hairs && y->hair) for (u64 x : cur) if ((u32)x == y->hair) next[0] = x;  // worn already, in the player's own variant
            if (atPlace(n.off, true).empty()) n.off.insert(n.off.end(), s.beard.begin(), s.beard.end()); s.beard.clear(); n.touched = !hairs || !beard; n.now = next; std::sort(n.now.begin(), n.now.end()); s.to = n; s.menu = s.picked = false; if (same(next, cur)) { g_styled[w.who] = n; saveStyled(); return; } ask = true; break;
        }
        Styled& n = d->second; if (n.look != w.look) return; if (same(cur, n.now)) { s.menu = s.picked = false; s.tries = 0; return; }
        if ((s.menu && s.picked) || !same(cur, n.off)) { n.now = cur; n.touched = true; s.menu = s.picked = false; s.tries = 0; saveStyled(); say("start: %s keeps what the player chose", w.who.c_str()); return; }
        s.menu = s.picked = false; next = n.now; s.to = n; ask = true; break;  // the game put the old look on again
    }
    if (!ask || s.tries > 3) return;
    std::vector<u64> want; for (u64 x : on) if (std::find(cur.begin(), cur.end(), x) == cur.end()) want.push_back(x); for (u64 x : next) want.push_back(x);
    for (u64 x : want) if (!placeOf((u32)x)) { s.tries = 4; say("start: %08x is not in the game's list", (u32)x); return; }
    s.set = newSet(); if (s.set == ~0u) return; for (u64 x : want) { allow(x); native(0x702229C7017811F7, { s.set, x }, r); }
    std::vector<u64> got; if (!inSet(s.set, got) || !same(got, want)) { endSet(s.set); s.tries++; s.same = 0; say("start: the game did not take all %u pieces, nothing changed", (u32)want.size()); return; }
    u64 none[4] = {}, none2[4] = {}; if (!D.request(s.set, 6, none, none2) || !native(0xAFA09F8BEEEE7FB7, { s.set }, s.id) || (!s.id[0] && !(u32)s.id[1])) { endSet(s.set); s.tries++; s.same = 0; return; }
    s.id[1] &= 0xFFFFFFFF; s.want = want; s.step = 1; s.checks = 0;
}
