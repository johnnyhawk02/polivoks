// Draws the native panel into a PNG, without a plugin host: for checking the panel's look against
// the site's (tools/layout.js measures the site; this draws what the plugin draws from it).
//   filth-shot out.png [width] [panel|options|presets|busy]
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include <iostream>
#include "../src/App.h"
#include "../src/Panel.h"

using namespace filth;
struct Host : AppHost { void send(const Json&) override {} void storeSet(const std::string&, const std::string*) override {} };
static std::string bin(const char* d, int n) { return std::string(d, (size_t)n); }

int main(int argc, char** argv) {
  juce::ScopedJuceInitialiser_GUI gui;
  const juce::String out = argc > 1 ? argv[1] : "panel.png";
  const int W = argc > 2 ? juce::String(argv[2]).getIntValue() : 1473;
  const juce::String mode = argc > 3 ? argv[3] : "panel";
  bool ok = false;
  const Json lay = Json::parse(bin(BinaryData::layout_json, BinaryData::layout_jsonSize), &ok);
  const Layout L = Layout::parse(lay);
  setNameWords(bin(BinaryData::names_js, BinaryData::names_jsSize));
  Host h;
  App app(h, Json::parse(bin(BinaryData::controls_json, BinaryData::controls_jsonSize), &ok), *lay.get("lower")->get("knobList"), Json::object(),
          bin(BinaryData::factory_json, BinaryData::factory_jsonSize));
  app.version = "test";
  auto tD = juce::Typeface::createSystemTypefaceFor(BinaryData::ArchivoBlack_ttf, (size_t)BinaryData::ArchivoBlack_ttfSize);
  auto tM = juce::Typeface::createSystemTypefaceFor(BinaryData::GeistMono600_ttf, (size_t)BinaryData::GeistMono600_ttfSize);
  Panel p(app, L, tD, tM); p.version = "test";
  p.setSize(W, juce::roundToInt(W * (L.UH + L.LH) / L.UW));
  if (mode == "busy") {   // a preset with sequences running, a step lit, the CLIP LED on
    app.loadPre(5); app.dice("groove");
    App::Pos pos; pos.has = true; pos.pos = 3; for (auto& kv : app.seqs) if (kv.second.act()) pos.v[kv.first] = app.val(kv.first) + 0.2;
    app.onSeqPos(pos); const double vco[6] = { 0, 0, 0, 0, 1200, 0.6 }; p.lfoReport(1, vco);
    app.selSeq(app.seqs.begin()->first);
  }
  if (mode == "options" || mode == "presets") {
    p.setVisible(true);
  }
  juce::Image img = p.createComponentSnapshot(p.getLocalBounds(), true, 1.0f);
  if (mode == "options" || mode == "presets") {
    // open the window the way a click would: on FILTH, or on BROWSE
    const float k = (float)W / L.UW;
    juce::Point<float> at = mode == "options" ? juce::Point<float>(L.ttl.x + L.ttl.w / 2, L.ttl.y + L.ttl.h / 2) * k : juce::Point<float>();
    if (mode == "presets") for (auto& b : L.buttons) if (b.act == "pre-list") at = juce::Point<float>(b.b.x + b.b.w / 2, b.b.y + b.b.h / 2) * k;
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    const auto t = juce::Time::getCurrentTime();
    juce::MouseEvent e(src, at, {}, juce::MouseInputSource::defaultPressure, 0, 0, 0, 0, &p, &p, t, at, t, 1, false);
    p.mouseDown(e); p.mouseUp(e);
    img = p.createComponentSnapshot(p.getLocalBounds(), true, 1.0f);   // paints the window (its hits)
    img = p.createComponentSnapshot(p.getLocalBounds(), true, 1.0f);
  }
  if (mode == "busy") {   // how long one frame takes to draw
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 50; i++) { app.touch(); img = p.createComponentSnapshot(p.getLocalBounds(), true, 1.0f); }
    std::cout << "whole panel: " << (juce::Time::getMillisecondCounterHiRes() - t0) / 50 << " ms\n";
    // while it plays: the step bars and a few knobs a sequence moves
    const float k = (float)W / L.UW; const auto t1 = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 50; i++) {
      p.createComponentSnapshot((L.grid.r() * k).getSmallestIntegerContainer(), true, 1.0f);
      for (int n = 0; n < 3; n++) { const auto& c = L.ctls[(size_t)(n * 7)]; p.createComponentSnapshot((juce::Rectangle<float>(c.cx - 50, c.cy - 50, 100, 100) * k).getSmallestIntegerContainer(), true, 1.0f); }
    }
    std::cout << "a playing frame: " << (juce::Time::getMillisecondCounterHiRes() - t1) / 50 << " ms\n";
  }
  juce::File f(juce::File::getCurrentWorkingDirectory().getChildFile(out));
  f.deleteFile(); juce::FileOutputStream os(f); juce::PNGImageFormat().writeImageToStream(img, os);
  std::cout << "wrote " << f.getFullPathName() << " " << img.getWidth() << "x" << img.getHeight() << "\n";
  return 0;
}
