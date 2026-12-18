#include "Plugin.h"

using filth::Json;
using filth::Msg;

namespace {
const char* const STORE_KEY = "polivoks-model-v1";   // the page's knob values (index.html STORE)
juce::String text(const std::string& s) { return juce::String::fromUTF8(s.c_str(), (int)s.size()); }
std::string utf8(const juce::String& s) { return s.toStdString(); }
}

// ============================================================================
//  processor
// ============================================================================
FilthProcessor::FilthProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
  for (int i = 0; i < filth::N_PARAMS; i++) {
    const auto& d = filth::PARAMS[i];
    engineId[(size_t)i] = filth::idOf(d.id);
    jassert(engineId[(size_t)i] >= 0);
    juce::RangedAudioParameter* p;
    if (d.knob) p = new juce::AudioParameterFloat(juce::ParameterID{d.id, 1}, d.name, juce::NormalisableRange<float>((float)d.lo, (float)d.hi), (float)d.def);
    else { juce::StringArray l; for (int k = 0; k < d.nLabels; k++) l.add(d.labels[k]); p = new juce::AudioParameterChoice(juce::ParameterID{d.id, 1}, d.name, l, (int)d.def); }
    addParameter(p); params.push_back(p);
    echo[(size_t)i] = -1; seen[(size_t)i] = p->getValue();
  }
  // first run: what the page tells a new engine with nothing saved (src/DefaultState.json, from tools/probe.js)
  bool ok = false;
  Json d = Json::parse(std::string(BinaryData::DefaultState_json, (size_t)BinaryData::DefaultState_jsonSize), &ok);
  for (const Json& m : d.a) remember(m);
  // the shared preset library
  ok = false; Json lib = Json::parse(utf8(libraryFile().loadFileAsString()), &ok);
  if (ok && lib.t == Json::Obj) library = lib;
  setLatencySamples(Q);
  startTimerHz(30);
}

FilthProcessor::~FilthProcessor() {
  stopTimer();
  if (libraryDirty) saveLibrary();
  delete fresh.exchange(nullptr); delete retired.exchange(nullptr);
}

bool FilthProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
  return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

// ---------------------------------------------------------------- engine state
void FilthProcessor::remember(const Json& m) {
  const std::string t = m.strOr("t", "");
  juce::ScopedLock sl(stateLock);
  if (t == "p" || t == "seq") engineState.set(t + ":" + m.strOr("id", ""), m);
  else if (t == "bpm" || t == "prio" || t == "fmmod" || t == "bendst") engineState.set(t, m);
}
void FilthProcessor::replay(filth::Synth& s) {
  juce::ScopedLock sl(stateLock);
  for (const auto& kv : engineState.o) { Msg m; if (Msg::fromJson(kv.second, m)) s.msg(m); }
}
std::unique_ptr<filth::Synth> FilthProcessor::buildSynth(double rate) {
  auto s = std::make_unique<filth::Synth>(rate);
  replay(*s);
  return s;
}
void FilthProcessor::push(const Msg& m) {
  juce::ScopedLock sl(pushLock);
  const auto w = inFifo.write(1);
  if (w.blockSize1 > 0) inMsgs[(size_t)w.startIndex1] = m;
}

void FilthProcessor::prepareToPlay(double sampleRate, int) {
  if (!synth || sampleRate != sr) {
    sr = sampleRate;
    delete fresh.exchange(nullptr);
    synth = buildSynth(sr);
    held.fill(0); sustained.fill(false); pedal = false;
    pendN = 0;
    std::fill(ringL.begin(), ringL.end(), 0.f); std::fill(ringR.begin(), ringR.end(), 0.f);
    ringR0 = 0; ringW = Q;   // the output runs one quantum behind the synth
  }
  setLatencySamples(Q);
}

