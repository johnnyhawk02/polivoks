// FILTH's native panel (see Panel.h).  Every position comes from layout.json; every look is the
// site's 3D view (view3d.js) seen face on: the painted face (rules, lettering, scales), black knobs
// with a metal rim and a white pointer, raised black keys, LEDs sunk in holes, faders, step bars.
#include "Panel.h"
#include <cmath>

namespace filth {

namespace {
const juce::Colour INK(0xff0b0b0b), PAPER(0xffffffff), LED_OFF(0xff3a0008), LED_ON(0xffff3020);
const float KR = 22;
const double PI = 3.14159265358979323846;
double ang(double u) { return (-135 + 270 * u) * PI / 180; }
juce::String S(const std::string& s) { return juce::String::fromUTF8(s.c_str(), (int)s.size()); }
float num(const Json& j, const char* k, float d = 0) { return (float)j.numOr(k, d); }
Box box(const Json& j, float dy = 0) { return { num(j, "x"), num(j, "y") + dy, num(j, "w"), num(j, "h") }; }
const char* const IC_TRI = "2,10 8,2 14,10", *const IC_SAW = "2,10 12,2 12,10", *const IC_SQ = "2,10 2,3 8,3 8,10 14,10",
  *const IC_SH = "1,8 4,8 4,3 7,3 7,10 10,10 10,5 14,5", *const IC_NZ = "1,6 2.5,3 4,9 5.5,2 7,8 8.5,4 10,10 11.5,3 13,7";
const char* icon(const std::string& i) { return i == "tri" ? IC_TRI : i == "saw" ? IC_SAW : i == "sq" ? IC_SQ : i == "sh" ? IC_SH : IC_NZ; }
juce::String upper(const std::string& s) { return S(s).toUpperCase(); }
}

// ---------------------------------------------------------------- layout.json
Layout Layout::parse(const Json& j) {
  Layout L;
  L.UW = num(j, "UW", 1964); L.UH = num(j, "UH", 459); L.LH = num(j, "LH", 371);
  const Json& up = *j.get("upper"); const Json& lo = *j.get("lower");
  const float D = L.UH;
  for (const Json& b : up.get("boxes")->a) L.boxes.push_back(box(b));
  for (const Json& b : lo.get("boxes")->a) L.boxes.push_back(box(b, D));
  for (const Json& h : up.get("names")->a) L.names.push_back({ box(h), h.strOr("t", ""), num(h, "fs", 14) });
  for (const Json& h : lo.get("names")->a) L.names.push_back({ box(h, D), h.strOr("t", ""), num(h, "fs", 14) });
  for (const Json& c : up.get("ctls")->a) {
    Ctl x; x.id = c.strOr("id", ""); x.kind = c.strOr("kind", ""); x.cx = num(c, "cx"); x.cy = num(c, "cy");
    if (const Json* l = c.get("lab")) { x.hasLab = true; x.lab.b = box(*l); x.lab.fs = num(*l, "fs", 15); x.lab.cell = num(*l, "cell", 88); for (const Json& s : l->get("lines")->a) x.lab.lines.push_back(s.s); }
    if (const Json* o = c.get("opts")) for (const Json& op : o->a) { x.optT.push_back(op.strOr("t", "")); x.optI.push_back(op.strOr("i", "")); }
    x.span = num(c, "span");
    if (x.kind == "sw") {
      x.inv = c.flag("inv"); x.slot = box(*c.get("slot")); x.hitW = num(c, "hitW", 82);
      for (const Json& w : c.get("words")->a) x.words.push_back({ box(w), w.strOr("t", ""), num(w, "fs", 13) });
    }
    L.ctls.push_back(x);
  }
  for (const Json& k : up.get("keys")->a) {
    Key x; x.b = box(k); x.t = k.strOr("t", ""); x.fs = num(k, "fs", 14); const std::string lab = k.strOr("label", "");
    if (lab == "Chorus I") { x.ctl = "chorus"; x.bit = 1; } else if (lab == "Chorus II") { x.ctl = "chorus"; x.bit = 2; }
    else if (lab == "SYNC") { x.ctl = "eSync"; x.bit = 1; } else if (lab == "FREEZE") { x.ctl = "rFreeze"; x.bit = 1; } else continue;
    L.keys.push_back(x);
  }
  if (const Json* l = up.get("led")) { L.ledLab = { box(*l->get("lab")), l->get("lab")->strOr("t", "CLIP"), num(*l->get("lab"), "fs", 15) }; L.led = box(*l->get("led")); }
  if (const Json* r = up.get("resp")) L.resp = box(*r);
  L.ttl = box(*up.get("ttl"));
  for (const Json& t : lo.get("texts")->a) {
    Text x; x.b = box(t, D); x.kind = t.strOr("kind", ""); x.cls = t.strOr("cls", ""); x.t = t.strOr("t", ""); x.lane = t.strOr("lane", "");
    x.fs = num(t, "fs", 14); x.bfs = num(t, "bfs", 12); x.dim = t.flag("dim"); x.left = t.flag("left"); L.texts.push_back(x);
  }
  for (const Json& b : lo.get("buttons")->a) { Button x; x.b = box(b, D); x.t = b.strOr("t", ""); x.act = b.strOr("act", ""); x.lane = b.strOr("lane", ""); x.fs = num(b, "fs", 14); x.sym = b.flag("sym"); x.dim = b.flag("dim"); L.buttons.push_back(x); }
  for (const Json& m : lo.get("mknobs")->a) L.mknobs.push_back({ box(m, D), m.strOr("m", ""), m.flag("dim") });
  for (const Json& r : lo.get("ranges")->a) L.ranges.push_back({ box(r, D), r.strOr("cls", ""), r.strOr("lane", ""), r.flag("vert"), num(r, "min", -100), num(r, "max", 100) });
  if (!lo.get("selects")->a.empty()) { L.select = box(lo.get("selects")->a[0], D); L.selectFs = num(lo.get("selects")->a[0], "fs", 16); }
  L.grid = box(*lo.get("grid"), D);
  for (const Json& b : lo.get("grid")->get("bars")->a) L.bars.push_back(box(b, D));
  return L;
}

// ---------------------------------------------------------------- set up
// the knob list's menu: black, white lettering, the panel's mono type
struct Panel::Look : juce::LookAndFeel_V4 {
  juce::Typeface::Ptr mono;
  explicit Look(juce::Typeface::Ptr m) : mono(m) {
    setColour(juce::PopupMenu::backgroundColourId, INK); setColour(juce::PopupMenu::textColourId, PAPER);
    setColour(juce::PopupMenu::headerTextColourId, PAPER.withAlpha(0.55f));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, PAPER); setColour(juce::PopupMenu::highlightedTextColourId, INK);
  }
  juce::Font getPopupMenuFont() override { return juce::Font(juce::FontOptions(mono).withPointHeight(14)); }
};
Panel::Panel(App& a, const Layout& l, juce::Typeface::Ptr d, juce::Typeface::Ptr m) : app(a), L(l), tDisplay(d), tMono(m) {
  setOpaque(true); setWantsKeyboardFocus(true);
  look = std::make_unique<Look>(m); setLookAndFeel(look.get());
  startTimerHz(60);
}
Panel::~Panel() { stopTimer(); setLookAndFeel(nullptr); }
juce::Font Panel::display(float px, float ls) const { return juce::Font(juce::FontOptions(tDisplay).withPointHeight(px).withKerningFactor(ls / px)); }
juce::Font Panel::mono(float px, float ls) const { return juce::Font(juce::FontOptions(tMono).withPointHeight(px).withKerningFactor(ls / px)); }
juce::Colour Panel::faceCol() const {
  // the PANEL COLOUR as the site's white lamps show it: washed toward white, the more so the lighter it is
  const float lit = (float)app.look.lit;
  return juce::Colour::fromHSL((float)app.look.hue, (float)app.look.sat, lit, 1.f).interpolatedWith(PAPER, 0.82f * lit);
}
juce::Colour Panel::inkCol() const { return app.look.lit < 0.22 ? PAPER : INK; }   // white lettering on a dark panel

