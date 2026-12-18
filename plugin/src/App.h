// FILTH's panel logic, without a web view: a port of the page's own app code (index.html: the
// controls, the knob sequences and MODULATE, RANDOMISE, PRESETS, OPTIONS; names.js; tone.js).
// It talks to the plugin exactly as the page did: the same messages to the engine ({t:'p', id, v},
// {t:'seq', ...}, ...) and the same storage keys and formats (so presets, saved projects and the
// shared library are unchanged, and preset files go both ways between the site and the plugin).
#pragma once
#include <array>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
#include "../engine/json.h"

namespace filth {

// what the app needs from the plugin
struct AppHost {
  virtual ~AppHost() = default;
  virtual void send(const Json& msg) = 0;                                      // to the engine (the page's postMessage)
  virtual void storeSet(const std::string& k, const std::string* v) = 0;      // the page's localStorage (v null: removed)
};

// one knob's modulation (the page's SEQ_DEF, same keys and order)
struct SeqS {
  bool on = false; double len = 8, div = 1, depth = 0.5, slew = 0.03, drift = 0; bool rt = false;
  std::array<double, 16> steps{};
  bool eOn = false; double eDepth = 0.3; bool lOn = false; double lDepth = 0.2;
  bool e2On = false; double e2Depth = 0.3; bool vOn = false; double vDepth = 0.3; bool kOn = false; double kDepth = 0.3;
  bool act() const { return on || eOn || lOn || e2On || vOn || kOn; }
  bool anyStep() const { for (double v : steps) if (v != 0) return true; return false; }
  void merge(const Json& j);   // Object.assign(this, j)
  Json toJson() const;
  // the mod sources by key: 'e' ENV 2, 'l' LFO, 'e2' ENV 1, 'v' VEL, 'k' KEY
  bool& onOf(const std::string& k) { return k == "e" ? eOn : k == "l" ? lOn : k == "e2" ? e2On : k == "v" ? vOn : kOn; }
  double& depthOf(const std::string& k) { return k == "e" ? eDepth : k == "l" ? lDepth : k == "e2" ? e2Depth : k == "v" ? vDepth : kDepth; }
};

struct Ctl {
  std::string id, kind, scale;   // kind: knob / sel / sw
  double def = 0, v = 0; int n = 0; bool inv = false, hidden = false;
  bool bip() const { return scale == "bip"; }
  double toU(double x) const { return bip() ? (x + 1) / 2 : x; }
  double fromU(double u) const { return bip() ? u * 2 - 1 : u; }
};

class App {
public:
  // spec: the page's controls (src/controls.json); knobList: MODULATE's list (layout.json lower.knobList);
  // store: this instance's keys and the shared library, as the page found them; factory: factory.json
  App(AppHost& host, const Json& spec, const Json& knobList, const Json& store, const std::string& factory);
  void engineInit();   // what the page tells the engine when it opens

  AppHost& host;
  std::string version;   // for exported preset files
  std::vector<Ctl> S;
  Ctl* ctl(const std::string& id);
  void set(Ctl& c, double v, bool quiet = false);   // c.set
  void set(const std::string& id, double v) { if (Ctl* c = ctl(id)) set(*c, v); }
  double val(const std::string& id) { Ctl* c = ctl(id); return c ? c->v : 0; }
  bool pwInactive(int vco) { return (int)val(vco == 1 ? "o1wave" : "o2wave") != 2; }
  void resetAll();