// ---------------------------------------------------------------- the page
void FilthProcessor::pageMessage(const juce::String& json) {
  bool ok = false; Json d = Json::parse(utf8(json), &ok); if (!ok) return;
  Msg m; if (!Msg::fromJson(d, m)) return;
  if (m.t == Msg::P) {
    const int i = paramOf(m.id);
    if (i >= 0 && m.v == m.v) {
      auto* p = params[(size_t)i];
      const float norm = p->convertTo0to1((float)m.v);
      if (std::abs(p->getValue() - norm) > 1e-6f) {
        echo[(size_t)i] = norm;
        if (!gesture[(size_t)i]) { p->beginChangeGesture(); gesture[(size_t)i] = true; }
        touched[(size_t)i] = juce::Time::getMillisecondCounter();
        p->setValueNotifyingHost(norm);
        echo[(size_t)i] = p->getValue();
      }
    }
  }
  remember(d);
  push(m);   // the engine gets the page's exact value, not the parameter's float
}

bool FilthProcessor::isShared(const std::string& k) {
  return k == "polivoks-presets-v1" || k == "polivoks-preset-favs" || k == "polivoks-look" || k == "polivoks-factory-seen" || k == "polivoks-preset-show";
}
juce::File FilthProcessor::libraryFile() {
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("FILTH").getChildFile("library.json");
}
void FilthProcessor::saveLibrary() {
  std::string s; { juce::ScopedLock sl(stateLock); s = library.dump(); libraryDirty = false; }
  auto f = libraryFile(); f.getParentDirectory().createDirectory();
  f.replaceWithText(text(s), false, false, nullptr);
}
void FilthProcessor::pageStore(const juce::String& json) {
  bool ok = false; Json d = Json::parse(utf8(json), &ok); if (!ok) return;
  const std::string k = d.strOr("k", ""); const Json* v = d.get("v"); if (k.empty()) return;
  juce::ScopedLock sl(stateLock);
  Json& target = isShared(k) ? library : store;
  if (!v || v->t != Json::Str) target.erase(k); else target.set(k, *v);
  if (isShared(k)) { libraryDirty = true; libraryTouched = juce::Time::getMillisecondCounter(); }
}
std::string FilthProcessor::initStoreJson() {
  juce::ScopedLock sl(stateLock);
  // the knob values the page opens with are the engine's (the DAW may have moved some while it was shut)
  bool ok = false; const Json* cur = store.get(STORE_KEY);
  Json knobs = cur ? Json::parse(cur->s, &ok) : Json::object(); if (!ok || knobs.t != Json::Obj) knobs = Json::object();
  for (const auto& kv : engineState.o)
    if (kv.second.strOr("t", "") == "p") { const std::string id = kv.second.strOr("id", ""); if (id != "power" && kv.second.get("v")) knobs.set(id, *kv.second.get("v")); }
  store.set(STORE_KEY, Json::str(knobs.dump()));
  Json all = Json::object();
  for (const auto& kv : library.o) all.set(kv.first, kv.second);
  for (const auto& kv : store.o) all.set(kv.first, kv.second);
  Json init = Json::object(); init.set("store", all);
  return init.dump();
}

// ---------------------------------------------------------------- message thread pump
void FilthProcessor::timerCallback() {
  delete retired.exchange(nullptr);
  const auto now = juce::Time::getMillisecondCounter();
  for (int i = 0; i < filth::N_PARAMS; i++)
    if (gesture[(size_t)i] && now - touched[(size_t)i] > 300) { params[(size_t)i]->endChangeGesture(); gesture[(size_t)i] = false; }
  if (libraryDirty && now - libraryTouched > 1000) saveLibrary();
  drainMoves();
}
// knobs the host moved: remembered (so a saved project has them) and kept for the page while it is open
void FilthProcessor::drainMoves() {
  juce::ScopedLock sl(moveLock);
  std::vector<std::pair<int, double>> got;
  const auto r = moveFifo.read(moveFifo.getNumReady());
  for (int k = 0; k < r.blockSize1; k++) got.push_back(moves[(size_t)(r.startIndex1 + k)]);
  for (int k = 0; k < r.blockSize2; k++) got.push_back(moves[(size_t)(r.startIndex2 + k)]);
  for (auto& mv : got) {
    Json m = Json::object(); m.set("t", Json::str("p")); m.set("id", Json::str(filth::idName(mv.first))); m.set("v", Json::num(mv.second));
    remember(m);
    if (editor.load() != nullptr) pageMoves.push_back(mv);
  }
}
std::vector<std::pair<int, double>> FilthProcessor::takeHostMoves() {
  drainMoves();
  juce::ScopedLock sl(moveLock);
  std::vector<std::pair<int, double>> out; out.swap(pageMoves); return out;
}
bool FilthProcessor::takeLfo(filth::LfoReport& r) { juce::SpinLock::ScopedLockType l(repLock); if (!lfoNew) return false; r = lfo; lfoNew = false; return true; }
bool FilthProcessor::takeSeq(filth::SeqReport& r) { juce::SpinLock::ScopedLockType l(repLock); if (!seqNew) return false; r = seq; seqNew = false; return true; }

