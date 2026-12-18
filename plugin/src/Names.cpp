// Preset names: names.js's makeName, ported.  The word lists are read from the site's own
// names.js (bundled into the plugin), so they never drift apart.
#include "App.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace filth {

namespace {
using U = std::u32string;
std::map<std::string, std::vector<U>> W;   // NAME_WORDS
std::vector<std::string> CATS;              // in names.js's order

U dec(const std::string& s) {
  U o; for (size_t i = 0; i < s.size();) {
    const unsigned char c = (unsigned char)s[i]; char32_t cp; int n;
    if (c < 0x80) { cp = c; n = 1; } else if ((c >> 5) == 6) { cp = c & 31; n = 2; } else if ((c >> 4) == 14) { cp = c & 15; n = 3; } else { cp = c & 7; n = 4; }
    for (int k = 1; k < n && i + (size_t)k < s.size(); k++) cp = (cp << 6) | ((unsigned char)s[i + (size_t)k] & 63);
    o += cp; i += (size_t)n;
  }
  return o;
}
std::string enc(const U& u) { std::string s; for (char32_t c : u) Json::putUtf8(s, (unsigned)c); return s; }

// plain(): accents off (NFD, combining marks dropped), lower case
char32_t base(char32_t c) {
  static const char* const from = "ÀÁÂÃÄÅàáâãäåÈÉÊËèéêëÌÍÎÏìíîïÒÓÔÕÖòóôõöÙÚÛÜùúûüÑñÇçÝýÿ";
  static const char* const to = "AAAAAAaaaaaaEEEEeeeeIIIIiiiiOOOOOoooooUUUUuuuuNnCcYyy";
  static const U f = dec(from);
  const size_t i = f.find(c); return i == U::npos ? c : (char32_t)to[i];
}
char32_t lower(char32_t c) { if (c >= 'A' && c <= 'Z') return c + 32; if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32; return c; }
char32_t upper(char32_t c) { if (c >= 'a' && c <= 'z') return c - 32; if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 32; return c; }
bool isLetter(char32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7); }
U plain(const U& s) { U o; for (char32_t c : s) o += lower(base(c)); return o; }
bool vow(char32_t c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u'; }
bool vowy(char32_t c) { return vow(c) || c == 'y'; }
bool starts(const U& s, size_t i, const char* g) { for (size_t k = 0; g[k]; k++) if (i + k >= s.size() || s[i + k] != (char32_t)g[k]) return false; return true; }
U lit(const char* g) { U o; for (size_t k = 0; g[k]; k++) o += (char32_t)g[k]; return o; }

const char* const DIG[] = { "sch", "ll", "dd", "ff", "ch", "th", "rh", "ph", "sh", "ng", "qu", "zh", "tx", "ck" };
bool isOnset(const U& s) {
  static const char* const O[] = { "bl", "br", "ch", "cl", "cr", "dr", "fl", "fr", "gl", "gr", "kl", "kr", "ll", "pl", "pr", "qu", "sc", "sk",
    "sl", "sm", "sn", "sp", "st", "sw", "th", "tr", "tw", "vr", "zl", "zr", "gw", "dw", "rh", "ph", "sh", "str", "spr", "scr", "thr",
    "chr", "cw", "zh", "shr", "squ", "spl", "tx", "phl", "skl", "fn", "thl", "gh" };
  for (const char* o : O) if (s == lit(o)) return true;
  return false;
}
std::vector<U> units(const U& w) {
  const U s = plain(w); std::vector<U> us; size_t i = 0;
  while (i < s.size()) {
    const char* d = nullptr; for (const char* g : DIG) if (starts(s, i, g)) { d = g; break; }
    if (d) { us.push_back(lit(d)); i += std::char_traits<char>::length(d); } else { us.push_back(U(1, s[i])); i++; }
  }
  return us;
}
bool isV(const std::vector<U>& us, size_t i) {
  const U& u = us[i];
  if (!u.empty() && vow(u[0])) return true;
  if (u == lit("y") && i > 0) return true;
  if (u == lit("y") && i == 0 && us.size() > 1 && !vow(us[1][0])) return true;
  if (u == lit("w") && i > 0 && !vowy(us[i - 1][0]) && (i == us.size() - 1 || !vowy(us[i + 1][0]))) return true;
  return false;
}
std::vector<U> syllables(const U& w) {
  const auto us = units(w); std::vector<bool> v; for (size_t i = 0; i < us.size(); i++) v.push_back(isV(us, i));
  std::vector<U> sy; U cur; size_t i = 0;
  auto join = [&](size_t a, size_t b) { U o; for (size_t k = a; k < b; k++) o += us[k]; return o; };
  while (i < us.size()) {
    while (i < us.size() && !v[i]) cur += us[i++];
    while (i < us.size() && v[i]) cur += us[i++];
    size_t j = i; while (j < us.size() && !v[j]) j++;
    if (j == us.size()) { cur += join(i, us.size()); sy.push_back(cur); break; }
    const size_t gap = j - i;
    size_t keep = gap <= 1 ? 0 : gap - 1;
    if (gap >= 2 && isOnset(us[j - 2] + us[j - 1])) keep = gap - 2;
    cur += join(i, i + keep); sy.push_back(cur); cur = join(i + keep, j); i = j;
  }
  std::vector<U> out; for (auto& s : sy) if (!s.empty()) out.push_back(s);
  return out;
}
U onsetOf(const U& w) {
  const U s = plain(w);
  for (const char* g : { "sch", "squ", "str", "spr", "scr", "thr", "chr", "shr", "spl" }) if (starts(s, 0, g)) return lit(g);
  size_t i = 0; while (i < s.size() && !vowy(s[i])) i++;
  return s.substr(0, i);
}
bool sayable(const U& w) {
  U s; for (char32_t c : plain(w)) if (c >= 'a' && c <= 'z') s += c;
  if (s.size() < 3 || s.size() > 14) return false;
  bool hasV = false; for (char32_t c : s) if (vowy(c)) hasV = true;
  if (!hasV) return false;
  for (size_t i = 2; i < s.size(); i++) if (s[i] == s[i - 1] && s[i] == s[i - 2]) return false;
  int run = 0; for (char32_t c : s) { run = vow(c) ? run + 1 : 0; if (run >= 4) return false; }
  U t; for (size_t i = 0; i < s.size();) {
    bool hit = false;
    for (const char* g : { "ll", "dd", "ff", "ch", "th", "sh", "ph", "rh", "ng", "ck" }) if (starts(s, i, g)) { t += 'L'; i += 2; hit = true; break; }
    if (!hit) t += s[i++];
  }
  run = 0; for (char32_t c : t) { run = (vowy(c) || c == 'w') ? 0 : run + 1; if (run >= 4) return false; }
  const U on = onsetOf(s); if (on.size() >= 2 && !isOnset(on)) return false;
  return true;
}
U cap(const U& s) { U o = s; for (size_t i = 0; i < o.size(); i++) if ((i == 0 || o[i - 1] == ' ' || o[i - 1] == '\t' || o[i - 1] == '-') && isLetter(o[i])) o[i] = upper(o[i]); return o; }

const std::function<double()>* Rp = nullptr;
double R() { return (*Rp)(); }
template <class T> const T& pick(const std::vector<T>& a) { return a[(size_t)std::floor(R() * a.size())]; }
std::vector<U> words(const U& p) { std::vector<U> o; U cur; for (char32_t c : p) { if (c == ' ') { o.push_back(cur); cur.clear(); } else cur += c; } o.push_back(cur); return o; }
U joinW(const std::vector<U>& ws) { U o; for (size_t i = 0; i < ws.size(); i++) { if (i) o += ' '; o += ws[i]; } return o; }

const std::vector<U>& AL(const char* k) {
  static std::map<std::string, std::vector<U>> m = {
    { "on", { lit("z"), lit("x"), lit("kr"), lit("vr"), lit("gl"), lit("th"), lit("q"), lit("bl"), lit("sk"), lit("dr"), lit("gr"), lit("zh"), lit("fl"), lit("k"), lit("v"), lit("pl"), lit("sn"), lit("y"), lit("") } },
    { "nu", { lit("a"), lit("o"), lit("u"), lit("e"), lit("i"), lit("oo"), lit("y"), lit("ee"), lit("au") } },
    { "co", { lit("x"), lit("th"), lit("rk"), lit("zz"), lit("n"), lit("l"), lit("b"), lit("q"), lit("rg"), lit("sh"), lit("nk"), lit("mph"), lit("rb"), lit("") } },
    { "end", { lit("zor"), lit("ulon"), lit("ix"), lit("orb"), lit("azz"), lit("onk"), lit("uux"), lit("ethra"), lit("oid"), lit("atron"), lit("eeble"), lit("ox"), lit("ungo"), lit("ak") } } };
  return m[k];
}

// the splices: each takes words and returns new words, or nothing when it can't
std::vector<U> spoon(const U& a, const U& b) {
  const U oa = onsetOf(a), ob = onsetOf(b); if (oa == ob || oa.empty() || ob.empty()) return {};
  return { ob + plain(a).substr(oa.size()), oa + plain(b).substr(ob.size()) };
}
std::vector<U> halves(const U& a, const U& b) {
  const auto sa = syllables(a), sb = syllables(b); if (sa.size() < 2 || sb.size() < 2) return {};
  const size_t i = 1 + (size_t)std::floor(R() * (sa.size() - 1)), j = 1 + (size_t)std::floor(R() * (sb.size() - 1));
  U x, y; for (size_t k = 0; k < i; k++) x += sa[k]; for (size_t k = j; k < sb.size(); k++) x += sb[k];
  for (size_t k = 0; k < j; k++) y += sb[k]; for (size_t k = i; k < sa.size(); k++) y += sa[k];
  return { x, y };
}
std::vector<U> blend(const U& a, const U& b) {
  const U A = plain(a), B = plain(b); std::vector<U> opts;
  for (size_t i = 2; i + 1 < A.size(); i++) for (size_t j = 1; j + 2 < B.size(); j++) if (A[i] == B[j]) opts.push_back(A.substr(0, i) + B.substr(j));
  if (opts.empty()) return {};
  std::vector<U> ok; for (auto& w : opts) if (w.size() >= 5 && w.size() <= 11) ok.push_back(w);
  const auto& from = ok.empty() ? opts : ok;
  return { from[(size_t)std::floor(R() * from.size())] };
}
std::vector<U> flip(const U& a) { const auto s = syllables(a); if (s.size() < 2) return {}; U t; for (size_t k = 1; k < s.size(); k++) t += s[k]; return { t + s[0] }; }
std::vector<U> alienEnd(const U& a) {
  const auto s = syllables(a); if (s.size() < 2) return {};
  const U e = pick(AL("end")); U st; for (size_t k = 0; k + 1 < s.size(); k++) st += s[k];
  if (!st.empty() && vowy(st.back()) && !e.empty() && vow(e[0])) st.pop_back();
  return { st + e };
}

U alienWord() {
  std::vector<U> on1; for (auto& o : AL("on")) if (o.size() == 1) on1.push_back(o);
  const U w = pick(AL("on")) + pick(AL("nu")) + (R() < .6 ? pick(on1) + pick(AL("nu")) : U()) + pick(AL("co"));
  // !/(zh|y).*(zh|y)/
  int n = 0; for (size_t i = 0; i < w.size(); i++) { if (starts(w, i, "zh")) { n++; i++; } else if (w[i] == 'y') n++; }
  return sayable(w) && n < 2 ? cap(w) : pick(W["alien"]);
}
U fromCat(const std::string& c) { return c == "alien" && R() < .35 ? alienWord() : pick(W[c]); }
U rawName() {
  static const std::vector<std::string> THE_ONE = { "food", "tools", "scifi", "welsh", "norse", "greek", "pharma", "buffy", "soviet", "dinosaurs", "minerals", "deepsea", "cocktails", "fungi" };
  static const std::vector<std::string> OF_CATS = { "food", "tools", "scifi", "alien", "norse", "greek", "pharma", "buffy", "soviet", "dinosaurs", "minerals", "deepsea", "cocktails", "fungi" };
  const double r = R(); const std::string c1 = pick(CATS); std::string c2 = pick(CATS); while (c2 == c1) c2 = pick(CATS);
  if (r < .1) return lit("The One With the ") + pick(W[pick(THE_ONE)]);
  if (r < .2) return fromCat(pick(OF_CATS)) + lit(" of ") + pick(W["welsh"]);
  return fromCat(c1) + U(1, ' ') + fromCat(c2);
}
bool small(const U& w) {
  const U p = plain(w);
  for (const char* s : { "the", "one", "with", "of", "on", "and", "de" }) if (p == lit(s)) return true;
  return w.size() < 3;
}
bool jumble(std::vector<U>& ws) {
  std::vector<size_t> free; for (size_t i = 0; i < ws.size(); i++) if (!small(ws[i])) free.push_back(i);
  if (free.empty()) return false;
  static const std::vector<std::string> K = { "spoon", "spoon", "spoon", "halves", "halves", "blend", "blend", "flip", "alien" };
  for (int t = 0; t < 12; t++) {
    const std::string k = pick(K); std::vector<U> out = ws;
    if (k == "spoon" || k == "halves" || k == "blend") {
      std::vector<std::pair<size_t, size_t>> pairs; for (size_t n = 0; n + 1 < free.size(); n++) pairs.push_back({ free[n], free[n + 1] });
      if (pairs.empty()) continue;
      const auto pr = pick(pairs); const size_t i = pr.first, j = pr.second;
      const auto r = k == "spoon" ? spoon(ws[i], ws[j]) : k == "halves" ? halves(ws[i], ws[j]) : blend(ws[i], ws[j]);
      if (r.empty()) continue;
      bool all = true; for (auto& x : r) if (!sayable(x)) all = false;
      if (!all) continue;
      // as on the site (index.html jumble): a one-word result joins two neighbouring words; a two-word
      // swap changes nothing there (its `else` is inside a comment), so it is skipped here too
      if (r.size() == 1) { if (j != i + 1) continue; out.erase(out.begin() + (long)j); out[i] = r[0]; }
    } else {
      const size_t i = pick(free); const auto r = k == "flip" ? flip(ws[i]) : alienEnd(ws[i]);
      if (r.empty() || !sayable(r[0])) continue; out[i] = r[0];
    }
    U a = joinW(out), b = joinW(ws); for (auto& c : a) c = lower(c); for (auto& c : b) c = lower(c);
    if (a == b) continue;
    ws = out; return true;
  }
  return false;
}
// names.js: "const NAME_WORDS = { key: ['a', 'b', ...], ... };"
void loadWords(const std::string& js) {
  W.clear(); CATS.clear();
  size_t i = js.find("const NAME_WORDS"); if (i == std::string::npos) return;
  i = js.find('{', i); const size_t end = js.find("\n};", i);
  std::string key;
  while (i < end) {
    const char c = js[i];
    if (c == '/' && js[i + 1] == '/') { i = js.find('\n', i); continue; }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) { size_t j = i; while ((js[j] >= 'a' && js[j] <= 'z') || (js[j] >= 'A' && js[j] <= 'Z') || (js[j] >= '0' && js[j] <= '9')) j++; key = js.substr(i, j - i); CATS.push_back(key); i = j; continue; }
    if (c == '\'') {
      std::string w; i++;
      while (i < end && js[i] != '\'') { if (js[i] == '\\') i++; w += js[i++]; }
      W[key].push_back(dec(w)); i++; continue;
    }
    i++;
  }
}
}  // namespace

void setNameWords(const std::string& namesJs) { loadWords(namesJs); }

std::string makeName(const std::function<double()>& rnd) {
  if (CATS.empty()) return "FILTH";
  Rp = &rnd;
  for (int t = 0; t < 20; t++) {
    std::vector<U> ws = words(rawName());
    if (R() < .75) jumble(ws);
    U s = cap(joinW(ws));
    // / (Of|The|On|And|De) /g -> lower case; -Y- -> -y-
    for (size_t p = 0; p < s.size();) {
      bool hit = false;
      for (const char* w : { "Of", "The", "On", "And", "De" }) { const U f = lit(" ") + lit(w) + lit(" "); if (s.compare(p, f.size(), f) == 0) { s[p + 1] = lower(s[p + 1]); p += f.size(); hit = true; break; } }
      if (!hit) p++;
    }
    for (size_t p = 0; (p = s.find(lit("-Y-"), p)) != U::npos; p += 3) s[p + 1] = 'y';
    if (s.size() <= 28 && (ws.size() <= 3 || s.rfind(lit("The One"), 0) == 0)) return enc(s);
  }
  return enc(pick(W["alien"]) + U(1, ' ') + pick(W["tools"]));
}

}  // namespace filth