  // ---- knob sequences and MODULATE
  std::map<std::string, SeqS> seqs;
  SeqS& seqOf(const std::string& id);
  bool seqAct(const std::string& id) const { auto it = seqs.find(id); return it != seqs.end() && it->second.act(); }
  bool markOf(const std::string& id);   // the knob's LED: a sequence or mod source moves it
  void pushSeq(const std::string& id);
  void saveSeq();
  double bpm = 96;
  std::string edC;                                     // the knob MODULATE shows
  std::vector<std::pair<std::string, std::string>> order;   // MODULATE's list: id, name
  std::vector<std::pair<std::string, int>> groups;         // its section names, and where each starts in order
  void selSeq(const std::string& id);
  void pickSeq(const std::string& id) { if (id != edC && isListed(id)) selSeq(id); }
  bool isListed(const std::string& id) const { for (auto& o : order) if (o.first == id) return true; return false; }
  void stepKnob(int d);
  void change(const std::function<void(SeqS&)>& fn);
  // the circuit's own amounts in place of a source (CUTOFF's ENV 2 / LFO, each PITCH's LFO)
  Ctl* circOf(const std::string& k);
  void toggleSource(const std::string& k);       // a source's on key
  void sourceDepth(const std::string& k, double v);   // its slider, -1..1
  bool sourceLit(const std::string& k);
  double sourceShown(const std::string& k);
  // the small knobs: len, div, depth, slew, drift
  double mk(const std::string& m);
  void mkSet(const std::string& m, double v);
  bool mkBip(const std::string& m) const { return m == "drift"; }
  void pattern(const std::string& a);   // WALK EUCLID STEPS CHAOS CLEAR
  void paintSteps(int i0, double v0, int i, double v);
  // the engine's sequencer report
  struct Pos { bool has = false; double pos = 0; bool ext = false; std::map<std::string, double> ph, v; } lastPos;
  std::map<std::string, double> modShown;   // white dot on a knob's scale
  std::set<std::string> dirtyKnobs; bool stepDirty = false;   // what the last reports moved (the panel redraws just those)
  void onSeqPos(const Pos& p);
  int stepOf(const std::string& id);
  static const std::vector<double> DIVS;
  static const std::vector<std::string> DIVN;

  // ---- RANDOMISE
  void dice(const std::string& k);   // tone, nudge, groove, patch, pnudge, mess, or a TYPE (pluck ... keys)

  // ---- PRESETS
  Json presets = Json::array();
  int preI = -1; std::string preName;
  std::set<std::string> favs; std::string ppShow = "all";
  void loadPre(int i);
  void stepPre(int d);
  void rollName();
  void savePreset();
  void deletePreset();
  void toggleFav(int i);
  void setShow(const std::string& s);
  std::vector<int> shown();
  int addPresets(const Json& list);
  std::string exportText(bool favsOnly);
  static Json listOf(const Json& j);

  // ---- OPTIONS
  struct Look { double hue = 87.0 / 360, sat = 1, lit = 0.9; } look;
  Json lookJson;   // the page's whole look (3D lights, finish ...), kept as it was
  void setLook(double hue, double sat, double lit);
  bool keyLast = true, fmMod = true; int bendSt = 12;
  static const std::vector<int> BENDS;
  void setPrio(bool last);
  void setFm(bool mod);
  void setBend(int st);
  void setBpm(double b);

  // ---- notes (computer keys)
  void noteOn(int n, const std::string& src);
  void noteOff(int n, const std::string& src);
  void allKeysOff(const std::string& src);
  int octave = 4;

  // anything the panel shows changed
  unsigned rev = 1;
  void touch() { rev++; }

  // random numbers, as Math.random
  double R() { return uni(rng); }
  std::string freshName();

private:
  void save();   // STORE
  void savePre();
  void saveFavs();
  std::string get(const std::string& k) const;
  void put(const std::string& k, const std::string& v);
  Json storeMap;
  std::map<std::string, double> circMemo;
  std::map<int, std::set<std::string>> down;
  std::mt19937_64 rng{std::random_device{}()};
  std::uniform_real_distribution<double> uni{0.0, 1.0};
  void seqsOff(bool mods);
  std::vector<Ctl*> vis();
  void tone(const std::string& kind);
};

// names.js and tone.js
std::string makeName(const std::function<double()>& R);
void setNameWords(const std::string& namesJs);   // the word lists, from the site's names.js
struct ToneOut { std::string kind; std::vector<std::pair<std::string, double>> k; std::map<std::string, Json> seqs, mods; bool mono = false; };
ToneOut makeTone(const std::function<double()>& R, double amount, const std::string& want);
// dsp.js migrateDetune and the page's noNarrow, for panels and presets saved by older versions
void migrateDetune(Json* k, Json* s);
void noNarrow(Json& k);

}  // namespace filth