// ---------------------------------------------------------------- state
void FilthProcessor::getStateInformation(juce::MemoryBlock& dest) {
  drainMoves();   // knobs the host moved that the pump has not collected yet
  Json st = Json::object();
  { juce::ScopedLock sl(stateLock);
    st.set("filth", Json::num(1)); st.set("version", Json::str(JucePlugin_VersionString));
    Json eng = Json::array(); for (const auto& kv : engineState.o) eng.a.push_back(kv.second);
    st.set("engine", eng); st.set("store", store);
    Json ed = Json::array(); ed.a.push_back(Json::num(editorW)); ed.a.push_back(Json::num(editorH)); st.set("editor", ed); }
  const std::string s = st.dump();
  dest.replaceAll(s.data(), s.size());
}
void FilthProcessor::setStateInformation(const void* data, int size) {
  bool ok = false; Json st = Json::parse(std::string((const char*)data, (size_t)size), &ok);
  if (!ok || st.t != Json::Obj || !st.get("engine")) return;
  { juce::ScopedLock sl(stateLock);
    engineState = Json::object();
    store = st.get("store") && st.get("store")->t == Json::Obj ? *st.get("store") : Json::object();
    if (const Json* ed = st.get("editor")) if (ed->a.size() == 2) { editorW = juce::jlimit(640, 4096, (int)ed->a[0].numv(1280)); editorH = juce::jlimit(400, 2560, (int)ed->a[1].numv(800)); } }
  for (const Json& m : st.get("engine")->a) remember(m);
  // the host's parameters follow; the engine gets the exact values from a fresh build
  { juce::ScopedLock sl(stateLock);
    for (const auto& kv : engineState.o) {
      if (kv.second.strOr("t", "") != "p") continue;
      const int i = paramOf(filth::idOf(kv.second.strOr("id", ""))); if (i < 0) continue;
      auto* p = params[(size_t)i]; const float norm = p->convertTo0to1((float)kv.second.numOr("v", 0));
      echo[(size_t)i] = norm; p->setValueNotifyingHost(norm); echo[(size_t)i] = p->getValue();
    } }
  if (sr > 0) delete fresh.exchange(buildSynth(sr).release());
  ++stateGen;   // an open window reloads the page with the new state
}

