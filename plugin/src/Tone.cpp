// RANDOMISE TONE: tone.js's makeTone, ported line for line (see tone.js for the reasoning behind
// every range).
#include "App.h"
#include <algorithm>
#include <cmath>

namespace filth {

ToneOut makeTone(const std::function<double()>& R, double amount, const std::string& want) {
  static const std::vector<std::string> KINDS = { "pluck", "sustain", "pad", "bass", "lead", "keys" };
  const double amt = std::max(0.0, std::min(1.0, amount)), fac = amt <= 0.5 ? 0.1 * std::pow(10, amt * 2) : std::pow(2.5, (amt - 0.5) * 2);
  auto mid = [&](double a, double b) { const double x = R(), y = R(), z = R(); return a + (b - a) * (x + y + z) / 3; };
  auto bold = [&]() { return R() < 0.15; };
  auto rng = [&](double a, double b, double lo, double hi) { return bold() ? mid(lo, hi) : mid(a, b); };
  auto pickD = [&](const std::vector<double>& a) { return a[(size_t)std::floor(R() * a.size())]; };
  auto wpick = [&](const std::vector<std::pair<std::string, double>>& o) {
    double t = 0; for (auto& kv : o) t += kv.second;
    double r = R() * t; for (auto& kv : o) if ((r -= kv.second) < 0) return kv.first;
    return o[0].first;
  };
  const std::string kind = std::find(KINDS.begin(), KINDS.end(), want) != KINDS.end() ? want
    : wpick({ { "pluck", 3 }, { "bass", 3 }, { "lead", 3 }, { "keys", 2 }, { "pad", 2 }, { "sustain", 2 } });
  std::vector<std::pair<std::string, double>> K;
  auto ref = [&](const std::string& id) -> double& { for (auto& kv : K) if (kv.first == id) return kv.second; K.push_back({ id, 0 }); return K.back().second; };
  for (auto& kv : std::vector<std::pair<std::string, double>>{ { "tune", 0 }, { "glide", 0 }, { "voice", 1 }, { "o1mod", 0 }, { "o1fm", 0 }, { "o1pitch", 0 }, { "o2mod", 0 }, { "o2fm", 0 }, { "o2pitch", 0 },
      { "o1fine", 0 }, { "o2fine", 0 }, { "mixN", 0 }, { "fEgMode", 0 }, { "fMode", 0 }, { "fMod", 0 }, { "aEgMode", 0 }, { "aMod", 0 }, { "vcaHold", 0 }, { "lfoMode", 0 }, { "lfoRate", 0.2 } })
    ref(kv.first) = kv.second;
  const double P5 = 0.42689, P7 = 0.59465, CENT = 0.01;

  // ---- oscillators
  auto wave = [&]() { return wpick({ { "0", 1 }, { "1", 4 }, { "2", 3 }, { "p", 2 } }); };
  const std::string w1 = wave(), w2 = R() < 0.5 ? w1 : wave();
  ref("o1wave") = w1 == "p" ? 2 : std::stod(w1); ref("o1pw") = w1 == "p" ? mid(0.75, 0.93) : 0;
  ref("o2wave") = w2 == "p" ? 2 : std::stod(w2); ref("o2pw") = w2 == "p" ? (w1 == "p" ? ref("o1pw") : mid(0.75, 0.93)) : 0;
  ref("o1range") = std::stod(kind == "bass" ? wpick({ { "0", 1 }, { "1", 3 } }) : kind == "lead" ? wpick({ { "2", 3 }, { "3", 1 } })
    : kind == "pluck" ? wpick({ { "1", 1 }, { "2", 3 }, { "3", 1 } }) : wpick({ { "1", 1 }, { "2", 3 } }));
  std::string iv = wpick({ { "uni", 6 }, { "octUp", 2 }, { "octDown", kind == "bass" ? 0.0 : 1.0 }, { "fifth", 2 }, { "fourth", bold() ? 1.0 : 0.0 }, { "twelfth", bold() ? 1.0 : 0.0 } });
  ref("o2range") = ref("o1range");
  if (iv == "octUp") { if (ref("o1range") < 4) ref("o2range") += 1; else iv = "uni"; }
  if (iv == "octDown") { if (ref("o1range") > 0) ref("o2range") -= 1; else iv = "uni"; }
  if (iv == "fifth") ref("o2pitch") = P7;
  if (iv == "fourth") ref("o2pitch") = P5;
  if (iv == "twelfth") { ref("o2pitch") = P7; if (ref("o1range") < 4) ref("o2range") += 1; }
  const double cents = iv == "uni" ? rng(2, 7, 1, 12) : mid(0, 3);
  ref("o2fine") = (R() < 0.5 ? -1 : 1) * cents * CENT;
  ref("mix1") = mid(0.5, 0.72);
  ref("mix2") = iv == "uni" ? mid(0.35, 0.55) : mid(0.3, 0.5);
  if (R() < 0.12) ref("mix2") = 0;
  if (R() < 0.12) ref("mixN") = mid(0.04, 0.14);
  if (bold() && kind != "pad") ref("o1fm") = mid(0.01, 0.04);

  // ---- envelopes
  struct E { double aA[2], aD[2], aS[2], aR[2]; };
  const E env = kind == "pluck" ? E{ { 0, 0.03 }, { 0.26, 0.42 }, { 0, 0.06 }, { 0.25, 0.38 } }
    : kind == "bass" ? E{ { 0, 0.04 }, { 0.3, 0.5 }, { 0.5, 0.85 }, { 0.15, 0.3 } }
    : kind == "lead" ? E{ { 0, 0.1 }, { 0.35, 0.55 }, { 0.65, 0.95 }, { 0.25, 0.4 } }
    : kind == "keys" ? E{ { 0.02, 0.15 }, { 0.4, 0.55 }, { 0.35, 0.65 }, { 0.3, 0.42 } }
    : kind == "pad" ? E{ { 0.45, 0.62 }, { 0.45, 0.6 }, { 0.7, 0.9 }, { 0.37, 0.46 } }
    : E{ { 0, 0.05 }, { 0.4, 0.55 }, { 0.9, 1 }, { 0.2, 0.34 } };
  ref("aA") = mid(env.aA[0], env.aA[1]); ref("aD") = mid(env.aD[0], env.aD[1]); ref("aS") = mid(env.aS[0], env.aS[1]); ref("aR") = mid(env.aR[0], env.aR[1]);
  ref("fA") = kind == "pad" ? mid(0.4, 0.6) : kind == "keys" ? mid(0.02, 0.2) : mid(0, 0.08);
  ref("fD") = kind == "pluck" ? mid(0.22, 0.38) : kind == "bass" ? mid(0.25, 0.42) : mid(0.35, 0.55);
  ref("fS") = kind == "sustain" ? mid(0.7, 0.95) : kind == "pad" || kind == "lead" ? mid(0.3, 0.7) : kind == "pluck" ? mid(0, 0.2) : mid(0.05, 0.4);
  ref("fR") = std::min(ref("aR") + 0.05, mid(0.2, 0.45));

  // ---- filter
  ref("fEnv") = kind == "pluck" ? rng(0.42, 0.65, 0.3, 0.75) : kind == "bass" ? rng(0.35, 0.6, 0.2, 0.75) : kind == "sustain" ? mid(0.05, 0.2) : rng(0.15, 0.45, 0.05, 0.6);
  const double c0 = kind == "pluck" ? 0.47 : kind == "bass" ? 0.44 : kind == "lead" ? 0.56 : kind == "sustain" ? 0.55 : 0.53;
  const double c1 = kind == "pluck" ? 0.6 : kind == "bass" ? 0.56 : kind == "lead" ? 0.7 : kind == "sustain" ? 0.68 : 0.66;
  ref("cutoff") = rng(c0, c1, c0 - 0.04, c1 + 0.15);
  ref("res") = rng(0.15, 0.55, 0.05, 0.8);
  if (ref("cutoff") < 0.5) ref("res") = std::min(ref("res"), 0.45);

  // ---- the LFO's one job
  const std::string job = wpick({ { "none", 3 }, { "vibrato", kind == "lead" || kind == "pad" || kind == "sustain" ? 4.0 : kind == "pluck" ? 1.0 : 2.0 },
    { "sway", kind == "pad" || kind == "keys" ? 3.0 : 2.0 }, { "tremolo", kind == "sustain" ? 2.0 : 1.0 }, { "sparkle", 1 } });
  if (job == "vibrato") { ref("lfoMode") = 0; ref("lfoRate") = mid(0.17, 0.27); ref("o1mod") = ref("o2mod") = mid(4, 12) * 0.000428 * fac; }
  else if (job == "sway") { ref("lfoMode") = 0; ref("lfoRate") = mid(0, 0.08); ref("fMod") = mid(0.03, 0.09) * fac; }
  else if (job == "tremolo") { ref("lfoMode") = 0; ref("lfoRate") = mid(0.12, 0.25); ref("aMod") = mid(0.02, 0.06) * fac; }
  else if (job == "sparkle") { ref("lfoMode") = 2; ref("lfoRate") = mid(0.1, 0.25); ref("fMod") = mid(0.02, 0.06) * fac; }
  if (kind == "lead" && R() < 0.35) ref("glide") = mid(0.05, 0.22);

  // ---- echo
  ref("eSync") = 1; ref("eTime") = std::stod(wpick({ { "2", 3 }, { "3", 3 }, { "4", 2 }, { "5", 1 } })) / 6;
  ref("eFb") = kind == "pad" ? mid(0.3, 0.5) : rng(0.15, 0.4, 0.05, 0.55);
  ref("eMix") = R() < 0.2 ? 0 : kind == "pad" ? mid(0.18, 0.32) : mid(0.08, 0.25);
  ref("eTone") = mid(0.3, 0.6); ref("eSpread") = mid(0.5, 0.9);

  // ---- sequences, very subtle
  ToneOut out; out.kind = kind;
  auto walk = [&](double lo, double hi) { double v = mid(-0.2, 0.5); Json st = Json::array(); for (int i = 0; i < 16; i++) { st.a.push_back(Json::num(std::round(std::max(lo, std::min(hi, v)) * 100) / 100)); v += (R() - 0.5) * 0.8; } return st; };
  auto drift = [&]() { return R() < 0.5 ? 0.0 : (R() < 0.5 ? -1 : 1) * std::round(std::min(6.0, mid(0.5, 2.5) * fac)); };
  auto mk = [&](const std::string& id, double depth, double lo, double hi, std::vector<double> divs) {
    if (divs.empty()) divs = { 4, 8, 16, 32 };
    const double div = pickD(divs);
    Json s = Json::object(); s.set("on", Json::boolean(true)); s.set("len", Json::num(pickD({ 8, 16, 16 }))); s.set("div", Json::num(div)); s.set("drift", Json::num(drift()));
    s.set("depth", Json::num(std::round(depth * 10000) / 10000)); s.set("slew", Json::num(std::round(std::max(0.08, std::min(2.0, div * 0.125 * mid(0.3, 0.6))) * 1000) / 1000));
    s.set("steps", walk(lo, hi)); out.seqs[id] = s;
  };
  mk("cutoff", mid(0.02, 0.05) * fac, -0.4, 1, {});
  if (R() < 0.5) mk("res", mid(0.02, 0.06) * fac, -1, 1, {});
  for (const std::string n : { "o1", "o2" }) {
    if (ref(n + "wave") != 2 || (n == "o2" && ref("mix2") == 0) || R() < 0.2) continue;
    if (ref(n + "pw") == 0) ref(n + "pw") = std::round(mid(0.12, 0.3) * 1e5) / 1e5;
    mk(n + "pw", std::min(0.2, mid(0.04, 0.1) * fac), -1, 1, { 8, 16, 32, 64 });
  }
  if (R() < 0.6) mk("tune", std::min(0.03, mid(0.005, 0.012) * fac), -1, 1, { 16, 32, 64 });
  auto r2 = [](double v) { return std::round(v * 1000) / 1000; };
  auto mod = [&](const std::string& id, const char* on, const char* dk, double d) { Json m = Json::object(); m.set(on, Json::boolean(true)); m.set(dk, Json::num(r2(d))); out.mods[id] = m; };
  if (R() < 0.5) mod("cutoff", "vOn", "vDepth", std::min(0.25, mid(0.04, 0.1) * fac));
  if (R() < 0.25) mod("res", "eOn", "eDepth", std::min(0.2, mid(0.03, 0.08) * fac));
  for (const std::string n : { "o1", "o2" }) if (ref(n + "wave") == 2 && R() < 0.33) mod(n + "pw", "e2On", "e2Depth", std::min(0.25, mid(0.04, 0.1) * fac));
  if (R() < 0.05 && (want.empty() || kind == "lead")) { out.mono = true; ref("mix1") = mid(0.78, 0.92); ref("mix2") = 0; ref("glide") = mid(0.3, 0.5); }
  for (auto& kv : K) kv.second = std::round(kv.second * 1e5) / 1e5;
  out.k = K;
  return out;
}

}  // namespace filth