void Panel::timerCallback() {
  // the CLIP LED: quick to light, fades over about a fifth of a second
  const double was = clipLed; clipLed = std::max(clipIn, clipLed * 0.86); clipIn = 0;
  // step lamps die away with a 0.11 s time constant
  const auto now = juce::Time::getMillisecondCounter(); const double k = glowT ? std::exp(-(double)(now - glowT) / 110) : 1; glowT = now;
  bool lit = false; const SeqS* s = app.edC.empty() ? nullptr : &app.seqOf(app.edC); const int st = s ? app.stepOf(app.edC) : -1;
  for (int i = 0; i < 16; i++) { const double gl = glow[(size_t)i]; glow[(size_t)i] = (i == st && s && s->on) ? 1 : gl * k; if (glow[(size_t)i] < 0.01) glow[(size_t)i] = 0; if (glow[(size_t)i] != gl) lit = true; }
  if (delT && now - delT > 2500) { delT = 0; app.touch(); }
  if (app.rev != seenRev) { seenRev = app.rev; app.dirtyKnobs.clear(); app.stepDirty = false; repaint(); return; }
  // while it plays only what moves is drawn again: the knobs a sequence moves, the step bars, the lamps, the curve
  const float k2 = scale();
  auto area = [&](juce::Rectangle<float> r) { repaint((r * k2).getSmallestIntegerContainer().expanded(2)); };
  for (const auto& id : app.dirtyKnobs) {
    for (const auto& c : L.ctls) if (c.id == id) area({ c.cx - KR - 28, c.cy - KR - 28, 2 * KR + 56, 2 * KR + 56 });
    if (id == "cutoff" || id == "res") area(L.resp.r());
  }
  app.dirtyKnobs.clear();
  if (lit || app.stepDirty) area(L.grid.r()); app.stepDirty = false;
  if (clipLed > 0.004 || was > 0.004) area(L.led.r().expanded(L.led.w));
  if (L.resp.w > 0 && fc > 0) { const int sig = (int)std::round(std::log(fc) * 60) * 1000 + (int)std::round(res * 100); if (sig != respSig) { respSig = sig; area(L.resp.r()); } }
}

// ---------------------------------------------------------------- drawing helpers
void Panel::text(juce::Graphics& g, const juce::String& s, juce::Font f, juce::Colour c, float x, float y, juce::Justification j, float w) {
  g.setColour(c); g.setFont(f);
  const float h = f.getHeight() * 2 + 4;
  juce::Rectangle<float> r;
  if (j == juce::Justification::centred) r = { x - 2000, y - h / 2, 4000, h };
  else if (j == juce::Justification::centredLeft) r = { x, y - h / 2, w > 0 ? w : 4000, h };
  else r = { x - 4000, y - h / 2, 4000, h };
  g.drawText(s, r, j, false);
}
void Panel::tri(juce::Graphics& g, Box b, int dir, juce::Colour c) {
  const float cx = b.x + b.w / 2, cy = b.y + b.h / 2, r = std::min(b.w, b.h) * 0.22f;
  juce::Path p;
  if (dir < 0) p.addTriangle(cx - r * 0.8f, cy, cx + r * 0.6f, cy - r, cx + r * 0.6f, cy + r);
  else if (dir > 0) p.addTriangle(cx + r * 0.8f, cy, cx - r * 0.6f, cy - r, cx - r * 0.6f, cy + r);
  else p.addTriangle(cx - r, cy - r * 0.5f, cx + r, cy - r * 0.5f, cx, cy + r * 0.6f);
  g.setColour(c); g.fillPath(p);
}
void Panel::star(juce::Graphics& g, float cx, float cy, float r, bool filled, juce::Colour c) {
  juce::Path p; p.addStar({ cx, cy }, 5, r * 0.42f, r, 0);
  g.setColour(c); if (filled) g.fillPath(p); else g.strokePath(p, juce::PathStrokeType(1.4f));
}
// a raised black key: soft shadow under it, a satin bevel round its top edge
void Panel::plate(juce::Graphics& g, Box b, bool down) {
  const auto r = b.r();
  if (!down) for (int i = 3; i >= 1; i--) { g.setColour(juce::Colours::black.withAlpha(0.07f)); g.fillRoundedRectangle(r.translated(0.5f, 2.5f).expanded((float)i), 2 + (float)i); }
  g.setColour(down ? juce::Colour(0xff050505) : INK); g.fillRect(r);
  if (!down) {
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x40ffffff), r.getX(), r.getY(), juce::Colour(0x00ffffff), r.getX(), r.getY() + 4, false));
    g.fillRect(r.withHeight(4));
    g.setColour(juce::Colour(0x30ffffff)); g.drawRect(r, 1.0f);
  }
}
void Panel::led(juce::Graphics& g, float x, float y, float r, float glowV, bool hole) {
  if (hole) { g.setColour(juce::Colour(0xff050505)); g.fillEllipse(x - r - 2.4f, y - r - 2.4f, 2 * (r + 2.4f), 2 * (r + 2.4f)); }
  if (glowV > 0.001f) {
    juce::ColourGradient cg(juce::Colour(255, 40, 20).withAlpha(0.18f * glowV), x, y, juce::Colour(255, 20, 0).withAlpha(0.f), x + r * 2.2f, y, true);
    g.setGradientFill(cg); g.fillEllipse(x - r * 2.2f, y - r * 2.2f, r * 4.4f, r * 4.4f);
  }
  g.setColour(LED_OFF.interpolatedWith(LED_ON, juce::jlimit(0.f, 1.f, glowV))); g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
}
// a knob seen from the front: soft shadow, black skirt, metal rim, matt top, white pointer (or a
// selector's white bar with a black line in it)
void Panel::knob(juce::Graphics& g, float cx, float cy, float k, double a, bool sel, float alpha) {
  const float R = KR * k;
  { juce::ColourGradient sh(juce::Colours::black.withAlpha(0.38f * alpha), cx + 1.5f * k, cy + 4 * k, juce::Colours::black.withAlpha(0.f), cx + 1.5f * k + R + 11 * k, cy + 4 * k, true);
    g.setGradientFill(sh); g.fillEllipse(cx + 1.5f * k - R - 11 * k, cy + 4 * k - R - 11 * k, 2 * (R + 11 * k), 2 * (R + 11 * k)); }
  const float Rs = R + 2.5f * k;
  g.setColour(juce::Colour(0xff060606).withMultipliedAlpha(alpha)); g.fillEllipse(cx - Rs, cy - Rs, 2 * Rs, 2 * Rs);
  // the metal rim: light from the upper left
  const float Rr = R - 0.6f * k, rw = 3.4f * k;
  juce::ColourGradient rim(juce::Colour(0xffd8d8d8).withMultipliedAlpha(alpha), cx - Rr, cy - Rr, juce::Colour(0xff3c3c3c).withMultipliedAlpha(alpha), cx + Rr, cy + Rr, false);
  rim.addColour(0.5, juce::Colour(0xff8a8a8a).withMultipliedAlpha(alpha));
  g.setGradientFill(rim); g.drawEllipse(cx - Rr + rw / 2, cy - Rr + rw / 2, 2 * Rr - rw, 2 * Rr - rw, rw);
  const float Rt = R - 3.6f * k;
  g.setColour(juce::Colour(0xff0a0a0a).withMultipliedAlpha(alpha)); g.fillEllipse(cx - Rt, cy - Rt, 2 * Rt, 2 * Rt);
  const float sn = (float)std::sin(a), cs = (float)std::cos(a);
  auto at = [&](float rad, float side) { return juce::Point<float>(cx + sn * rad + cs * side, cy - cs * rad + sn * side); };
  auto bar = [&](float r0, float r1, float w, juce::Colour c) {
    juce::Path p; p.startNewSubPath(at(r0, -w / 2)); p.lineTo(at(r1, -w / 2)); p.lineTo(at(r1, w / 2)); p.lineTo(at(r0, w / 2)); p.closeSubPath();
    g.setColour(c.withMultipliedAlpha(alpha)); g.fillPath(p);
  };
  if (!sel) bar(3 * k, (KR - 1) * k, 3 * k, PAPER);
  else { bar(0, (KR + 2) * k, 6 * k, PAPER); bar(2 * k, (KR - 4) * k, 2 * k, INK); }
}

