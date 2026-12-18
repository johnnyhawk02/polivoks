// FILTH's panel logic (see App.h): index.html's app code, line by line where it can be.
#include "App.h"
#include <algorithm>
#include <cmath>

namespace filth {

namespace {
const char* const STORE = "polivoks-model-v1";
const char* const SEQ_STORE = "polivoks-seq-v1";
const char* const SEQ_SEL = "polivoks-seq-sel";
const char* const PRE_STORE = "polivoks-presets-v1";
const char* const PRE_CUR = "polivoks-preset-cur";
const char* const FAV_STORE = "polivoks-preset-favs";
const char* const SHOW_STORE = "polivoks-preset-show";
const char* const LOOK_STORE = "polivoks-look";
const char* const PRIO_STORE = "polivoks-prio";
const char* const FMMOD_STORE = "polivoks-fmmod";
const char* const BEND_STORE = "polivoks-bend";
const char* const FAC_SEEN = "polivoks-factory-seen";

// controls kept off the panel (#g-hide): the circuit's own mod amounts, and the values the panel's keys work
const std::set<std::string> HIDDEN = { "fEnv", "fMod", "o1mod", "o2mod", "chorus", "eSync", "rFreeze" };
const std::set<std::string> INVERT = { "fMode", "fEgMode", "aEgMode" };
// with CUTOFF picked, its ENV 2 and LFO sources are the circuit's ENV 2 AMOUNT (fEnv) and filter MOD (fMod);
// each VCO PITCH's LFO is that VCO's MOD
const std::map<std::string, std::map<std::string, std::string>> CIRC = {
  { "cutoff", { { "e", "fEnv" }, { "l", "fMod" } } }, { "o1pitch", { { "l", "o1mod" } } }, { "o2pitch", { { "l", "o2mod" } } } };
const std::vector<std::pair<std::string, std::string>> MODS = { { "lOn", "lDepth" }, { "e2On", "e2Depth" }, { "eOn", "eDepth" }, { "vOn", "vDepth" }, { "kOn", "kDepth" } };
const std::map<std::string, std::pair<double, double>> ECHO_RANGE = { { "eFb", { .1, .55 } }, { "eMix", { 0, .4 } }, { "eTone", { .2, .85 } } };

double q2(double v) { return std::round(std::max(-1.0, std::min(1.0, v)) * 100) / 100; }
bool REV(const std::string& id) { return id.size() > 1 && id[0] == 'r' && id[1] >= 'A' && id[1] <= 'Z'; }
bool SAFE(const Ctl& c) { return c.id != "volume" && c.id != "phones" && c.id != "drive" && !REV(c.id); }
Json numArr(const std::array<double, 16>& a) { Json j = Json::array(); for (double v : a) j.a.push_back(Json::num(v)); return j; }

// a source that is the circuit's own amount only uses the generic one for NEGATIVE depths, so a
// positive generic one saved there is dropped (the page's circNeg)
void circNeg(const std::string& id, const Json* q, SeqS& s) {
  auto it = CIRC.find(id); if (it == CIRC.end()) return;
  for (auto& kv : it->second) {
    const std::string k = kv.first;
    if (!(q && q->flag(k + "On") && q->numOr(k + "Depth", 0) < 0)) s.onOf(k) = false;
  }
}
}  // namespace

const std::vector<double> App::DIVS = { 1, 2, 4, 8, 16, 32, 64, 128 };
const std::vector<std::string> App::DIVN = { "1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS", "8 BARS" };
const std::vector<int> App::BENDS = { 1, 2, 3, 5, 7, 12 };

// ---------------------------------------------------------------- SeqS
void SeqS::merge(const Json& j) {
  if (j.t != Json::Obj) return;
  auto b = [&](const char* k, bool& f) { if (const Json* v = j.get(k)) f = v->truthy(); };
  auto n = [&](const char* k, double& f) { if (const Json* v = j.get(k)) if (v->t == Json::Num) f = v->n; };
  b("on", on); n("len", len); n("div", div); n("depth", depth); n("slew", slew); n("drift", drift); b("rt", rt);
  if (const Json* st = j.get("steps")) if (st->t == Json::Arr) { steps.fill(0); for (size_t i = 0; i < st->a.size() && i < 16; i++) steps[i] = st->a[i].numv(0); }
  b("eOn", eOn); n("eDepth", eDepth); b("lOn", lOn); n("lDepth", lDepth); b("e2On", e2On); n("e2Depth", e2Depth);
  b("vOn", vOn); n("vDepth", vDepth); b("kOn", kOn); n("kDepth", kDepth);
}
Json SeqS::toJson() const {
  Json j = Json::object();
  j.set("on", Json::boolean(on)); j.set("len", Json::num(len)); j.set("div", Json::num(div)); j.set("depth", Json::num(depth));
  j.set("slew", Json::num(slew)); j.set("drift", Json::num(drift)); j.set("rt", Json::boolean(rt)); j.set("steps", numArr(steps));
  j.set("eOn", Json::boolean(eOn)); j.set("eDepth", Json::num(eDepth)); j.set("lOn", Json::boolean(lOn)); j.set("lDepth", Json::num(lDepth));
  j.set("e2On", Json::boolean(e2On)); j.set("e2Depth", Json::num(e2Depth)); j.set("vOn", Json::boolean(vOn)); j.set("vDepth", Json::num(vDepth));
  j.set("kOn", Json::boolean(kOn)); j.set("kDepth", Json::num(kDepth));
  return j;
}

// ---------------------------------------------------------------- old saves
namespace {
const double I_OCT = 1.5 / 100e3;
double pitchOctU(double d) { const double ad = (1 - d) / 2, rth = 100e3 * ad * (1 - ad); return -(-12.5 + 25 * ad) / (12.5 / I_OCT + rth) / I_OCT; }
double fineOctU(double d) { const double ad = (1 - d) / 2, rth = 100e3 * ad * (1 - ad); return -(-12.5 + 25 * ad) / (12.5 / (I_OCT / 12) + rth) / I_OCT; }
double detuneOctU(double d) { const double ad = (1 - d) / 2, rth = 100e3 * ad * (1 - ad); return -(-12.5 + 25 * ad) / (1e6 + rth) / I_OCT; }
double invOct(double (*f)(double), double oct) {
  if (oct <= f(-1)) return -1; if (oct >= f(1)) return 1;
  double a = -1, b = 1; for (int i = 0; i < 60; i++) { const double m = (a + b) / 2; if (f(m) < oct) a = m; else b = m; }
  return (a + b) / 2;
}
}
void migrateDetune(Json* k, Json* s) {
  if (k && k->t == Json::Obj && k->has("o2detune")) {
    const double d = k->get("o2detune")->numv(0); k->erase("o2detune");
    if (!k->has("o2fm")) k->set("o2fm", Json::num(0));
    if (d == d && d != 0) {
      const double f = k->get("o2fine") ? k->get("o2fine")->numv(0) : 0, p = k->get("o2pitch") ? k->get("o2pitch")->numv(0) : 0, off = detuneOctU(d);
      const double want = fineOctU(f) + off;
      if (std::abs(want) <= fineOctU(1)) k->set("o2fine", Json::num(invOct(fineOctU, want)));
      else {
        double tgt = pitchOctU(p) + off;
        const Json* rj = k->get("o2range"); const int r = rj && rj->t != Json::Null ? (int)rj->numv(2) : 2;
        if (tgt < -1 - 1e-9 && std::abs(tgt) > pitchOctU(1) + fineOctU(1) - fineOctU(f) && r > 0) { k->set("o2range", Json::num(r - 1)); tgt += 1; }
        else if (tgt > 1 + 1e-9 && tgt > pitchOctU(1) + fineOctU(1) - fineOctU(f) && r < 4) { k->set("o2range", Json::num(r + 1)); tgt -= 1; }
        const double np = invOct(pitchOctU, tgt), rest = tgt - pitchOctU(np);
        k->set("o2pitch", Json::num(np)); if (std::abs(rest) > 1e-9) k->set("o2fine", Json::num(invOct(fineOctU, fineOctU(f) + rest)));
      }
    }
  }
  if (s && s->t == Json::Obj && s->get("o2detune") && s->get("o2detune")->truthy()) {
    Json q = *s->get("o2detune"); s->erase("o2detune");
    auto act = [](const Json* x) { return x && (x->flag("on") || x->flag("eOn") || x->flag("lOn") || x->flag("e2On") || x->flag("vOn") || x->flag("kOn")); };
    if (act(&q) && !act(s->get("o2pitch"))) {
      for (const char* k2 : { "depth", "eDepth", "lDepth", "e2Depth", "vDepth", "kDepth" }) if (const Json* v = q.get(k2)) if (v->t == Json::Num) q.set(k2, Json::num(v->n * 10 / 12));
      s->set("o2pitch", q);
    }
  }
}
void noNarrow(Json& k) {
  for (int v : { 1, 2 }) {
    const std::string w = "o" + std::to_string(v) + "wave";
    if (const Json* j = k.get(w)) if (j->t == Json::Num && j->n == 3) { k.set(w, Json::num(2)); k.set("o" + std::to_string(v) + "pw", Json::num(0.93)); }
  }
}

// ---------------------------------------------------------------- start
std::string App::get(const std::string& k) const { const Json* v = storeMap.get(k); return v && v->t == Json::Str ? v->s : std::string(); }
void App::put(const std::string& k, const std::string& v) {
  if (const Json* o = storeMap.get(k)) if (o->t == Json::Str && o->s == v) return;
  storeMap.set(k, Json::str(v)); host.storeSet(k, &v);
}

App::App(AppHost& h, const Json& spec, const Json& knobList, const Json& store, const std::string& factory) : host(h) {
  storeMap = store.t == Json::Obj ? store : Json::object();
  bool ok = false;
  Json saved = Json::parse(get(STORE), &ok); if (!ok || saved.t != Json::Obj) saved = Json::object();
  noNarrow(saved); migrateDetune(&saved, nullptr);
  for (const Json& c : spec.a) {
    Ctl x; x.id = c.strOr("id", ""); x.kind = c.strOr("kind", "knob"); x.scale = c.strOr("scale", "");
    x.def = c.numOr("def", 0); x.n = (int)c.numOr("n", 0); x.inv = INVERT.count(x.id) > 0; x.hidden = HIDDEN.count(x.id) > 0;
    S.push_back(x);
  }
  for (Ctl& c : S) { const Json* v = saved.get(c.id); set(c, v && v->t == Json::Num ? v->n : c.def, true); }
  // knob sequences
  ok = false; Json seqSaved = Json::parse(get(SEQ_STORE), &ok); if (!ok || seqSaved.t != Json::Obj) seqSaved = Json::object();
  if (Json* k = const_cast<Json*>(seqSaved.get("k"))) migrateDetune(nullptr, k);
  if (seqSaved.numOr("bpm", 0)) bpm = seqSaved.numOr("bpm", 96);
  if (const Json* k = seqSaved.get("k"))
    for (const Ctl& c : S) if (c.kind == "knob") if (const Json* q = k->get(c.id)) { SeqS s; s.merge(*q); circNeg(c.id, q, s); seqs[c.id] = s; }
  // MODULATE's knob list
  for (const Json& g : knobList.a) {
    groups.push_back({ g.strOr("label", ""), (int)order.size() });
    if (const Json* ids = g.get("ids")) for (const Json& p : ids->a) if (p.a.size() == 2) order.push_back({ p.a[0].s, p.a[1].s });
  }
  // OPTIONS
  ok = false; lookJson = Json::parse(get(LOOK_STORE), &ok); if (!ok || lookJson.t != Json::Obj) lookJson = Json::object();
  look.hue = lookJson.numOr("hue", look.hue); look.sat = lookJson.numOr("sat", look.sat); look.lit = lookJson.numOr("lit", look.lit);
  keyLast = get(PRIO_STORE) != "low";
  { const std::string f = get(FMMOD_STORE); if (!f.empty()) fmMod = f == "mod"; }
  { const int b = std::atoi(get(BEND_STORE).c_str()); if (std::find(BENDS.begin(), BENDS.end(), b) != BENDS.end()) bendSt = b; }
  // PRESETS
  ok = false; presets = Json::parse(get(PRE_STORE), &ok); if (!ok || presets.t != Json::Arr) presets = Json::array();
  for (Json& p : presets.a) if (p.t == Json::Obj && p.get("k")) migrateDetune(const_cast<Json*>(p.get("k")), const_cast<Json*>(p.get("s")));
  ok = false; const Json cur = Json::parse(get(PRE_CUR), &ok);
  if (ok && cur.t == Json::Obj) { preI = (int)cur.numOr("i", -1); preName = cur.strOr("name", ""); }
  if (!(preI >= 0 && preI < (int)presets.a.size() && presets.a[(size_t)preI].strOr("name", "\x01") == preName)) preI = -1;
  if (preName.empty()) preName = freshName();
  ok = false; const Json f = Json::parse(get(FAV_STORE), &ok); if (ok && f.t == Json::Arr) for (const Json& n : f.a) if (n.t == Json::Str) favs.insert(n.s);
  if (get(SHOW_STORE) == "fav") ppShow = "fav";
  // factory presets: each added once, the first time this library sees it
  ok = false; const Json fac = Json::parse(factory, &ok);
  if (ok) {
    bool ok2 = false; Json seen = Json::parse(get(FAC_SEEN), &ok2); if (!ok2 || seen.t != Json::Arr) seen = Json::array();
    Json fresh = Json::array();
    for (const Json& p : listOf(fac).a) {
      if (p.t != Json::Obj) continue;
      const std::string n = p.strOr("name", ""); bool was = false;
      for (const Json& s : seen.a) if (s.t == Json::Str && s.s == n) was = true;
      if (!was) fresh.a.push_back(p);
    }
    if (!fresh.a.empty()) {
      addPresets(fresh);
      for (const Json& p : fresh.a) seen.a.push_back(Json::str(p.strOr("name", "")));
      put(FAC_SEEN, seen.dump());
    }
  }
  // the knob MODULATE shows
  { std::string id = get(SEQ_SEL); Ctl* c = ctl(id); if (!c || c->kind != "knob") id = "cutoff"; selSeq(id); }
}

void App::engineInit() {
  auto p = [&](const std::string& id, double v) { Json m = Json::object(); m.set("t", Json::str("p")); m.set("id", Json::str(id)); m.set("v", Json::num(v)); host.send(m); };
  for (const Ctl& c : S) p(c.id, c.v);
  { Json m = Json::object(); m.set("t", Json::str("bpm")); m.set("v", Json::num(bpm)); host.send(m); }
  for (const Ctl& c : S) if (c.kind == "knob" && seqs.count(c.id)) {
    Json m = Json::object(); m.set("t", Json::str("seq")); m.set("id", Json::str(c.id)); m.set("s", seqs[c.id].toJson());
    Json r = Json::array(); r.a.push_back(Json::num(c.bip() ? -1 : 0)); r.a.push_back(Json::num(1)); m.set("range", r); host.send(m);
  }
  { Json m = Json::object(); m.set("t", Json::str("prio")); m.set("v", Json::boolean(keyLast)); host.send(m); }
  { Json m = Json::object(); m.set("t", Json::str("fmmod")); m.set("v", Json::boolean(fmMod)); host.send(m); }
  { Json m = Json::object(); m.set("t", Json::str("bendst")); m.set("v", Json::num(bendSt)); host.send(m); }
  p("power", 1);
}

// ---------------------------------------------------------------- controls
Ctl* App::ctl(const std::string& id) { for (Ctl& c : S) if (c.id == id) return &c; return nullptr; }
void App::save() {
  Json st = Json::object(); for (const Ctl& c : S) st.set(c.id, Json::num(c.v));
  put(STORE, st.dump());
}
void App::set(Ctl& c, double v, bool quiet) {
  if (v != v) v = c.def;
  if (c.kind == "knob") v = std::max(c.bip() ? -1.0 : 0.0, std::min(1.0, v));
  else if (c.kind == "sel") v = std::max(0.0, std::min((double)c.n - 1, std::round(v)));
  else v = v != 0 ? 1 : 0;
  c.v = v;
  if (c.kind == "knob" && !c.hidden) dirtyKnobs.insert(c.id); else touch();   // a panel knob: only it is drawn again
  if (quiet) return;
  save();
  Json m = Json::object(); m.set("t", Json::str("p")); m.set("id", Json::str(c.id)); m.set("v", Json::num(v)); host.send(m);
}
void App::resetAll() {
  for (Ctl& c : S) set(c, c.def);
  for (auto& kv : seqs) if (kv.second.act()) { SeqS& s = kv.second; s.on = s.eOn = s.lOn = s.e2On = s.vOn = s.kOn = false; pushSeq(kv.first); }
}

// ---------------------------------------------------------------- knob sequences
SeqS& App::seqOf(const std::string& id) {
  auto it = seqs.find(id); if (it != seqs.end()) return it->second;
  SeqS s; circNeg(id, nullptr, s); return seqs[id] = s;
}
bool App::markOf(const std::string& id) {
  if (seqAct(id)) return true;
  auto it = CIRC.find(id); if (it == CIRC.end()) return false;
  for (auto& kv : it->second) if (val(kv.second) > 0.005) return true;
  return false;
}
void App::saveSeq() {
  Json k = Json::object(); for (auto& kv : seqs) k.set(kv.first, kv.second.toJson());
  Json j = Json::object(); j.set("bpm", Json::num(bpm)); j.set("k", k);
  put(SEQ_STORE, j.dump());
}
void App::pushSeq(const std::string& id) {
  Ctl* c = ctl(id); if (!c) return;
  SeqS& s = seqOf(id);
  Json m = Json::object(); m.set("t", Json::str("seq")); m.set("id", Json::str(id)); m.set("s", s.toJson());
  Json r = Json::array(); r.a.push_back(Json::num(c->bip() ? -1 : 0)); r.a.push_back(Json::num(1)); m.set("range", r);
  host.send(m);
  if (!s.act()) modShown.erase(id);
  saveSeq(); touch();
}
void App::selSeq(const std::string& id) { edC = id; put(SEQ_SEL, id); seqOf(id); touch(); }
void App::stepKnob(int d) {
  if (order.empty()) return;
  int i = 0; for (size_t k = 0; k < order.size(); k++) if (order[k].first == edC) i = (int)k;
  const int n = (int)order.size(); selSeq(order[(size_t)(((i + d) % n + n) % n)].first);
}
void App::change(const std::function<void(SeqS&)>& fn) { if (edC.empty()) return; fn(seqOf(edC)); pushSeq(edC); }
Ctl* App::circOf(const std::string& k) {
  auto it = CIRC.find(edC); if (it == CIRC.end()) return nullptr;
  auto j = it->second.find(k); return j == it->second.end() ? nullptr : ctl(j->second);
}
void App::toggleSource(const std::string& k) {
  Ctl* c = (k == "e" || k == "l") ? circOf(k) : nullptr;
  if (!c) { change([&](SeqS& s) { s.onOf(k) = !s.onOf(k); }); return; }
  SeqS& s = seqOf(edC);
  if (circMemo.empty()) circMemo = { { "fEnv", 0.45 }, { "fMod", 0.3 }, { "o1mod", 0.1 }, { "o2mod", 0.1 } };
  if (c->v > 0.005 || s.onOf(k)) { if (c->v > 0.005) circMemo[c->id] = c->v; set(*c, 0); change([&](SeqS& q) { q.onOf(k) = false; }); }
  else set(*c, circMemo[c->id]);
  touch();
}
void App::sourceDepth(const std::string& k, double v) {
  v = std::round(v * 100) / 100; if (std::abs(v) <= .02) v = 0;
  Ctl* cc = (k == "e" || k == "l") ? circOf(k) : nullptr;
  if (cc) { set(*cc, std::max(0.0, v)); change([&](SeqS& s) { s.onOf(k) = v < 0; if (v < 0) s.depthOf(k) = v; }); return; }
  change([&](SeqS& s) { s.depthOf(k) = v; s.onOf(k) = true; });
}
bool App::sourceLit(const std::string& k) {
  SeqS& s = seqOf(edC);
  Ctl* c = (k == "e" || k == "l") ? circOf(k) : nullptr;
  if (!c) return s.onOf(k);
  return c->v > 0.005 || (s.onOf(k) && s.depthOf(k) < 0);
}
double App::sourceShown(const std::string& k) {
  SeqS& s = seqOf(edC);
  Ctl* c = (k == "e" || k == "l") ? circOf(k) : nullptr;
  if (!c) return s.depthOf(k);
  const bool neg = s.onOf(k) && s.depthOf(k) < 0; return neg ? s.depthOf(k) : c->v;
}
double App::mk(const std::string& m) {
  if (edC.empty()) return 0;
  SeqS& s = seqOf(edC);
  if (m == "len") return (s.len - 1) / 15;
  if (m == "div") { auto it = std::find(DIVS.begin(), DIVS.end(), s.div); return it == DIVS.end() ? -1.0 / 7 : (double)(it - DIVS.begin()) / (DIVS.size() - 1); }
  if (m == "depth") return s.depth;
  if (m == "slew") return std::sqrt(s.slew / 2);
  if (m == "drift") return s.drift / 50;
  return 0;
}
void App::mkSet(const std::string& m, double v) {
  v = std::max(mkBip(m) ? -1.0 : 0.0, std::min(1.0, v));
  if (std::abs(v - mk(m)) < 1e-6) return;
  change([&](SeqS& s) {
    if (m == "len") s.len = 1 + std::round(v * 15);
    else if (m == "div") s.div = DIVS[(size_t)std::round(v * (DIVS.size() - 1))];
    else if (m == "depth") s.depth = std::round(v * 100) / 100;
    else if (m == "slew") s.slew = 2 * v * v;
    else if (m == "drift") { double d = std::round(v * 50); if (std::abs(d) <= 1) d = 0; s.drift = d; }
  });
}
void App::paintSteps(int i0, double v0, int i, double v) {
  change([&](SeqS& s) {
    const int n = std::abs(i - i0);
    for (int k = 0; k <= n; k++) { const int j = i0 + (i > i0 ? 1 : i < i0 ? -1 : 0) * k; s.steps[(size_t)j] = n ? v0 + (v - v0) * k / n : v; }
    s.on = true;
  });
}
void App::onSeqPos(const Pos& p) {
  const int was = edC.empty() ? -1 : stepOf(edC);
  lastPos = p;
  if (!edC.empty() && stepOf(edC) != was) stepDirty = true;
  if (p.has) for (auto& kv : p.v) if (seqAct(kv.first)) { auto it = modShown.find(kv.first); if (it == modShown.end() || it->second != kv.second) { modShown[kv.first] = kv.second; dirtyKnobs.insert(kv.first); } }
}
int App::stepOf(const std::string& id) {
  auto it = seqs.find(id); if (it == seqs.end() || !it->second.on || !lastPos.has) return -1;
  const SeqS& s = it->second; auto ph = lastPos.ph.find(id);
  const double n = std::floor((ph != lastPos.ph.end() ? ph->second : lastPos.pos) / s.div);
  const double L = s.len; return (int)std::fmod(std::fmod(n, L) + L, L);
}

// ---------------------------------------------------------------- RANDOMISE
namespace {
template <class T> const T& pickOf(App& a, const std::vector<T>& v) { return v[(size_t)std::floor(a.R() * v.size())]; }
}
void App::pattern(const std::string& a) {
  auto rnd = [&](double lo, double hi) { return lo + R() * (hi - lo); };
  change([&](SeqS& s) {
    if (a == "walk") {
      double v = rnd(-.5, .5); for (int i = 0; i < 16; i++) { s.steps[(size_t)i] = q2(v); v += rnd(-.35, .35); if (std::abs(v) > 1) v *= .7; }
      s.len = pickOf<double>(*this, { 8, 16, 16 }); s.slew = std::max(s.slew, .06);
    } else if (a == "euclid") {
      const double n = pickOf<double>(*this, { 8, 12, 16, 16 }), k = std::max(2.0, std::round(n * rnd(.25, .6))), r = std::floor(rnd(0, n)), lo = pickOf<double>(*this, { -.6, -.3, 0 });
      for (int i = 0; i < 16; i++) { const double j = std::fmod(i + r, n); s.steps[(size_t)i] = std::floor((j + 1) * k / n) - std::floor(j * k / n) != 0 ? 1 : lo; }
      s.len = n; s.slew = std::min(s.slew, .03);
    } else if (a == "steps") {
      const std::vector<double> lv = { -1, -.5, -.25, 0, .25, .5, 1 }; const std::vector<double> pal = { pickOf(*this, lv), pickOf(*this, lv), pickOf(*this, lv), 0 };
      double v = pal[0]; for (int i = 0; i < 16; i++) { if (R() < .55) v = pickOf(*this, pal); s.steps[(size_t)i] = v; }
      s.len = pickOf<double>(*this, { 4, 8, 8, 16 }); s.slew = std::min(s.slew, .02);
    } else if (a == "chaos") {
      for (int i = 0; i < 16; i++) s.steps[(size_t)i] = q2(rnd(-1, 1));
      s.len = 3 + std::floor(rnd(0, 14)); s.div = pickOf<double>(*this, { 1, 2, 4, 8, 16 }); s.slew = R() < .5 ? 0 : std::pow(rnd(0, 1.2), 2); s.depth = rnd(.3, 1);
      s.drift = R() < .9 ? std::round((R() < .5 ? -1 : 1) * rnd(6, 40)) : 0;
    } else if (a == "clear") { s.steps.fill(0); return; }
    else return;
    s.on = true;
  });
}
void App::seqsOff(bool mods) {
  for (auto& kv : seqs) if (kv.second.act()) {
    SeqS& s = kv.second; s.on = false; if (mods) s.eOn = s.lOn = s.e2On = s.vOn = s.kOn = false;
    pushSeq(kv.first);
  }
}
std::vector<Ctl*> App::vis() {
  std::vector<Ctl*> v;
  for (Ctl& c : S) if (c.kind == "knob" && !c.hidden && c.id != "eTone" && c.id != "eSpread" && SAFE(c)) v.push_back(&c);
  return v;
}
void App::dice(const std::string& k) {
  auto rnd = [&](double lo, double hi) { return lo + R() * (hi - lo); };
  auto shuffle = [&](std::vector<Ctl*> v) {   // .sort(() => Math.random() - .5): any order will do
    for (size_t i = v.size(); i > 1; i--) std::swap(v[i - 1], v[(size_t)std::floor(R() * i)]); return v; };
  auto noEcho = [&]() { std::vector<Ctl*> v; for (Ctl* c : vis()) if (c->id != "eFb" && c->id != "eMix") v.push_back(c); return v; };
  if (k == "nudge") {
    for (Ctl& c : S) if (c.kind == "knob" && SAFE(c)) set(c, c.v + rnd(-.08, .08) * (c.bip() ? .5 : 1));
    for (auto& kv : seqs) { SeqS& s = kv.second; bool t = false; for (auto& m : MODS) { std::string key = m.first.substr(0, m.first.size() - 2); if (s.onOf(key)) { s.depthOf(key) = q2(s.depthOf(key) + rnd(-.05, .05)); t = true; } } if (t) pushSeq(kv.first); }
  } else if (k == "groove") {
    seqsOff(false);
    std::vector<std::string> pool = { "cutoff", "res", "fD", "aD", "mix2", "fS", "o1pw" };
    for (size_t i = pool.size(); i > 1; i--) std::swap(pool[i - 1], pool[(size_t)std::floor(R() * i)]);
    const int n = 2 + (int)std::floor(rnd(0, 2)); const double len = pickOf<double>(*this, { 8, 16 });
    for (int i = 0; i < n; i++) {
      const std::string id = pool[(size_t)i]; const std::string saveEd = edC; edC = id;
      pattern(pickOf<std::string>(*this, { "euclid", "steps", "walk" })); edC = saveEd;
      SeqS& s = seqOf(id);
      s.len = len == 8 && s.len > 8 ? 8 : s.len; s.div = pickOf<double>(*this, { 1, 1, 2 }); s.drift = 0; s.depth = rnd(.2, .45); s.slew = pickOf<double>(*this, { 0, .01, .03, .08 }); s.on = true; pushSeq(id);
    }
  } else if (k == "patch") {
    for (Ctl& c : S) {
      if (REV(c.id)) continue;
      auto er = ECHO_RANGE.find(c.id);
      if (er != ECHO_RANGE.end()) set(c, rnd(er->second.first, er->second.second));
      else if (c.kind == "knob" && SAFE(c)) {
        if (c.bip()) set(c, c.id == "tune" ? rnd(-.15, .15) : (c.id.size() > 5 && c.id.substr(c.id.size() - 5) == "pitch") ? pickOf<double>(*this, { 0, 0, 0, 7.0 / 12, -5.0 / 12, 1, -1 }) : rnd(-.3, .3));
        else set(c, std::pow(R(), (c.id.rfind("mix", 0) == 0 || c.id == "cutoff") ? .6 : 1));
      } else if (c.kind == "sel") set(c, std::floor(rnd(0, c.n)));
      else if (c.kind == "sw" && c.id != "outSel") set(c, R() < .5 ? 0 : 1);
    }
    if (val("mix1") < .3 && val("mix2") < .3) set("mix1", .6);
    set("vcaHold", 1);
    seqsOff(false);
    { auto pool = shuffle(noEcho()); const int n = 2 + (int)std::floor(rnd(0, 2));
      for (int i = 0; i < n && i < (int)pool.size(); i++) {
        const std::string id = pool[(size_t)i]->id; const std::string saveEd = edC; edC = id; pattern("walk"); edC = saveEd;
        SeqS& s = seqOf(id); s.len = 16; s.div = pickOf<double>(*this, { 16, 32, 64 }); s.slew = std::round(rnd(1, 2) * 100) / 100; s.depth = q2(rnd(.25, .5)); s.drift = 0; s.on = true; pushSeq(id);
      } }
    for (auto& kv : seqs) { SeqS& s = kv.second; if (s.eOn || s.lOn || s.e2On || s.vOn || s.kOn) { s.eOn = s.lOn = s.e2On = s.vOn = s.kOn = false; pushSeq(kv.first); } }
    { auto pool = shuffle(noEcho()); const int n = 1 + (int)std::floor(rnd(0, 3));
      for (int i = 0; i < n && i < (int)pool.size(); i++) {
        const std::string id = pool[(size_t)i]->id;
        const std::string key = pickOf<std::string>(*this, { "l", "e2", "e", "v", "k" });
        auto ci = CIRC.find(id);
        if (ci != CIRC.end() && ((key == "e" && ci->second.count("e")) || (key == "l" && ci->second.count("l")))) continue;
        SeqS& s = seqOf(id); s.onOf(key) = true; s.depthOf(key) = q2((R() < .5 ? -1 : 1) * rnd(.1, .4)); pushSeq(id);
      } }
  } else if (k == "pnudge") {
    for (Ctl& c : S) if (c.kind == "knob" && SAFE(c)) set(c, c.v + rnd(-.2, .2) * (c.bip() ? .5 : 1));
    for (Ctl& c : S) if (R() < .12) {
      if (c.kind == "sel") set(c, std::max(0.0, std::min((double)c.n - 1, c.v + (R() < .5 ? -1 : 1))));
      else if (c.kind == "sw" && c.id != "outSel" && c.id != "vcaHold" && !REV(c.id)) set(c, c.v ? 0 : 1);
    }
    for (auto& kv : seqs) { SeqS& s = kv.second; bool t = false; for (const char* key : { "l", "e2", "e", "v", "k" }) if (s.onOf(key)) { s.depthOf(key) = q2(s.depthOf(key) + rnd(-.15, .15)); t = true; } if (t) pushSeq(kv.first); }
    if (val("mix1") < .3 && val("mix2") < .3) set("mix1", .6);
  } else if (k == "mess") {
    seqsOff(false);
    auto pool = shuffle(noEcho()); const int n = 4 + (int)std::floor(rnd(0, 5));
    for (int i = 0; i < n && i < (int)pool.size(); i++) { const std::string id = pool[(size_t)i]->id; const std::string saveEd = edC; edC = id; pattern("chaos"); edC = saveEd; }
  } else if (k == "tone") tone("");
  else tone(k);   // TYPE: pluck, sustain, pad, bass, lead, keys
  touch();
}
void App::tone(const std::string& kind) {
  seqsOff(true);
  ToneOut t = makeTone([this] { return R(); }, 1, kind);   // TONE MOD fixed at full (Johnny)
  for (Ctl& c : S) for (auto& kv : t.k) if (kv.first == c.id && c.id != "voice") set(c, kv.second);
  if (t.mono) set("voice", 0);
  for (auto& kv : t.seqs) { SeqS& s = seqOf(kv.first); s.merge(kv.second); pushSeq(kv.first); }
  for (auto& kv : t.mods) { SeqS& s = seqOf(kv.first); s.merge(kv.second); pushSeq(kv.first); }
  preName = freshName(); preI = -1; savePre();
}

// ---------------------------------------------------------------- PRESETS
std::string App::freshName() {
  auto taken = [&](const std::string& n) { for (const Json& p : presets.a) if (p.strOr("name", "") == n) return true; return false; };
  std::string n = makeName([this] { return R(); });
  for (int t = 0; t < 20 && taken(n); t++) n = makeName([this] { return R(); });
  return n;
}
void App::savePre() {
  put(PRE_STORE, presets.dump());
  Json c = Json::object(); c.set("i", Json::num(preI)); c.set("name", Json::str(preName)); put(PRE_CUR, c.dump());
  touch();
}
void App::saveFavs() { Json f = Json::array(); for (auto& n : favs) f.a.push_back(Json::str(n)); put(FAV_STORE, f.dump()); touch(); }
void App::loadPre(int i) {
  if (i < 0 || i >= (int)presets.a.size()) return;
  Json& p = presets.a[(size_t)i];
  preI = i; preName = p.strOr("name", "");
  Json* k = const_cast<Json*>(p.get("k")); if (!k) return;
  noNarrow(*k); migrateDetune(k, const_cast<Json*>(p.get("s")));
  for (Ctl& c : S) { const Json* v = k->get(c.id); set(c, v && v->t == Json::Num ? v->n : c.def); }
  const Json* ps = p.get("s");
  for (Ctl& c : S) {
    if (c.kind != "knob") continue;
    const Json* now = ps ? ps->get(c.id) : nullptr; if (now && now->t != Json::Obj) now = nullptr;
    if (!seqs.count(c.id) && !now) continue;
    SeqS s; if (now) s.merge(*now); if (!now || !now->get("steps")) s.steps.fill(0);
    circNeg(c.id, now, s); seqs[c.id] = s; pushSeq(c.id);
  }
  if (p.numOr("bpm", 0)) setBpm(p.numOr("bpm", 96));
  savePre();
}
void App::stepPre(int d) {
  const int n = (int)presets.a.size(); if (!n) return;
  loadPre(preI < 0 ? (d > 0 ? 0 : n - 1) : ((preI + d) % n + n) % n);
}
void App::rollName() { preName = freshName(); preI = -1; savePre(); }
void App::savePreset() {
  Json s = Json::object();
  for (auto& kv : seqs) if (kv.second.act() || kv.second.anyStep()) s.set(kv.first, kv.second.toJson());
  Json k = Json::object(); for (const Ctl& c : S) k.set(c.id, Json::num(c.v));
  Json p = Json::object(); p.set("name", Json::str(preName)); p.set("k", k); p.set("s", s); p.set("bpm", Json::num(bpm));
  if (preI >= 0 && preI < (int)presets.a.size() && presets.a[(size_t)preI].strOr("name", "") == preName) presets.a[(size_t)preI] = p;
  else presets.a.push_back(p);
  preName = freshName(); preI = -1; savePre();
}
void App::deletePreset() {
  if (preI < 0 || preI >= (int)presets.a.size()) return;
  favs.erase(presets.a[(size_t)preI].strOr("name", "")); saveFavs();
  presets.a.erase(presets.a.begin() + preI); preI = -1; preName = freshName(); savePre();
}
void App::toggleFav(int i) {
  if (i < 0 || i >= (int)presets.a.size()) return;
  const std::string n = presets.a[(size_t)i].strOr("name", "");
  if (favs.count(n)) favs.erase(n); else favs.insert(n);
  saveFavs();
}
void App::setShow(const std::string& s) { ppShow = s; put(SHOW_STORE, s); touch(); }
std::vector<int> App::shown() {
  std::vector<int> v;
  for (int i = 0; i < (int)presets.a.size(); i++) if (ppShow == "all" || favs.count(presets.a[(size_t)i].strOr("name", ""))) v.push_back(i);
  return v;
}
Json App::listOf(const Json& j) {
  if (j.t == Json::Arr) return j;
  if (j.t == Json::Obj) if (const Json* p = j.get("presets")) if (p->t == Json::Arr) return *p;
  return Json::array();
}
int App::addPresets(const Json& list) {
  int n = 0;
  for (const Json& p0 : list.a) {
    if (p0.t != Json::Obj) continue;
    const Json* nm = p0.get("name"); const Json* k0 = p0.get("k");
    if (!nm || nm->t != Json::Str || !k0 || k0->t != Json::Obj) continue;
    bool dup = false; for (const Json& q : presets.a) if (q.strOr("name", "") == nm->s) dup = true;
    if (dup) continue;
    Json k = *k0; Json s = p0.get("s") && p0.get("s")->t == Json::Obj ? *p0.get("s") : Json::object();
    migrateDetune(&k, &s);
    Json p = Json::object(); p.set("name", *nm); p.set("k", k); p.set("s", s);
    if (const Json* b = p0.get("bpm")) if (b->t != Json::Null) p.set("bpm", *b);
    presets.a.push_back(p); n++;
  }
  if (n) savePre();
  return n;
}
namespace {
// JSON.stringify(x, null, 1)
void pretty(const Json& j, std::string& out, int ind) {
  const std::string pad(ind + 1, ' '), end(ind, ' ');
  if (j.t == Json::Arr && !j.a.empty()) { out += "[\n"; for (size_t i = 0; i < j.a.size(); i++) { out += pad; pretty(j.a[i], out, ind + 1); out += i + 1 < j.a.size() ? ",\n" : "\n"; } out += end + "]"; }
  else if (j.t == Json::Obj && !j.o.empty()) { out += "{\n"; for (size_t i = 0; i < j.o.size(); i++) { out += pad; Json::esc(out, j.o[i].first); out += ": "; pretty(j.o[i].second, out, ind + 1); out += i + 1 < j.o.size() ? ",\n" : "\n"; } out += end + "}"; }
  else j.write(out);
}
}
std::string App::exportText(bool favsOnly) {
  Json list = Json::array(); for (const Json& p : presets.a) if (!favsOnly || favs.count(p.strOr("name", ""))) list.a.push_back(p);
  Json f = Json::object(); f.set("app", Json::str("FILTH")); f.set("version", Json::str(version)); f.set("presets", list);
  std::string out; pretty(f, out, 0); return out;
}

// ---------------------------------------------------------------- OPTIONS
void App::setLook(double hue, double sat, double lit) {
  look = { hue, sat, lit };
  if (!lookJson.has("hue")) {   // the page's defaults for the rest (3D lights, finish ...), as it would have saved them
    bool ok = false;
    lookJson = Json::parse("{\"hue\":0.24166666666666667,\"sat\":1,\"lit\":0.9,\"finish\":\"plastic\",\"text\":0.81,\"lens\":0,\"lights\":{\"left\":{\"c\":\"#ffffff\",\"i\":2},\"right\":{\"c\":\"#d6d6d6\",\"i\":1.91},\"amb\":{\"c\":\"#ffffff\",\"i\":2}}}", &ok);
  }
  lookJson.set("hue", Json::num(hue)); lookJson.set("sat", Json::num(sat)); lookJson.set("lit", Json::num(lit));
  put(LOOK_STORE, lookJson.dump()); touch();
}
void App::setPrio(bool last) { keyLast = last; put(PRIO_STORE, last ? "last" : "low"); Json m = Json::object(); m.set("t", Json::str("prio")); m.set("v", Json::boolean(last)); host.send(m); touch(); }
void App::setFm(bool mod) { fmMod = mod; put(FMMOD_STORE, mod ? "mod" : "orig"); Json m = Json::object(); m.set("t", Json::str("fmmod")); m.set("v", Json::boolean(mod)); host.send(m); touch(); }
void App::setBend(int st) { bendSt = st; put(BEND_STORE, std::to_string(st)); Json m = Json::object(); m.set("t", Json::str("bendst")); m.set("v", Json::num(st)); host.send(m); touch(); }
void App::setBpm(double b) { bpm = b; Json m = Json::object(); m.set("t", Json::str("bpm")); m.set("v", Json::num(b)); host.send(m); saveSeq(); touch(); }

// ---------------------------------------------------------------- notes
void App::noteOn(int n, const std::string& src) {
  auto& s = down[n]; if (!s.empty()) { s.insert(src); return; }
  s.insert(src); Json m = Json::object(); m.set("t", Json::str("on")); m.set("n", Json::num(n)); m.set("v", Json::num(1)); host.send(m);
}
void App::noteOff(int n, const std::string& src) {
  auto it = down.find(n); if (it == down.end()) return;
  it->second.erase(src); if (!it->second.empty()) return;
  down.erase(it); Json m = Json::object(); m.set("t", Json::str("off")); m.set("n", Json::num(n)); host.send(m);
}
void App::allKeysOff(const std::string& src) {
  std::vector<int> ns; for (auto& kv : down) if (kv.second.count(src)) ns.push_back(kv.first);
  for (int n : ns) noteOff(n, src);
}

}  // namespace filth