// ============================================================================
//  audio thread
// ============================================================================
void FilthProcessor::noteSrc(filth::Synth& s, int n, int src, bool on, double vel) {
  if (n < 0 || n > 127) return;
  auto& h = held[(size_t)n];
  Msg m;
  if (on) { if (h) { h |= (juce::uint8)src; return; } h = (juce::uint8)src; m.t = Msg::ON; m.n = n; m.v = vel; s.msg(m); }
  else { if (!(h & src)) return; h &= (juce::uint8)~src; if (!h) { m.t = Msg::OFF; m.n = n; s.msg(m); } }
}
void FilthProcessor::apply(filth::Synth& s, const Msg& m) {
  if (m.t == Msg::ON) noteSrc(s, m.n, 1, true, m.hasV ? m.v : 1);
  else if (m.t == Msg::OFF) noteSrc(s, m.n, 1, false, 0);
  else if (m.t == Msg::ALL) { held.fill(0); sustained.fill(false); s.msg(m); }
  else s.msg(m);
}
// index.html midiMsg(): every channel; notes, sustain pedal, bend, wheel, CC121, CC120/123, MIDI clock
void FilthProcessor::midi(filth::Synth& s, const juce::MidiMessage& mm) {
  Msg m;
  if (mm.isMidiClock()) { m.t = Msg::CLK; s.msg(m); return; }
  if (mm.isMidiStart()) { m.t = Msg::CSTART; s.msg(m); return; }
  if (mm.isMidiStop()) { m.t = Msg::CSTOP; s.msg(m); return; }
  if (mm.isNoteOn()) { const int n = mm.getNoteNumber(); sustained[(size_t)n] = false; noteSrc(s, n, 2, true, mm.getVelocity() / 127.0); return; }
  if (mm.isNoteOff()) { const int n = mm.getNoteNumber(); if (pedal) sustained[(size_t)n] = true; else noteSrc(s, n, 2, false, 0); return; }
  if (mm.isController()) {
    const int cc = mm.getControllerNumber(), v = mm.getControllerValue();
    if (cc == 64) { pedal = v >= 64; if (!pedal) { for (int n = 0; n < 128; n++) if (sustained[(size_t)n]) noteSrc(s, n, 2, false, 0); sustained.fill(false); } }
    else if (cc == 1) { m.t = Msg::MODW; m.v = v / 127.0; s.msg(m); }
    else if (cc == 121) { m.t = Msg::BEND; m.v = 0; s.msg(m); m.t = Msg::MODW; s.msg(m); }
    else if (cc == 120 || cc == 123) { pedal = false; sustained.fill(false); for (int n = 0; n < 128; n++) if (held[(size_t)n] & 2) noteSrc(s, n, 2, false, 0); }
    return;
  }
  if (mm.isPitchWheel()) { const int b = mm.getPitchWheelValue() - 8192; m.t = Msg::BEND; m.v = b < 0 ? b / 8192.0 : b / 8191.0; s.msg(m); }
}
void FilthProcessor::renderTo(filth::Synth& s, int count) {
  while (count > 0) {
    const int m = juce::jmin(count, Q - pendN);
    s.renderSynth(pendL.data() + pendN, m); pendN += m; count -= m;
    if (pendN == Q) {
      s.renderFx(pendL.data(), pendR.data(), Q);
      for (int i = 0; i < Q; i++) { ringL[(size_t)((ringW + i) & (RING - 1))] = pendL[(size_t)i]; ringR[(size_t)((ringW + i) & (RING - 1))] = pendR[(size_t)i]; }
      ringW = (ringW + Q) & (RING - 1); pendN = 0;
      if (s.lfoReady || s.repReady) {
        juce::SpinLock::ScopedTryLockType l(repLock);
        if (l.isLocked()) {
          if (s.lfoReady) { lfo = s.lrep; lfoNew = true; s.lfoReady = false; }
          if (s.repReady) { seq = s.rep; seqNew = true; s.repReady = false; }
        }
      }
    }
  }
}

void FilthProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiIn) {
  juce::ScopedNoDenormals nd;
  const int total = buffer.getNumSamples();
  if (auto* f = fresh.exchange(nullptr)) {   // a loaded state: a fresh engine, as when the page reloads
    delete retired.exchange(synth.release());
    synth.reset(f); held.fill(0); sustained.fill(false); pedal = false;
  }
  if (!synth) { buffer.clear(); return; }
  auto& s = *synth;
  // the page's messages
  { const auto r = inFifo.read(inFifo.getNumReady());
    for (int k = 0; k < r.blockSize1; k++) apply(s, inMsgs[(size_t)(r.startIndex1 + k)]);
    for (int k = 0; k < r.blockSize2; k++) apply(s, inMsgs[(size_t)(r.startIndex2 + k)]); }
  // the host's automation: a parameter that moved, and not by the page
  for (int i = 0; i < filth::N_PARAMS; i++) {
    const float nv = params[(size_t)i]->getValue();
    if (nv == seen[(size_t)i]) continue;
    seen[(size_t)i] = nv;
    const float e = echo[(size_t)i].load();
    if (e >= 0 && std::abs(nv - e) < 1e-6f) { echo[(size_t)i] = -1; continue; }
    const double v = params[(size_t)i]->convertFrom0to1(nv);
    Msg m; m.t = Msg::P; m.id = engineId[(size_t)i]; m.v = v; s.msg(m);
    const auto w = moveFifo.write(1); if (w.blockSize1 > 0) moves[(size_t)w.startIndex1] = {engineId[(size_t)i], v};
  }
  // host transport in place of MIDI clock: a pulse every 1/24 beat while it plays
  bool playing = false; double ppq0 = 0, bpm = 120;
  if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) {
    playing = pos->getIsPlaying();
    if (auto p = pos->getPpqPosition()) ppq0 = *p; else playing = false;
    if (auto b = pos->getBpm()) bpm = *b; else playing = false;
  }
  if (bpm <= 0) playing = false;
  if (playing && (!wasPlaying || std::abs(ppq0 - ppqEnd) > 0.1)) s.hostStart(ppq0);
  if (!playing && wasPlaying) s.stop();
  double k = std::floor(ppq0 * 24) + 1;
  const double spb = 60.0 / bpm * sr;   // samples per beat
  int pos = 0;
  auto until = [&](int t) { if (t > pos) { renderTo(s, t - pos); pos = t; } };
  auto pulsesTo = [&](int t) { while (playing) { const int at = (int)std::ceil((k / 24 - ppq0) * spb); if (at > t || at >= total) break; until(juce::jmax(at, 0)); s.hostPulse(bpm); k++; } };
  for (const auto meta : midiIn) {
    const int t = juce::jlimit(0, juce::jmax(0, total - 1), meta.samplePosition);
    pulsesTo(t); until(t); midi(s, meta.getMessage());
  }
  pulsesTo(total - 1); until(total);
  ppqEnd = ppq0 + total / spb; wasPlaying = playing;
  // out, one quantum behind
  auto* L = buffer.getWritePointer(0); auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
  for (int i = 0; i < total; i++) {
    const size_t j = (size_t)((ringR0 + i) & (RING - 1));
    if (R) { L[i] = ringL[j]; R[i] = ringR[j]; } else L[i] = 0.5f * (ringL[j] + ringR[j]);
  }
  ringR0 = (ringR0 + total) & (RING - 1);
  for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, total);
}

juce::AudioProcessorEditor* FilthProcessor::createEditor() { return new FilthEditor(*this); }