// ---------------------------------------------------------------- the painted face
unsigned Panel::faceSignature() {
  unsigned h = 2166136261u; auto mix = [&](unsigned v) { h = (h ^ v) * 16777619u; };
  for (const auto& c : L.ctls) if (c.kind == "sw") mix((unsigned)app.val(c.id) + 7);
  mix(app.pwInactive(1) ? 3 : 5); mix(app.pwInactive(2) ? 11 : 13);
  mix((unsigned)(app.look.hue * 3600)); mix((unsigned)(app.look.sat * 1000)); mix((unsigned)(app.look.lit * 1000));
  mix((unsigned)getWidth()); mix((unsigned)getHeight());
  return h;
}
void Panel::paintFace(juce::Graphics& g) {
  const juce::Colour ink = inkCol();
  g.fillAll(faceCol());
  for (const Box& b : L.boxes) { g.setColour(ink); g.drawRect(juce::Rectangle<float>(b.x + 1, b.y + 1, b.w - 2, b.h - 2), 2.f); }
  for (const auto& c : L.ctls) {
    const bool dim = (c.id == "o1pw" && app.pwInactive(1)) || (c.id == "o2pw" && app.pwInactive(2));
    const float al = dim ? 0.35f : 1.f;
    if (c.hasLab) {
      const auto& l = c.lab; const float lh = l.fs + 2; juce::Font f = mono(l.fs, .5f);
      std::vector<juce::String> lines;
      for (auto& ln : l.lines) {   // wrap at spaces where a line is wider than the cell
        juce::StringArray ws; ws.addTokens(S(ln), " ", ""); juce::String cur;
        for (auto& w : ws) { const juce::String t = cur.isEmpty() ? w : cur + " " + w; if (cur.isNotEmpty() && juce::GlyphArrangement::getStringWidth(f, t) > l.cell) { lines.push_back(cur); cur = w; } else cur = t; }
        if (cur.isNotEmpty()) lines.push_back(cur);
      }
      for (size_t i = 0; i < lines.size(); i++) text(g, lines[i], f, ink.withAlpha(al), l.b.x + l.b.w / 2, l.b.y + lh / 2 + lh * (float)i, juce::Justification::centred);
    }
    if (c.kind == "knob") {
      Ctl* a = app.ctl(c.id); const int n = a && a->bip() ? 5 : 7;
      g.setColour(ink.withAlpha(al));
      for (int i = 0; i < n; i++) { const double t = ang((double)i / (n - 1)); g.drawLine((float)(c.cx + std::sin(t) * (KR + 8.5)), (float)(c.cy - std::cos(t) * (KR + 8.5)), (float)(c.cx + std::sin(t) * (KR + 11)), (float)(c.cy - std::cos(t) * (KR + 11)), 1.1f); }
    } else if (c.kind == "sel") {
      const int n = (int)c.optT.size(); const double span = c.span > 0 ? c.span : (n == 5 ? 140 : 130);
      const juce::Font f = mono(12);
      for (int i = 0; i < n; i++) {
        const double t = (-span / 2 + span * i / (n - 1)) * PI / 180;
        const float out = !c.optT[(size_t)i].empty() && c.span >= 130 ? (float)std::abs(std::sin(t)) * (juce::GlyphArrangement::getStringWidth(f, S(c.optT[(size_t)i])) / 2 + 2) : 0;
        const float px = (float)(c.cx + std::sin(t) * (KR + 11 + out)), py = (float)(c.cy - std::cos(t) * (KR + 12));
        if (!c.optT[(size_t)i].empty()) text(g, S(c.optT[(size_t)i]), f, ink, px, py, juce::Justification::centred);
        else {
          juce::Path p; juce::StringArray pts; pts.addTokens(icon(c.optI[(size_t)i]), " ", "");
          for (int k = 0; k < pts.size(); k++) { const float u = pts[k].upToFirstOccurrenceOf(",", false, false).getFloatValue(), v = pts[k].fromFirstOccurrenceOf(",", false, false).getFloatValue();
            if (k) p.lineTo(px - 8 + u, py - 6 + v); else p.startNewSubPath(px - 8 + u, py - 6 + v); }
          g.setColour(ink); g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::mitered));
        }
      }
    } else if (c.kind == "sw") {
      Ctl* a = app.ctl(c.id); const bool down = a && (c.inv ? a->v == 0 : a->v != 0);
      for (size_t i = 0; i < c.words.size(); i++) {
        const auto& w = c.words[i]; const bool on = (i == 1) == down; const juce::Font f = mono(w.fs, .6f);
        if (on) { const float tw = juce::GlyphArrangement::getStringWidth(f, S(w.t)) + 10; g.setColour(ink); g.fillRect(juce::Rectangle<float>(w.b.x + w.b.w / 2 - tw / 2, w.b.y + 1, tw, w.b.h - 2)); }
        text(g, S(w.t), f, on ? (ink == INK ? PAPER : INK) : ink.withAlpha(0.4f), w.b.x + w.b.w / 2, w.b.y + w.b.h / 2, juce::Justification::centred);
      }
      g.setColour(INK); g.fillRect(juce::Rectangle<float>(c.slot.x - 1, c.slot.y - 1, c.slot.w + 2, c.slot.h + 2));
    }
  }
  // CLIP: its label and the black bezel its lamp sits in
  if (L.led.w > 0) {
    text(g, S(L.ledLab.t), mono(L.ledLab.fs, .5f), ink, L.ledLab.b.x + L.ledLab.b.w / 2, L.ledLab.b.y + (L.ledLab.fs + 2) / 2, juce::Justification::centred);
    const float r = L.led.w / 2 + 3; g.setColour(INK); g.fillEllipse(L.led.x + L.led.w / 2 - r, L.led.y + L.led.h / 2 - r, 2 * r, 2 * r);
  }
  // FILTH, printed flat, as big as its cells allow
  {
    const Box& r = L.ttl; const float PADX = r.w * 0.09f, PADY = r.h * 0.3f;
    juce::GlyphArrangement ga; ga.addLineOfText(display(100, 2), "FILTH", 0, 0);
    juce::Path p; ga.createPath(p);
    const auto bb = p.getBounds();   // the ink, as the site measures it
    const float k = std::min((r.w - 2 * PADX) / bb.getWidth(), (r.h - 2 * PADY) / bb.getHeight());
    p.applyTransform(juce::AffineTransform::translation(-bb.getCentreX(), -bb.getCentreY()).scaled(k).translated(r.x + r.w / 2, r.y + r.h / 2));
    g.setColour(ink); g.fillPath(p);
  }
  // section names: black plates over each box's top edge
  for (const auto& n : L.names) {
    g.setColour(INK); g.fillRect(n.b.r());
    text(g, S(n.t), display(n.fs, n.fs * .03f), PAPER, n.b.x + n.b.w / 2, n.b.y + n.b.h / 2 + .5f, juce::Justification::centred);
  }
}

