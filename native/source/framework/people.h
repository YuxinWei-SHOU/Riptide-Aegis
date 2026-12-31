// SPDX-License-Identifier: GPL-3.0-or-later
// The people its maker saved in Modmee (modmee_gangs.txt and modmee_gangs\<number>.txt beside our folder; only read). From them:
//   the name of a head, as the companion who wears it is called now, so a new name there is the name here
//   the hairstyle a lead starts with when the head is chosen for them (a "start" line in a character.txt goes first)
//   the models the companions stand on: people on those are never taken for Jason or Lucia
static bool beside(const wchar_t* name, std::string& s) {
    s.clear(); std::wstring p = g_dir; p.resize(p.find_last_of(L"\\/", p.size() - 2) + 1); FILE* h = nullptr; if (_wfopen_s(&h, (p + name).c_str(), L"rb") || !h) return false;
    char b[4096]; for (size_t n; (n = fread(b, 1, sizeof b, h)) > 0 && s.size() < (1 << 20);) s.append(b, n); fclose(h); return true;
}
static void people() {
    std::string s, t; std::set<std::string> named; if (!beside(L"modmee_gangs.txt", s)) return; std::set<u64> bodies;
    s += '\n'; for (size_t a = 0, e; (e = s.find('\n', a)) != s.npos; a = e + 1) {
        std::string l = s.substr(a, e - a); if (!l.empty() && l.back() == '\r') l.pop_back(); int id = 0, gang = 0, at = 0; unsigned long long model = 0;
        if (sscanf_s(l.c_str(), "member %d %d %llx %n", &id, &gang, &model, &at) != 3 || at <= 0 || id < 1) continue;
        if (model != 0x6B13B6B43F959856 && model != 0xFBF1DAE41545B75D && model != 0xB7431D4F0C0A634F && model != 0xA6B910D64A400959) bodies.insert(model);  // (never the leads' own)
        std::string name = label(std::string_view(l).substr(at)), look; u32 hair = 0; if (name.empty() || !beside((L"modmee_gangs\\" + std::to_wstring(id) + L".txt").c_str(), t)) continue;
        for (auto& w : words(t)) { if (w.size() == 2 && w[0] == "ownhead") look = w[1]; if (w.size() == 3 && w[0] == "wear" && w[1] == "31") hair = strtoul(w[2].c_str(), nullptr, 16); }  // one hairstyle, and only one
        if (!plain(look) || !hasHead(look) || !named.insert(look).second) continue;  // the first who wears a head gives it its name
        Character& c = character(look); if (c.whose != "lucia") continue; c.name = name;
        auto y = std::find_if(g_styles.begin(), g_styles.end(), [&](Style& x) { return x.look == look; });
        if (y == g_styles.end()) { if (hair) { Style n; n.look = look; n.hair = hair; n.saved = true; g_styles.push_back(n); } } else if (y->saved) { if (hair) y->hair = hair; else g_styles.erase(y); }
    }
    bodies.insert(0x63073D1EE4A0783A); bodies.insert(0xA3747638CB2DB98B); g_bodies = bodies;  // what "new woman" and "new man" stand on
}
