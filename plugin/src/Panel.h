// FILTH's panel, drawn natively (no web view): the site's 3D panel seen face on, laid out from
// src/layout.json (measured from the site by tools/layout.js) and worked through App (the page's
// own logic, ported).  OPTIONS and PRESETS are windows drawn over it, as on the site.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include "App.h"

namespace filth {

struct Box { float x = 0, y = 0, w = 0, h = 0; juce::Rectangle<float> r() const { return { x, y, w, h }; } bool has(juce::Point<float> p) const { return r().contains(p); } };

struct Layout {
  float UW = 1964, UH = 459, LH = 371;
  struct Name { Box b; std::string t; float fs; };
  struct Label { Box b; std::vector<std::string> lines; float fs, cell; };
  struct Word { Box b; std::string t; float fs; };
  struct Ctl { std::string id, kind; float cx = 0, cy = 0; bool hasLab = false; Label lab; std::vector<std::string> optT, optI; float span = 0;
               bool inv = false; std::vector<Word> words; Box slot; float hitW = 0; };
  struct Key { Box b; std::string t, ctl; float fs; int bit; };
  struct Text { Box b; std::string kind, cls, t, lane; float fs, bfs = 0; bool dim = false, left = false; };
  struct Button { Box b; std::string t, act, lane; float fs; bool sym = false, dim = false; };
  struct MKnob { Box b; std::string m; bool dim; };
  struct Range { Box b; std::string cls, lane; bool vert; float min, max; };
  std::vector<Box> boxes; std::vector<Name> names;
  std::vector<Ctl> ctls; std::vector<Key> keys;
  Word ledLab; Box led, resp, ttl;
  std::vector<Text> texts; std::vector<Button> buttons; std::vector<MKnob> mknobs; std::vector<Range> ranges;
  Box select; float selectFs = 16; Box grid; std::vector<Box> bars;
  static Layout parse(const Json& j);   // the lower panel's boxes are moved down by UH: one panel
};

class Panel : public juce::Component, private juce::Timer {
public:
  Panel(App& app, const Layout& L, juce::Typeface::Ptr display, juce::Typeface::Ptr mono);
  ~Panel() override;
  void paint(juce::Graphics&) override;
  void resized() override { face = {}; }
  void mouseDown(const juce::MouseEvent&) override;
  void mouseDrag(const juce::MouseEvent&) override;
  void mouseUp(const juce::MouseEvent&) override;
  void mouseDoubleClick(const juce::MouseEvent&) override;
  void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
  void mouseMove(const juce::MouseEvent&) override;
  bool keyPressed(const juce::KeyPress&) override;
  bool keyStateChanged(bool isKeyDown) override;
  void focusLost(FocusChangeType) override { app.allKeysOff("kb"); kbHeld.clear(); }

  // the engine's reports
  void lfoReport(double clip, const double vco[6]) { clipIn = std::max(clipIn, clip); fc = vco[4]; res = vco[5]; }
  std::function<void(juce::Point<int>)> onGripStart;          // the corner grip (window size, as on the site's plugin page)
  std::function<void(double, double)> onGrip;               // the size it is dragged to, as a fraction of the start
  std::string version;

private:
  void timerCallback() override;
  struct Look; std::unique_ptr<Look> look;
  App& app; const Layout& L;
  juce::Typeface::Ptr tDisplay, tMono;
  juce::Font display(float px, float ls = 0) const;
  juce::Font mono(float px, float ls = 0) const;
  float scale() const { return (float)getWidth() / L.UW; }
  juce::Point<float> toPanel(juce::Point<float> p) const { return p / scale(); }
  juce::Colour faceCol() const;
  juce::Colour inkCol() const;

  // drawing
  juce::Image face; unsigned faceSig = 0;
  unsigned faceSignature();
  void paintFace(juce::Graphics& g);
  void paintLive(juce::Graphics& g);
  void knob(juce::Graphics& g, float cx, float cy, float k, double angle, bool sel, float alpha);
  void plate(juce::Graphics& g, Box b, bool down);
  void led(juce::Graphics& g, float x, float y, float r, float glow, bool hole);
  void text(juce::Graphics& g, const juce::String& s, juce::Font f, juce::Colour c, float x, float y, juce::Justification j, float w = 0);
  void tri(juce::Graphics& g, Box b, int dir, juce::Colour c);   // ◀ ▶ ▾
  void star(juce::Graphics& g, float cx, float cy, float r, bool filled, juce::Colour c);
  void paintOptions(juce::Graphics& g);
  void paintPresets(juce::Graphics& g);
  void paintGrip(juce::Graphics& g);

  // what the pointer holds
  struct Grab {
    enum Kind { NONE, KNOB, SEL, SW, KEY, TITLE, BUTTON, SELECT, MKNOB, RANGE, GRID, GRIP, WIN } kind = NONE;
    std::string id; int index = -1; float y0 = 0; double v0 = 0; bool moved = false; int i0 = 0; double sv0 = 0; bool painted = false;
  } grab;
  juce::Point<float> downAt;
  int hoverBtn = -1;
  std::string delSure; juce::uint32 delT = 0;   // DELETE asks twice
  double clipIn = 0, clipLed = 0, fc = 0, res = -1; int respSig = 0;
  std::array<double, 16> glow{}; juce::uint32 glowT = 0;
  unsigned seenRev = 0;
  std::map<int, int> kbHeld;   // key code -> note

  // the windows
  enum Win { NONE_W, OPTIONS, PRESETS } win = NONE_W;
  juce::Rectangle<float> winRect;   // in window pixels
  float winK = 1;                   // window design units -> window pixels
  juce::Point<float> toWin(juce::Point<float> p) const { return (p - winRect.getPosition()) / winK; }
  struct Hit { juce::Rectangle<float> r; std::function<void(float)> fn; bool slider = false; };   // fn(u): u is the slider's 0..1
  std::vector<Hit> hits;
  int winGrab = -1;
  std::string msg; float listScroll = 0, listH = 0, listRow = 32; juce::Rectangle<float> listBox;
  std::unique_ptr<juce::FileChooser> chooser;
  void openWin(Win w);
  void exportPresets(bool favsOnly);
  void importPresets();
  void scrollToCur();
};

}  // namespace filth