// ---------------------------------------------------------------- what moves
void Panel::paintLive(juce::Graphics& g) {
  const juce::Colour ink = inkCol();
  // knobs, selectors, levers, LEDs
  for (const auto& c : L.ctls) {
    Ctl* a = app.ctl(c.id); if (!a) continue;
    if (c.kind != "sw" && !g.clipRegionIntersects(juce::Rectangle<float>(c.cx - KR - 28, c.cy - KR - 28, 2 * KR + 56, 2 * KR + 56).getSmallestIntegerContainer())) continue;
    const bool dim = (c.id == "o1pw" && app.pwInactive(1)) || (c.id == "o2pw" && app.pwInactive(2));
    if (c.kind == "knob") {
      knob(g, c.cx, c.cy, 1, ang(a->toU(a->v)), false, dim ? 0.3f : 1.f);
      if (c.hasLab) led(g, c.cx + KR + 13, c.cy - KR - 6, 5, app.markOf(c.id) ? 1.f : 0.f, true);
      auto m = app.modShown.find(c.id);
      if (m != app.modShown.end()) {
        const double t = ang(juce::jlimit(0.0, 1.0, a->toU(m->second)));
        const float x = (float)(c.cx + std::sin(t) * (KR + 7)), y = (float)(c.cy - std::cos(t) * (KR + 7));
        g.setColour(juce::Colours::black.withAlpha(0.3f)); g.fillEllipse(x - 3.4f + 0.6f, y - 3.4f + 1.4f, 6.8f, 6.8f);
        g.setColour(PAPER); g.fillEllipse(x - 3.4f, y - 3.4f, 6.8f, 6.8f);
        g.setColour(juce::Colour(0x55000000)); g.drawEllipse(x - 3.4f, y - 3.4f, 6.8f, 6.8f, 0.8f);
      }
    } else if (c.kind == "sel") {
      const int n = (int)c.optT.size(); const double span = c.span > 0 ? c.span : (n == 5 ? 140 : 130);
      knob(g, c.cx, c.cy, 1, (-span / 2 + span * a->v / std::max(1, n - 1)) * PI / 180, true, 1);
    } else if (c.kind == "sw") {
      const bool down = c.inv ? a->v == 0 : a->v != 0; const float cx = c.slot.x + c.slot.w / 2;
      const float y = down ? c.slot.y + c.slot.h - 2 - 6 : c.slot.y + 2 + 6;
      g.setColour(juce::Colours::black.withAlpha(0.3f)); g.fillRect(juce::Rectangle<float>(cx - 7 + 1, y - 6 + 2, 14, 12));
      g.setColour(PAPER); g.fillRect(juce::Rectangle<float>(cx - 7, y - 6, 14, 12));
    }
  }
  // the CLIP lamp
  if (L.led.w > 0) {
    const float r = L.led.w / 2, v = (float)std::min(1.0, clipLed);
    const float x = L.led.x + r, y = L.led.y + r;
    if (v > 0.001f) { juce::ColourGradient cg(juce::Colour(255, 60, 40).withAlpha(0.3f * v), x, y, juce::Colour(255, 0, 0).withAlpha(0.f), x + r * 2, y, true); g.setGradientFill(cg); g.fillEllipse(x - 2 * r, y - 2 * r, 4 * r, 4 * r); }
    g.setColour(LED_OFF.interpolatedWith(LED_ON, std::min(1.f, v * 1.6f))); g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
  }
  // FILTHER's live filter curve: a 2-pole LP or BP at the filter's corner now, peaking with RESONANCE
  if (L.resp.w > 0 && g.clipRegionIntersects(L.resp.r().getSmallestIntegerContainer())) {
    const juce::Rectangle<float> r(L.resp.x + 8, L.resp.y + 14, L.resp.w - 24, L.resp.h - 28);
    const double cut = app.val("cutoff"), F = fc > 0 ? fc : 20 * std::pow(1000.0, cut), Rz = res >= 0 ? res : app.val("res");
    const bool bp = app.val("fMode") >= 0.5; const double F0 = std::log10(20.0), F1 = std::log10(20000.0), DB0 = -30, DB1 = 18, Q = 0.7 + 14 * std::pow(Rz, 2.5);
    g.setColour(ink);
    juce::Path ax; ax.startNewSubPath(r.getX() + 1, r.getY()); ax.lineTo(r.getX() + 1, r.getBottom() - 1); ax.lineTo(r.getRight(), r.getBottom() - 1);
    g.strokePath(ax, juce::PathStrokeType(1.2f));
    const float y0 = r.getY() + r.getHeight() * (float)(DB1 / (DB1 - DB0));
    const float dash[] = { 2, 3 }; g.drawDashedLine(juce::Line<float>(r.getX() + 1, y0, r.getRight(), y0), dash, 2, 1.2f);
    juce::Path p;
    for (float x = 0; x <= r.getWidth(); x += 1.5f) {
      const double f = std::pow(10.0, F0 + (F1 - F0) * x / r.getWidth()), q = f / std::max(1.0, F), d = std::sqrt(std::pow(1 - q * q, 2) + std::pow(q / Q, 2));
      const double gg = bp ? (q / Q) / d : 1 / d, db = std::max(DB0, std::min(DB1, 20 * std::log10(gg + 1e-9)));
      const float y = r.getY() + (float)((DB1 - db) / (DB1 - DB0) * (r.getHeight() - 2));
      if (x == 0) p.startNewSubPath(r.getX() + x, y); else p.lineTo(r.getX() + x, y);
    }
    g.strokePath(p, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    text(g, bp ? "BP" : "LP", mono(9), ink, r.getRight() - 3, r.getY() + 8, juce::Justification::centredRight);
  }
  // keys on the top panel: black, a red LED at the left, lit while on
  for (size_t i = 0; i < L.keys.size(); i++) {
    const auto& k = L.keys[i]; const bool on = ((int)app.val(k.ctl) & k.bit) != 0;
    const bool down = grab.kind == Grab::KEY && grab.index == (int)i;
    plate(g, k.b, down);
    const float r = std::min(4.5f, k.b.h * 0.19f), lx = k.b.x + 7 + r, cy = k.b.y + k.b.h / 2;
    led(g, lx, cy, r, on ? 1.f : 0.f, false);
    text(g, upper(k.t), display(k.fs, k.fs * .03f), PAPER, (lx + r + k.b.x + k.b.w) / 2, cy + .5f, juce::Justification::centred);
  }

  // ---- the lower panel: MODULATE for the knob picked, PRESETS, RANDOMISE
  SeqS& s = app.seqOf(app.edC);
  const bool lowerToo = g.clipRegionIntersects(juce::Rectangle<int>(0, (int)L.UH, (int)L.UW + 1, (int)L.LH + 1));
  if (!lowerToo) return;
  const float idle = s.on ? 1.f : 0.35f;
  auto laneKey = [](const std::string& l) -> std::string { if (l == "sq-lon") return "l"; if (l == "sq-e2on") return "e2"; if (l == "sq-eon") return "e"; if (l == "sq-von") return "v"; if (l == "sq-kon") return "k"; return ""; };
  auto laneOn = [&](const std::string& l) { if (l.empty()) return true; if (l == "sq-rt") return s.rt; if (l == "sq-on") return s.on; return app.sourceLit(laneKey(l)); };
  auto pc = [](double v) { return juce::String(v > 0 ? "+" : "") + juce::String((int)std::round(v * 100)) + "%"; };
  for (const auto& t : L.texts) {
    if (!g.clipRegionIntersects(t.b.r().expanded(4).getSmallestIntegerContainer())) continue;
    float al = t.dim ? idle : 1.f;
    if (t.kind == "span") { text(g, S(t.t), mono(t.fs, .7f), ink.withAlpha(al), t.b.x, t.b.y + t.b.h / 2, juce::Justification::centredLeft); continue; }
    if (t.kind == "pre") {
      const bool kept = app.preI >= 0;
      if (kept) { g.setColour(PAPER); g.fillRect(t.b.r()); }
      g.setColour(INK); g.drawRect(t.b.r().reduced(1), 2.f);
      { juce::Graphics::ScopedSaveState ss(g); g.reduceClipRegion(juce::Rectangle<float>(t.b.x + 4, t.b.y, t.b.w - 60, t.b.h).toNearestInt());
        text(g, upper(app.preName), display(t.fs, .26f), kept ? INK : ink, t.b.x + 9, t.b.y + t.b.h / 2 + .5f, juce::Justification::centredLeft); }
      const juce::String n = kept ? juce::String(app.preI + 1) + "/" + juce::String((int)app.presets.a.size()) : "NEW";
      text(g, n, mono(t.bfs), kept ? INK : ink, t.b.x + t.b.w - 9, t.b.y + t.b.h / 2 + .5f, juce::Justification::centredRight);
      continue;
    }
    juce::String v;
    if (t.cls == "sq-len") v = juce::String((int)s.len);
    else if (t.cls == "sq-div") { auto it = std::find(App::DIVS.begin(), App::DIVS.end(), s.div); v = it == App::DIVS.end() ? "" : S(App::DIVN[(size_t)(it - App::DIVS.begin())]); }
    else if (t.cls == "sq-depthv") v = juce::String((int)std::round(s.depth * 100)) + "%";
    else if (t.cls == "sq-slewv") v = s.slew < 1 ? juce::String((int)std::round(s.slew * 1000)) + " ms" : juce::String(s.slew, 2) + " s";
    else if (t.cls == "sq-driftv") v = juce::String(s.drift > 0 ? "+" : "") + juce::String((int)s.drift) + "%";
    else if (t.cls == "sq-lfov") v = pc(app.sourceShown("l"));
    else if (t.cls == "sq-env2v") v = pc(app.sourceShown("e2"));
    else if (t.cls == "sq-envv") v = pc(app.sourceShown("e"));
    else if (t.cls == "sq-velv") v = pc(app.sourceShown("v"));
    else if (t.cls == "sq-keyv") v = pc(app.sourceShown("k"));
    else v = S(t.t);
    if (!laneOn(t.lane)) al *= 0.35f;
    juce::Graphics::ScopedSaveState ss(g); g.reduceClipRegion(juce::Rectangle<float>(t.b.x, t.b.y - 4, t.b.w, t.b.h + 8).toNearestInt());
    if (t.left) text(g, v.toUpperCase(), mono(t.fs, .5f), ink.withAlpha(al), t.b.x, t.b.y + t.b.h / 2, juce::Justification::centredLeft);
    else text(g, v.toUpperCase(), mono(t.fs, .5f), ink.withAlpha(al), t.b.x + t.b.w / 2, t.b.y + t.b.h / 2, juce::Justification::centred);
  }
  // faders: a black slot along the track, a zero mark across the middle, a black cap with a white line
  for (const auto& r : L.ranges) {
    if (!g.clipRegionIntersects(r.b.r().expanded(20, 12).getSmallestIntegerContainer())) continue;
    const std::string k = r.cls == "sq-lfo" ? "l" : r.cls == "sq-env2" ? "e2" : r.cls == "sq-env" ? "e" : r.cls == "sq-vel" ? "v" : "k";
    const float al = laneOn(r.lane) ? 1.f : 0.35f;
    const double v = std::round(app.sourceShown(k) * 100), u = juce::jlimit(0.0, 1.0, (v - r.min) / (r.max - r.min));
    const float cx = r.b.x + r.b.w / 2;
    g.setColour(INK.withAlpha(al)); g.fillRect(juce::Rectangle<float>(cx - 3, r.b.y - 5, 6, r.b.h + 10));
    g.setColour(ink.withAlpha(al)); g.fillRect(juce::Rectangle<float>(cx - 9, r.b.y + r.b.h / 2 - 1, 18, 2));
    const float y = r.b.y + (float)(1 - u) * r.b.h;
    g.setColour(juce::Colours::black.withAlpha(0.25f * al)); g.fillRect(juce::Rectangle<float>(cx - 17 + 1, y - 9 + 3, 34, 18));
    g.setColour(INK.withAlpha(al)); g.fillRect(juce::Rectangle<float>(cx - 17, y - 9, 34, 18));
    g.setColour(juce::Colour(0x30ffffff).withMultipliedAlpha(al)); g.drawRect(juce::Rectangle<float>(cx - 17, y - 9, 34, 18), 1.f);
    g.setColour(PAPER.withAlpha(al)); g.fillRect(juce::Rectangle<float>(cx - 15, y - 1.3f, 30, 2.6f));
  }
  // the small knobs: LENGTH, RATE, DEPTH, SLEW, DRIFT
  for (const auto& m : L.mknobs) {
    const double v = app.mk(m.m), u = app.mkBip(m.m) ? (v + 1) / 2 : v;
    knob(g, m.b.x + m.b.w / 2, m.b.y + m.b.h / 2, 0.62f, ang(u), false, m.dim ? idle : 1.f);
  }
  // the knob list
  if (L.select.w > 0) {
    plate(g, L.select, grab.kind == Grab::SELECT);
    juce::String name; for (auto& o : app.order) if (o.first == app.edC) name = S(o.second);
    const juce::Font f = display(L.selectFs); const bool act = app.seqAct(app.edC);
    const float tw = juce::GlyphArrangement::getStringWidth(f, name.toUpperCase()), cx = L.select.x + L.select.w / 2, cy = L.select.y + L.select.h / 2 + .5f;
    const float dotW = act ? 14.f : 0.f, total = dotW + tw + 16, x0 = cx - total / 2;
    if (act) { g.setColour(PAPER); g.fillEllipse(x0 + 1, cy - 4.5f, 8, 8); }
    text(g, name.toUpperCase(), f, PAPER, x0 + dotW, cy, juce::Justification::centredLeft);
    tri(g, { x0 + dotW + tw + 2, cy - 9, 18, 18 }, 0, PAPER);
  }
  // buttons
  for (size_t i = 0; i < L.buttons.size(); i++) {
    if (!g.clipRegionIntersects(L.buttons[i].b.r().expanded(4).getSmallestIntegerContainer())) continue;
    const auto& b = L.buttons[i]; const bool down = grab.kind == Grab::BUTTON && grab.index == (int)i && b.act.rfind("note:", 0) != 0;
    const float al = b.dim ? idle : 1.f;
    juce::Graphics::ScopedSaveState ss(g);
    if (al < 1) g.beginTransparencyLayer(al);
    plate(g, b.b, down);
    if (b.sym) {
      const bool lit = b.act == "sq-rt" ? s.rt : b.act == "sq-on" ? s.on : app.sourceLit(laneKey(b.act));
      led(g, b.b.x + b.b.w / 2, b.b.y + b.b.h / 2, 4.5f, lit ? 1.f : 0.f, false);
    } else if (b.act == "k:-1" || b.act == "pre-prev") tri(g, b.b, -1, PAPER);
    else if (b.act == "k:1" || b.act == "pre-next") tri(g, b.b, 1, PAPER);
    else {
      juce::String t = upper(b.t); if (b.act == "pre-del" && delT) t = "SURE?";
      text(g, t, display(b.fs, b.fs * .03f), PAPER, b.b.x + b.b.w / 2, b.b.y + b.b.h / 2 + .5f, juce::Justification::centred);
    }
    if (al < 1) g.endTransparencyLayer();
  }
  // the step bars of the knob picked, a lamp under each
  {
    const float LED_H = 13, LED_R = 4.5f, gf = idle; const int now = app.stepOf(app.edC);
    for (size_t i = 0; i < L.bars.size() && i < 16; i++) {
      const Box& bb = L.bars[i]; const juce::Rectangle<float> b(bb.x, bb.y, bb.w, bb.h - LED_H);
      const bool off = (double)i >= s.len, isNow = (int)i == now;
      if (isNow) { g.setColour(PAPER.withAlpha(0.4f * gf)); g.fillRect(b); }
      const float fa = (off ? 0.25f : 1.f) * gf;
      g.setColour(ink.withAlpha(fa)); g.drawRect(b.reduced(1), 2.f);
      const float dash[] = { 3, 3 }; g.drawDashedLine(juce::Line<float>(b.getX(), b.getCentreY(), b.getRight(), b.getCentreY()), dash, 2, 1.f);
      const double v = s.steps[i];
      if (std::abs(v) > 0.005) {
        const float h = (float)std::abs(v) * b.getHeight() / 2, y = v >= 0 ? b.getCentreY() - h : b.getCentreY();
        g.setColour(juce::Colour(0xff050505).withAlpha(fa)); g.fillRect(juce::Rectangle<float>(b.getX() + 2, y, b.getWidth() - 4, h));
      }
      led(g, b.getCentreX(), b.getBottom() + LED_H / 2 + 1, LED_R, (float)glow[i], true);
    }
  }
}

void Panel::paintGrip(juce::Graphics& g) {
  // the window's only resize handle, as on the site's plugin page: a small grip in the bottom-right corner
  const float W = (float)getWidth(), H = (float)getHeight();
  for (int i = 1; i <= 3; i++) {
    const float d = 5.f * (float)i;
    g.setColour(juce::Colours::black.withAlpha(0.55f)); g.drawLine(W - 3 - d, H - 3, W - 3, H - 3 - d, 1.2f);
    g.setColour(juce::Colours::white.withAlpha(0.28f)); g.drawLine(W - 2 - d, H - 2, W - 2, H - 2 - d, 1.f);
  }
}

void Panel::paint(juce::Graphics& g) {
  const float k = scale();
  const unsigned sig = faceSignature();
  const float dpr = (float)juce::Component::getApproximateScaleFactorForComponent(this);
  if (!face.isValid() || sig != faceSig) {
    faceSig = sig;
    face = juce::Image(juce::Image::RGB, std::max(1, juce::roundToInt(getWidth() * dpr)), std::max(1, juce::roundToInt(getHeight() * dpr)), false);
    juce::Graphics fg(face); fg.addTransform(juce::AffineTransform::scale(k * dpr)); paintFace(fg);
  }
  g.drawImageTransformed(face, juce::AffineTransform::scale(1 / dpr));
  { juce::Graphics::ScopedSaveState ss(g); g.addTransform(juce::AffineTransform::scale(k)); paintLive(g); }
  paintGrip(g);
  if (win == OPTIONS) paintOptions(g); else if (win == PRESETS) paintPresets(g);
}

// ---------------------------------------------------------------- the windows
void Panel::openWin(Win w) { win = w; msg.clear(); hits.clear(); winGrab = -1; if (w == PRESETS) scrollToCur(); repaint(); }

void Panel::paintOptions(juce::Graphics& g) {
  const float DW = 940, DH = 318;
  winK = std::min(1.f, std::min((float)getWidth() * 0.94f / DW, (float)getHeight() * 0.9f / (DH + 16)));
  winRect = juce::Rectangle<float>(DW * winK, DH * winK).withCentre(getLocalBounds().toFloat().getCentre().translated(0, 8 * winK));
  hits.clear();
  juce::Graphics::ScopedSaveState ss(g);
  g.addTransform(juce::AffineTransform::scale(winK).translated(winRect.getX(), winRect.getY()));
  const juce::Colour ink = INK;
  g.setColour(juce::Colours::black.withAlpha(0.35f)); g.fillRect(juce::Rectangle<float>(4, 8, DW, DH));
  g.setColour(faceCol()); g.fillRect(juce::Rectangle<float>(0, 0, DW, DH));
  g.setColour(ink); g.drawRect(juce::Rectangle<float>(0, 0, DW, DH), 3.f);
  const juce::String title = juce::String::fromUTF8("OPTIONS \xc2\xb7 v") + S(version);
  const juce::Font tf = display(18, .54f); const float tw = juce::GlyphArrangement::getStringWidth(tf, title) + 20;
  g.setColour(ink); g.fillRect(juce::Rectangle<float>(14, -12, tw, 27));
  text(g, title, tf, PAPER, 14 + tw / 2, 1.5f, juce::Justification::centred);
  // close: on the top edge
  const juce::Rectangle<float> xr(DW - 48, -14, 34, 30);
  plate(g, { xr.getX(), xr.getY(), xr.getWidth(), xr.getHeight() }, false);
  g.setColour(PAPER); g.drawLine(xr.getCentreX() - 6, xr.getCentreY() - 6, xr.getCentreX() + 6, xr.getCentreY() + 6, 2.f); g.drawLine(xr.getCentreX() + 6, xr.getCentreY() - 6, xr.getCentreX() - 6, xr.getCentreY() + 6, 2.f);
  hits.push_back({ xr, [this](float) { win = NONE_W; repaint(); } });

  auto label = [&](float x, float y, const char* t) { text(g, t, mono(13, .9f), ink, x, y + 7.5f, juce::Justification::centredLeft); };
  auto slider = [&](float x, float y, float w, double u, const juce::String& val, std::function<void(float)> fn) {
    const float sw = w - 94, cy = y + 17 + 15;
    g.setColour(ink.withAlpha(0.35f)); g.fillRoundedRectangle(x, cy - 2, sw, 4, 2);
    g.setColour(ink); g.fillRoundedRectangle(x, cy - 2, sw * (float)u, 4, 2);
    g.fillEllipse(x + sw * (float)u - 8, cy - 8, 16, 16);
    text(g, val, mono(14, .5f), ink, x + w, cy, juce::Justification::centredRight);
    hits.push_back({ { x - 8, cy - 14, sw + 16, 28 }, fn, true });
  };
  auto cells = [&](float x, float y, float w, const std::vector<std::pair<juce::String, bool>>& items, std::function<void(int)> fn) {
    const float gap = 8, cw = (w - gap * (float)(items.size() - 1)) / (float)items.size(), cy = y + 17 + 2;
    for (size_t i = 0; i < items.size(); i++) {
      const juce::Rectangle<float> r(x + (cw + gap) * (float)i, cy, cw, 30);
      if (items[i].second) { g.setColour(ink); g.fillRect(r); }
      else { g.setColour(ink); g.drawRect(r, 2.f); }
      const juce::Font f = display(14, .42f); const juce::String t = items[i].first;
      const float w2 = juce::GlyphArrangement::getStringWidth(f, t) + (items[i].second ? 14 : 0), x0 = r.getCentreX() - w2 / 2;
      if (items[i].second) { g.setColour(PAPER); g.fillEllipse(x0, r.getCentreY() - 4, 8, 8); }
      text(g, t, f, items[i].second ? PAPER : ink, x0 + (items[i].second ? 14 : 0), r.getCentreY() + .5f, juce::Justification::centredLeft);
      const int k = (int)i; hits.push_back({ r, [fn, k](float) { fn(k); } });
    }
  };
  auto key = [&](float x, float y, float w, const juce::String& t, std::function<void()> fn) {
    const juce::Rectangle<float> r(x, y + 17 + 2, w, 30);
    plate(g, { r.getX(), r.getY(), r.getWidth(), r.getHeight() }, false);
    text(g, t, display(14, .42f), PAPER, r.getCentreX(), r.getCentreY() + .5f, juce::Justification::centred);
    hits.push_back({ r, [fn](float) { fn(); } });
  };
  const float LX = 22, RX = 490, CW = 428, RH = 70; float y = 30;
  label(LX, y, "TEMPO");
  slider(LX, y, CW, (app.bpm - 40) / 200, juce::String((int)app.bpm) + " BPM", [this](float u) { const double b = std::round(40 + u * 200); if (b != app.bpm) app.setBpm(b); });
  y += RH; label(LX, y, "PANEL COLOUR");
  slider(LX, y, CW, std::fmod(std::round(app.look.hue * 360), 360) / 359, juce::String((int)std::round(app.look.hue * 360)) + juce::String::fromUTF8("\xc2\xb0"), [this](float u) { app.setLook(std::round(u * 359) / 360, app.look.sat, app.look.lit); });
  y += RH; label(LX, y, "SATURATION");
  slider(LX, y, CW, app.look.sat, juce::String((int)std::round(app.look.sat * 100)) + "%", [this](float u) { app.setLook(app.look.hue, std::round(u * 100) / 100, app.look.lit); });
  y += RH; label(LX, y, "BRIGHTNESS");
  slider(LX, y, CW, (app.look.lit - 0.1) / 0.8, juce::String((int)std::round(app.look.lit * 100)) + "%", [this](float u) { app.setLook(app.look.hue, app.look.sat, std::round(10 + u * 80) / 100); });
  y = 30; label(RX, y, "KEY PRIORITY");
  cells(RX, y, CW, { { "LOW", !app.keyLast }, { "LAST", app.keyLast } }, [this](int i) { app.setPrio(i == 1); });
  y += RH; label(RX, y, "FM DEPTH");
  cells(RX, y, CW, { { "ORIGINAL", !app.fmMod }, { "MOD", app.fmMod } }, [this](int i) { app.setFm(i == 1); });
  y += RH; label(RX, y, "BEND RANGE");
  { std::vector<std::pair<juce::String, bool>> it; for (int b : App::BENDS) it.push_back({ juce::String::fromUTF8("\xc2\xb1") + juce::String(b), b == app.bendSt });
    cells(RX, y, CW, it, [this](int i) { app.setBend(App::BENDS[(size_t)i]); }); }
  y += RH; label(RX, y, "PRESETS");
  key(RX, y, 120, "EXPORT", [this] { exportPresets(false); });
  key(RX + 132, y, 120, "IMPORT", [this] { importPresets(); });
  text(g, S(msg), mono(14, .5f), ink, RX + 266, y + 17 + 17, juce::Justification::centredLeft);
}

void Panel::scrollToCur() {
  const auto sh = app.shown(); int at = -1; for (size_t i = 0; i < sh.size(); i++) if (sh[i] == app.preI) at = (int)i;
  if (at < 0 || listH <= 0) return;
  const float top = (float)at * listRow, bot = top + listRow;
  if (top < listScroll) listScroll = top; else if (bot > listScroll + listH) listScroll = bot - listH;
}
void Panel::paintPresets(juce::Graphics& g) {
  const float DW = 520, LH = 460, DH = 30 + 70 + LH + 12 + 70;
  winK = std::min(1.f, std::min((float)getWidth() * 0.94f / DW, (float)getHeight() * 0.9f / (DH + 16)));
  winRect = juce::Rectangle<float>(DW * winK, DH * winK).withCentre(getLocalBounds().toFloat().getCentre().translated(0, 8 * winK));
  hits.clear();
  juce::Graphics::ScopedSaveState ss(g);
  g.addTransform(juce::AffineTransform::scale(winK).translated(winRect.getX(), winRect.getY()));
  const juce::Colour ink = INK;
  g.setColour(juce::Colours::black.withAlpha(0.35f)); g.fillRect(juce::Rectangle<float>(4, 8, DW, DH));
  g.setColour(faceCol()); g.fillRect(juce::Rectangle<float>(0, 0, DW, DH));
  g.setColour(ink); g.drawRect(juce::Rectangle<float>(0, 0, DW, DH), 3.f);
  const juce::Font tf = display(18, .54f); const float tw = juce::GlyphArrangement::getStringWidth(tf, "PRESETS") + 20;
  g.setColour(ink); g.fillRect(juce::Rectangle<float>(14, -12, tw, 27)); text(g, "PRESETS", tf, PAPER, 14 + tw / 2, 1.5f, juce::Justification::centred);
  const juce::Rectangle<float> xr(DW - 48, -14, 34, 30);
  plate(g, { xr.getX(), xr.getY(), xr.getWidth(), xr.getHeight() }, false);
  g.setColour(PAPER); g.drawLine(xr.getCentreX() - 6, xr.getCentreY() - 6, xr.getCentreX() + 6, xr.getCentreY() + 6, 2.f); g.drawLine(xr.getCentreX() + 6, xr.getCentreY() - 6, xr.getCentreX() - 6, xr.getCentreY() + 6, 2.f);
  hits.push_back({ xr, [this](float) { win = NONE_W; repaint(); } });
  const float X = 22, W = DW - 44; float y = 30;
  text(g, "SHOW", mono(13, .9f), ink, X, y + 7.5f, juce::Justification::centredLeft);
  int nf = 0; for (const Json& p : app.presets.a) if (app.favs.count(p.strOr("name", ""))) nf++;
  for (int i = 0; i < 2; i++) {
    const float cw = (W - 8) / 2; const juce::Rectangle<float> r(X + (cw + 8) * (float)i, y + 19, cw, 30);
    const bool lit = (i == 0) == (app.ppShow == "all");
    if (lit) { g.setColour(ink); g.fillRect(r); } else { g.setColour(ink); g.drawRect(r, 2.f); }
    const juce::Font f = display(14, .42f);
    const juce::String t = i == 0 ? "ALL " + juce::String((int)app.presets.a.size()) : "FAVOURITES " + juce::String(nf);
    const float w2 = juce::GlyphArrangement::getStringWidth(f, t) + (i == 1 ? 18 : 0), x0 = r.getCentreX() - w2 / 2;
    if (i == 1) star(g, x0 + 6, r.getCentreY(), 7, true, lit ? PAPER : ink);
    text(g, t, f, lit ? PAPER : ink, x0 + (i == 1 ? 18 : 0), r.getCentreY() + .5f, juce::Justification::centredLeft);
    hits.push_back({ r, [this, i](float) { app.setShow(i == 0 ? "all" : "fav"); scrollToCur(); repaint(); } });
  }
  y += 70;
  // the list
  listBox = { X, y, W, LH }; listH = LH - 4;
  g.setColour(ink); g.drawRect(listBox, 2.f);
  const auto sh = app.shown();
  listScroll = juce::jlimit(0.f, std::max(0.f, (float)sh.size() * listRow - listH), listScroll);
  {
    juce::Graphics::ScopedSaveState s2(g); g.reduceClipRegion(listBox.reduced(2).toNearestInt());
    if (sh.empty()) text(g, app.ppShow == "fav" ? "NO FAVOURITES YET: TAP THE STAR ON A PRESET IN ALL" : "NO PRESETS", mono(14), ink, X + 12, y + 24, juce::Justification::centredLeft);
    for (size_t k = 0; k < sh.size(); k++) {
      const float ry = y + 2 + (float)k * listRow - listScroll; if (ry > y + LH || ry + listRow < y) continue;
      const int i = sh[k]; const Json& p = app.presets.a[(size_t)i]; const std::string nm = p.strOr("name", "");
      const bool cur = i == app.preI, fav = app.favs.count(nm) > 0;
      const juce::Rectangle<float> r(X + 2, ry, W - 4, listRow);
      if (cur) { g.setColour(ink); g.fillRect(r); }
      else if (k) { g.setColour(ink.withAlpha(0.25f)); g.fillRect(juce::Rectangle<float>(r.getX(), r.getY(), r.getWidth(), 1)); }
      const juce::Colour c = cur ? PAPER : ink;
      text(g, juce::String(i + 1), mono(14), c.withMultipliedAlpha(0.6f), r.getX() + 38, r.getCentreY(), juce::Justification::centredRight);
      { juce::Graphics::ScopedSaveState s3(g); g.reduceClipRegion(juce::Rectangle<float>(r.getX() + 46, r.getY(), r.getWidth() - 46 - 44, r.getHeight()).toNearestInt());
        text(g, S(nm), mono(14), c, r.getX() + 46, r.getCentreY(), juce::Justification::centredLeft); }
      star(g, r.getRight() - 22, r.getCentreY(), 8, fav, c.withMultipliedAlpha(fav ? 1.f : 0.45f));
      const juce::Rectangle<float> sr(r.getRight() - 42, r.getY(), 40, r.getHeight());
      hits.push_back({ sr.getIntersection(listBox), [this, i](float) { app.toggleFav(i); repaint(); } });
      hits.push_back({ r.withTrimmedRight(42).getIntersection(listBox), [this, i](float) { app.loadPre(i); repaint(); } });
    }
  }
  if ((float)sh.size() * listRow > listH) {   // a thin scroll bar
    const float th = listH * listH / ((float)sh.size() * listRow), ty = y + 2 + (listH - th) * listScroll / ((float)sh.size() * listRow - listH);
    g.setColour(ink.withAlpha(0.5f)); g.fillRoundedRectangle(X + W - 7, ty, 4, th, 2);
  }
  y += LH + 12;
  text(g, "EXPORT", mono(13, .9f), ink, X, y + 7.5f, juce::Justification::centredLeft);
  auto key = [&](float x, float w, const juce::String& t, bool withStar, std::function<void()> fn) {
    const juce::Rectangle<float> r(x, y + 19, w, 30);
    plate(g, { r.getX(), r.getY(), r.getWidth(), r.getHeight() }, false);
    const juce::Font f = display(14, .42f); const float w2 = juce::GlyphArrangement::getStringWidth(f, t) + (withStar ? 18 : 0), x0 = r.getCentreX() - w2 / 2;
    if (withStar) star(g, x0 + 6, r.getCentreY(), 7, true, PAPER);
    text(g, t, f, PAPER, x0 + (withStar ? 18 : 0), r.getCentreY() + .5f, juce::Justification::centredLeft);
    hits.push_back({ r, [fn](float) { fn(); } });
  };
  key(X, 120, "ONLY", true, [this] { exportPresets(true); });
  key(X + 132, 120, "ALL", false, [this] { exportPresets(false); });
  key(X + 264, 120, "IMPORT", false, [this] { importPresets(); });
  text(g, S(msg), mono(14, .5f), ink, X + 398, y + 19 + 15, juce::Justification::centredLeft);
}

void Panel::exportPresets(bool favsOnly) {
  int n = 0; for (const Json& p : app.presets.a) if (!favsOnly || app.favs.count(p.strOr("name", ""))) n++;
  if (!n) { msg = favsOnly ? "NO FAVOURITES" : "NO PRESETS"; repaint(); return; }
  const auto d = juce::Time::getCurrentTime();
  const juce::String name = juce::String("filth-") + (favsOnly ? "favourites" : "presets") + "-" + d.formatted("%Y-%m-%d") + ".json";
  const std::string body = app.exportText(favsOnly);
  chooser = std::make_unique<juce::FileChooser>("Export presets", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(name), "*.json");
  chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
    [this, body, n](const juce::FileChooser& fc) {
      const auto f = fc.getResult(); if (f == juce::File()) return;
      msg = f.replaceWithText(juce::String::fromUTF8(body.c_str(), (int)body.size())) ? std::to_string(n) + " SAVED" : "NOT SAVED"; repaint();
    });
}
void Panel::importPresets() {
  chooser = std::make_unique<juce::FileChooser>("Import presets", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.json");
  chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
    const auto f = fc.getResult(); if (f == juce::File()) return;
    bool ok = false; const Json j = Json::parse(f.loadFileAsString().toStdString(), &ok);
    msg = ok ? std::to_string(app.addPresets(App::listOf(j))) + " ADDED" : "NOT A PRESET FILE"; repaint();
  });
}