// ============================================================================
//  editor: the panel, drawn natively (Panel.cpp) and worked by the page's own logic, ported (App.cpp)
// ============================================================================
namespace {
std::string bin(const char* data, int size) { return std::string(data, (size_t)size); }
juce::Typeface::Ptr face(const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, (size_t)size); }
}
FilthEditor::FilthEditor(FilthProcessor& p) : AudioProcessorEditor(p), proc(p) {
  bool ok = false;
  layout = filth::Layout::parse(Json::parse(bin(BinaryData::layout_json, BinaryData::layout_jsonSize), &ok));
  aspect = layout.UW / (layout.UH + layout.LH);
  tDisplay = face(BinaryData::ArchivoBlack_ttf, BinaryData::ArchivoBlack_ttfSize);
  tMono = face(BinaryData::GeistMono600_ttf, BinaryData::GeistMono600_ttfSize);
  filth::setNameWords(bin(BinaryData::names_js, BinaryData::names_jsSize));
  open();
  // not resizable by the host's window edges, only by the corner grip, and always the panel's shape
  setResizable(false, false);
  const auto s = sizeFor(proc.editorW, proc.editorH);   // (resized() records the size)
  setSize(s.x, s.y);
  proc.editor = this;
  startTimerHz(60);
}
FilthEditor::~FilthEditor() { stopTimer(); proc.editor = nullptr; panel.reset(); app.reset(); }
// the app as the page started it: this instance's settings and the shared library, every control
// told to the engine (as the page's engineInit), MODULATE on the knob it showed last
void FilthEditor::open() {
  if (panel) removeChildComponent(panel.get());
  panel.reset(); app.reset();
  gen = proc.stateGen.load();
  bool ok = false;
  const Json init = Json::parse(proc.initStoreJson(), &ok);
  const Json spec = Json::parse(bin(BinaryData::controls_json, BinaryData::controls_jsonSize), &ok);
  const Json lay = Json::parse(bin(BinaryData::layout_json, BinaryData::layout_jsonSize), &ok);
  const Json* store = init.get("store");
  app = std::make_unique<filth::App>(*this, spec, *lay.get("lower")->get("knobList"), store ? *store : Json::object(), bin(BinaryData::factory_json, BinaryData::factory_jsonSize));
  app->version = JucePlugin_VersionString;
  app->engineInit();
  proc.takeHostMoves();
  panel = std::make_unique<filth::Panel>(*app, layout, tDisplay, tMono);
  panel->version = JucePlugin_VersionString;
  panel->onGripStart = [this](juce::Point<int> s) { dragW0 = s.x; dragH0 = s.y; };
  panel->onGrip = [this](double fx, double fy) { const auto s = sizeFor(dragW0 * fx, dragH0 * fy); if (s.x != getWidth() || s.y != getHeight()) setSize(s.x, s.y); };
  addAndMakeVisible(*panel);
  panel->setBounds(getLocalBounds());
}
void FilthEditor::send(const Json& m) { proc.pageMessage(text(m.dump())); }
void FilthEditor::storeSet(const std::string& k, const std::string* v) {
  Json j = Json::object(); j.set("k", Json::str(k)); j.set("v", v ? Json::str(*v) : Json()); proc.pageStore(text(j.dump()));
}
// the size nearest (w, h) with the panel's proportions: the point on the panel's diagonal closest to
// it, kept between 800 px wide and the screen the window is on
juce::Point<int> FilthEditor::sizeFor(double w, double h) const {
  double t = (w * aspect + h) / (aspect * aspect + 1), maxW = 4096;
  if (isShowing())
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
      maxW = juce::jmin(maxW, (double)d->userBounds.getWidth(), d->userBounds.getHeight() * aspect);
  const double W = juce::jlimit(juce::jmin(800.0, maxW), maxW, aspect * t);
  return { juce::roundToInt(W), juce::roundToInt(W / aspect) };
}
void FilthEditor::resized() { if (panel) panel->setBounds(getLocalBounds()); proc.editorW = getWidth(); proc.editorH = getHeight(); }
void FilthEditor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff0b0b0b)); }

void FilthEditor::timerCallback() {
  if (gen != proc.stateGen.load()) { open(); return; }   // a project or preset was loaded by the host: start again from it
  filth::LfoReport l;
  if (proc.takeLfo(l)) panel->lfoReport(l.clip, l.vco);
  filth::SeqReport r;
  if (proc.takeSeq(r)) {
    filth::App::Pos p; p.has = true; p.pos = r.pos; p.ext = r.ext;
    for (int i = 0; i < filth::ID_COUNT; i++) if (r.hasPh[i]) p.ph[filth::idName(i)] = r.ph[i];
    if (r.hasV) for (int i = 0; i < filth::ID_COUNT; i++) if (r.hasVal[i]) p.v[filth::idName(i)] = r.val[i];
    app->onSeqPos(p);
  }
  // knobs the DAW moved: the panel's control follows (as the page did, it sends the same value back,
  // which the plugin ignores when it is equal)
  for (auto& x : proc.takeHostMoves()) if (auto* c = app->ctl(filth::idName(x.first))) if (c->v != x.second) app->set(*c, x.second);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FilthProcessor(); }