// ---------------------------------------------------------------- the pointer
void Panel::mouseMove(const juce::MouseEvent& e) {
  const bool grip = e.position.x > getWidth() - 18 && e.position.y > getHeight() - 18 && win == NONE_W;
  setMouseCursor(grip ? juce::MouseCursor::BottomRightCornerResizeCursor : juce::MouseCursor::NormalCursor);
}
void Panel::mouseDown(const juce::MouseEvent& e) {
  grab = {}; downAt = e.position;
  if (win != NONE_W) {
    if (!winRect.contains(e.position) && !juce::Rectangle<float>(winRect.getX(), winRect.getY() - 16 * winK, winRect.getWidth(), 16 * winK).contains(e.position)) { win = NONE_W; repaint(); return; }
    const auto p = toWin(e.position);
    for (int i = (int)hits.size() - 1; i >= 0; i--) if (hits[(size_t)i].r.contains(p)) {
      winGrab = i; grab.kind = Grab::WIN; const Hit h = hits[(size_t)i];
      h.fn(juce::jlimit(0.f, 1.f, (p.x - h.r.getX() - 8) / (h.r.getWidth() - 16)));
      if (!h.slider) winGrab = -1;
      repaint(); return;
    }
    return;
  }
  if (e.position.x > getWidth() - 18 && e.position.y > getHeight() - 18) { grab.kind = Grab::GRIP; if (onGripStart) onGripStart({ getWidth(), getHeight() }); return; }
  const auto p = toPanel(e.position);
  const bool right = e.mods.isPopupMenu();
  if (L.ttl.has(p)) { openWin(OPTIONS); return; }
  for (size_t i = 0; i < L.keys.size(); i++) if (L.keys[i].b.has(p)) { grab.kind = Grab::KEY; grab.index = (int)i; repaint(); return; }
  for (const auto& c : L.ctls) {
    Ctl* a = app.ctl(c.id); if (!a) continue;
    if (c.kind == "knob" || c.kind == "sel") {
      if (p.getDistanceFrom({ c.cx, c.cy }) > KR + 6) continue;
      if (c.kind == "knob" && right) { app.pickSeq(c.id); return; }
      grab.kind = c.kind == "knob" ? Grab::KNOB : Grab::SEL; grab.id = c.id; grab.y0 = e.position.y; grab.v0 = a->v; return;
    }
    if (c.kind == "sw") {
      const juce::Rectangle<float> r(c.slot.x + c.slot.w / 2 - c.hitW / 2, c.slot.y + c.slot.h / 2 - 31, c.hitW, 62);
      if (r.contains(p)) { grab.kind = Grab::SW; grab.id = c.id; return; }
    }
  }
  for (size_t i = 0; i < L.buttons.size(); i++) if (L.buttons[i].b.has(p)) {
    grab.kind = Grab::BUTTON; grab.index = (int)i; const auto& b = L.buttons[i];
    if (b.act.rfind("note:", 0) == 0) app.noteOn(std::atoi(b.act.c_str() + 5), "pad");
    repaint(); return;
  }
  if (L.select.has(p)) {
    grab.kind = Grab::SELECT; repaint();
    juce::PopupMenu m; int id = 1;
    for (size_t gi = 0; gi < app.groups.size(); gi++) {
      const int from = app.groups[gi].second, to = gi + 1 < app.groups.size() ? app.groups[gi + 1].second : (int)app.order.size();
      m.addSectionHeader(S(app.groups[gi].first));
      for (int k = from; k < to; k++) { const auto& o = app.order[(size_t)k]; m.addItem(id + k, (app.seqAct(o.first) ? juce::String::fromUTF8("\xe2\x97\x8f ") : juce::String()) + S(o.second), true, o.first == app.edC); }
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal((L.select.r() * scale()).toNearestInt())), [self](int r) {
      if (!self) return; self->grab = {}; if (r > 0) self->app.selSeq(self->app.order[(size_t)(r - 1)].first); self->repaint(); });
    return;
  }
  for (const auto& m : L.mknobs) if (p.getDistanceFrom({ m.b.x + m.b.w / 2, m.b.y + m.b.h / 2 }) < 22) { grab.kind = Grab::MKNOB; grab.id = m.m; grab.y0 = e.position.y; grab.v0 = app.mk(m.m); return; }
  for (size_t i = 0; i < L.ranges.size(); i++) {
    const auto& r = L.ranges[i]; const juce::Rectangle<float> hr(r.b.x + r.b.w / 2 - 20, r.b.y - 11, 40, r.b.h + 22);
    if (hr.contains(p)) { grab.kind = Grab::RANGE; grab.index = (int)i; mouseDrag(e); return; }
  }
  if (juce::Rectangle<float>(L.grid.x, L.grid.y, L.grid.w, L.grid.h - 13).contains(p)) { grab.kind = Grab::GRID; grab.painted = false; mouseDrag(e); return; }
}
void Panel::mouseDrag(const juce::MouseEvent& e) {
  if (grab.kind == Grab::WIN) {
    if (winGrab >= 0 && winGrab < (int)hits.size()) { const Hit h = hits[(size_t)winGrab]; const auto p = toWin(e.position); h.fn(juce::jlimit(0.f, 1.f, (p.x - h.r.getX() - 8) / (h.r.getWidth() - 16))); repaint(); }
    return;
  }
  if (grab.kind == Grab::GRIP) { if (onGrip) onGrip((getWidth() + e.getDistanceFromDragStartX()) / (double)getWidth(), (getHeight() + e.getDistanceFromDragStartY()) / (double)getHeight()); return; }
  const float dy = grab.y0 - e.position.y;
  if (std::abs(e.position.x - downAt.x) + std::abs(e.position.y - downAt.y) > 4) grab.moved = true;
  const double sc = (e.mods.isShiftDown() ? 1200 : 220 * std::min(1.0, getWidth() / 1400.0) + 80);
  if (grab.kind == Grab::KNOB) { if (Ctl* a = app.ctl(grab.id)) app.set(*a, a->fromU(juce::jlimit(0.0, 1.0, a->toU(grab.v0) + dy / sc))); }
  else if (grab.kind == Grab::SEL) { if (Ctl* a = app.ctl(grab.id)) { const double v = grab.v0 + std::round(dy / 22); if (v != a->v && std::round(dy / 22) != 0) app.set(*a, v); } }
  else if (grab.kind == Grab::MKNOB) { const double u0 = app.mkBip(grab.id) ? (grab.v0 + 1) / 2 : grab.v0, u = juce::jlimit(0.0, 1.0, u0 + dy / sc); app.mkSet(grab.id, app.mkBip(grab.id) ? u * 2 - 1 : u); }
  else if (grab.kind == Grab::RANGE) {
    const auto& r = L.ranges[(size_t)grab.index]; const auto p = toPanel(e.position);
    const double u = juce::jlimit(0.0, 1.0, 1.0 - (p.y - r.b.y) / r.b.h), v = std::round(r.min + u * (r.max - r.min));
    const std::string k = r.cls == "sq-lfo" ? "l" : r.cls == "sq-env2" ? "e2" : r.cls == "sq-env" ? "e" : r.cls == "sq-vel" ? "v" : "k";
    if (std::round(app.sourceShown(k) * 100) != v) app.sourceDepth(k, v / 100);
  } else if (grab.kind == Grab::GRID) {
    const auto p = toPanel(e.position); const float Rw = L.grid.w, Rh = L.grid.h - 13;
    const int i = juce::jlimit(0, 15, (int)std::floor((p.x - L.grid.x) / Rw * 16));
    double v = juce::jlimit(-1.0, 1.0, 1 - 2.0 * (p.y - L.grid.y) / Rh); if (std::abs(v) < 0.06) v = 0; v = std::round(v * 100) / 100;
    if (!grab.painted) { grab.i0 = i; grab.sv0 = v; grab.painted = true; }
    app.paintSteps(grab.i0, grab.sv0, i, v); grab.i0 = i; grab.sv0 = v;
  }
}
void Panel::mouseUp(const juce::MouseEvent& e) {
  const auto p = toPanel(e.position);
  if (grab.kind == Grab::KNOB && !grab.moved) app.pickSeq(grab.id);   // a click shows the knob's modulation
  else if (grab.kind == Grab::SEL && !grab.moved) { if (Ctl* a = app.ctl(grab.id)) app.set(*a, std::fmod(a->v + 1, a->n)); }
  else if (grab.kind == Grab::SW) { if (Ctl* a = app.ctl(grab.id)) app.set(*a, a->v ? 0 : 1); }
  else if (grab.kind == Grab::KEY) {
    const auto& k = L.keys[(size_t)grab.index];
    if (k.b.has(p)) if (Ctl* a = app.ctl(k.ctl)) app.set(*a, (double)((int)a->v ^ k.bit));
  } else if (grab.kind == Grab::BUTTON) {
    const auto& b = L.buttons[(size_t)grab.index]; const std::string& a = b.act;
    if (a.rfind("note:", 0) == 0) app.noteOff(std::atoi(a.c_str() + 5), "pad");
    else if (b.b.has(p)) {
      if (a == "k:-1") app.stepKnob(-1); else if (a == "k:1") app.stepKnob(1);
      else if (a == "sq-rt") app.change([](SeqS& s) { s.rt = !s.rt; });
      else if (a == "sq-on") app.change([](SeqS& s) { s.on = !s.on; });
      else if (a == "sq-lon") app.toggleSource("l"); else if (a == "sq-e2on") app.toggleSource("e2"); else if (a == "sq-eon") app.toggleSource("e");
      else if (a == "sq-von") app.toggleSource("v"); else if (a == "sq-kon") app.toggleSource("k");
      else if (a.rfind("a:", 0) == 0) app.pattern(a.substr(2));
      else if (a == "pre-prev") app.stepPre(-1); else if (a == "pre-next") app.stepPre(1);
      else if (a == "pre-list") openWin(PRESETS);
      else if (a == "pre-roll") app.rollName();
      else if (a == "pre-save") app.savePreset();
      else if (a == "pre-del") { if (app.preI >= 0) { if (!delT) delT = juce::Time::getMillisecondCounter(); else { delT = 0; app.deletePreset(); } } }
      else if (a.rfind("rnd-", 0) == 0) app.dice(a.substr(4));
    }
  }
  if (grab.kind != Grab::SELECT) grab = {};
  winGrab = -1; app.touch(); repaint();
}
void Panel::mouseDoubleClick(const juce::MouseEvent& e) {
  if (win != NONE_W) return;
  const auto p = toPanel(e.position);
  for (const auto& c : L.ctls) if (c.kind == "knob" && p.getDistanceFrom({ c.cx, c.cy }) <= KR + 6) if (Ctl* a = app.ctl(c.id)) app.set(*a, a->def);
}
void Panel::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
  if (win == PRESETS && listBox.contains(toWin(e.position))) { listScroll -= w.deltaY * 240; repaint(); }
}

// ---------------------------------------------------------------- keys
bool Panel::keyPressed(const juce::KeyPress& k) {
  if (k == juce::KeyPress::escapeKey && win != NONE_W) { win = NONE_W; repaint(); return true; }
  if (win == PRESETS && (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)) {
    const auto sh = app.shown(); if (sh.empty()) return true;
    int at = -1; for (size_t i = 0; i < sh.size(); i++) if (sh[i] == app.preI) at = (int)i;
    const int d = k == juce::KeyPress::downKey ? 1 : -1, n = (int)sh.size();
    app.loadPre(sh[(size_t)(at < 0 ? (d > 0 ? 0 : n - 1) : ((at + d) % n + n) % n)]); scrollToCur(); repaint(); return true;
  }
  if (k.getModifiers().isCommandDown() || k.getModifiers().isCtrlDown()) return false;
  const juce::juce_wchar c = juce::CharacterFunctions::toLowerCase(k.getTextCharacter());
  if (c == 'z') { app.octave = std::max(2, app.octave - 1); return true; }
  if (c == 'x') { app.octave = std::min(6, app.octave + 1); return true; }
  return juce::String("awsedftgyhujkolp;").containsChar(c);
}
bool Panel::keyStateChanged(bool) {
  // computer keys play notes: a w s e d f t g y h u j k o l p ;  (z / x: octave)
  static const char* const MAP = "awsedftgyhujkolp;";
  bool used = false;
  for (int i = 0; MAP[i]; i++) {
    const int code = MAP[i]; const bool isDown = juce::KeyPress::isKeyCurrentlyDown(code);
    auto it = kbHeld.find(code);
    if (isDown && it == kbHeld.end()) { const int n = 12 * (app.octave + 1) + i; kbHeld[code] = n; app.noteOn(n, "kb"); used = true; }
    else if (!isDown && it != kbHeld.end()) { app.noteOff(it->second, "kb"); kbHeld.erase(it); used = true; }
  }
  return used;
}

}  // namespace filth
