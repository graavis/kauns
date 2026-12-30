// SPDX-License-Identifier: AGPL-3.0-only
#include "PluginEditor.h"
#include <BinaryData.h>
#if JUCE_MAC
 #include <objc/message.h>
 #include <objc/runtime.h>
#elif JUCE_WINDOWS
extern "C" __declspec(dllimport) int __stdcall SystemParametersInfoW(unsigned, unsigned, void*, unsigned);   // windows.h brings its own Rectangle and small
#endif
using namespace juce;

namespace {
const Colour black { 0xff000000 }, white { 0xffffffff }, skin { 0xfffff1e6 }, cheek { 0xfffa5f52 }, blue { 0xff4b8dff }, dot { 0xffff8470 };
constexpr std::array<ui::Face, 5> faces { {
    { -20, -6, 0, 18, 20, -6,   -20, -6, 0, 18, 20, -6,   66, 66, 34, 34, 34,   20, 1 },    // sad
    { 0, -20, 0, 0, 0, 20,      -18, 2, 0, 2, 18, 2,      62, 44, 53, 53, 30,   22, 0 },    // unsure
    { 0, -14, 0, 0, 0, 14,      0, -14, 0, 0, 0, 14,      54, 54, 54, 54, 28,   24, 0 },    // blank
    { 0, -22, 0, 0, 0, 22,      0, -22, 0, 0, 0, 22,      46, 46, 78, 78, 36,   30, 0 },    // smile
    { -22, 10, 0, -30, 22, 10,  -22, 10, 0, -30, 22, 10,  40, 40, 112, 40, 48,  36, 0 },    // grin
} };
float widthOf(const Font& f, const String& s) { return GlyphArrangement::getStringWidth(f, s); }
void focusRing(Graphics& g, const Component& c, Colour col) {
    if (c.hasKeyboardFocus(true)) { g.setColour(col.withAlpha(0.6f)); g.drawRoundedRectangle(c.getLocalBounds().toFloat().reduced(0.75f), 5, 1.5f); }
}
bool reducedMotion() {
#if JUCE_MAC
    auto send = [](auto target, const char* n) { return ((id (*)(decltype(target), SEL)) objc_msgSend)(target, sel_registerName(n)); };
    if (auto cls = objc_getClass("NSWorkspace"))
        if (auto ws = send((id) cls, "sharedWorkspace"))
            return ((BOOL (*)(id, SEL)) objc_msgSend)(ws, sel_registerName("accessibilityDisplayShouldReduceMotion"));
    return false;
#elif JUCE_WINDOWS
    int on = 1; return SystemParametersInfoW(0x1042 /* SPI_GETCLIENTAREAANIMATION */, 0, &on, 0) && ! on;
#else
    return false;
#endif
}
}

namespace ui {
Font font(float px, bool bold, float tracking) {
    static const auto regular = Typeface::createSystemTypefaceFor(BinaryData::MontserratRegular_ttf, (size_t) BinaryData::MontserratRegular_ttfSize);
    static const auto heavy = Typeface::createSystemTypefaceFor(BinaryData::MontserratBold_ttf, (size_t) BinaryData::MontserratBold_ttfSize);
    const auto o = FontOptions(bold ? heavy : regular);
    return Font(o.withPointHeight(px)).withExtraKerningFactor(tracking);
}

Colour ground(int face) {
    static const Colour c[] { Colour(0xffffd6cc), Colour(0xffffbbad), Colour(0xffff9f8e), Colour(0xffff8470), Colour(0xffff6a57) };
    return c[jlimit(0, 4, face)];
}

//==============================================================================
FaceKnob::FaceKnob() : shown(faces[2]), from(shown), to(shown) {
    setSliderStyle(RotaryHorizontalVerticalDrag); setTextBoxStyle(NoTextBox, true, 0, 0);
    setDoubleClickReturnValue(true, 50); setTitle("Kauns amount"); setWantsKeyboardFocus(true); setMouseCursor(MouseCursor::PointingHandCursor);
}
bool FaceKnob::hitTest(int x, int y) { return getLocalBounds().toFloat().getCentre().getDistanceFrom({ (float) x, (float) y }) <= 214; }
void FaceKnob::mouseDown(const MouseEvent& e) {
    if (! e.mods.isLeftButtonDown() || e.mods.isPopupMenu()) return;
    dragging = true; last = e.position; value = getValue(); startedDragging();
    if (auto* p = dynamic_cast<Component*>(this)) p->grabKeyboardFocus();
}
void FaceKnob::mouseDrag(const MouseEvent& e) {
    if (! dragging) return;
    const auto d = e.position - last; last = e.position;
    value = jlimit(0.0, 100.0, value + (d.x - d.y) * (e.mods.isShiftDown() ? 0.08 : 0.4));   // up or right for more
    setValue(value, sendNotificationSync);
}
void FaceKnob::mouseUp(const MouseEvent&) { if (dragging) { dragging = false; stoppedDragging(); } }
bool FaceKnob::keyPressed(const KeyPress& k) {
    const int c = k.getKeyCode();
    const double by = c == KeyPress::upKey || c == KeyPress::rightKey ? 1 : c == KeyPress::downKey || c == KeyPress::leftKey ? -1 : 0;
    if (by == 0) return false;
    startedDragging(); setValue(getValue() + by, sendNotificationSync); stoppedDragging(); return true;
}
void FaceKnob::follow(bool instantly) {
    const int f = faceFor(getValue());
    if (instantly) { face = f; shown = from = to = faces[(size_t) f]; pop = 1; start = -1; }
    else if (f != face) { face = f; from = shown; to = faces[(size_t) f]; start = 0; }        // 0: the next frame starts it
    repaint();
}
void FaceKnob::tick(double now) {
    if (start < 0) return;
    if (exactlyEqual(start, 0.0)) start = now;
    const float p = jlimit(0.0f, 1.0f, (float) ((now - start) / 0.12)), q = p - 1, e = 1 + 2.9f * q * q * q + 1.9f * q * q;
    for (size_t i = 0; i < shown.size(); ++i) shown[i] = p >= 1 ? to[i] : from[i] + (to[i] - from[i]) * e;
    pop = 1 + 0.05f * std::sin(MathConstants<float>::pi * p);
    if (p >= 1) { start = -1; pop = 1; }
    repaint();
}
void FaceKnob::paint(Graphics& g) {
    const auto c = getLocalBounds().toFloat().getCentre();
    const auto whole = AffineTransform::scale(pop).translated(c), inner = AffineTransform::scale(1.07f).translated(0, -9).followedBy(whole);
    auto ellipse = [&](float x, float y, float rx, float ry, Colour col, const AffineTransform& t) { Path p; p.addEllipse(x - rx, y - ry, 2 * rx, 2 * ry); g.setColour(col); g.fillPath(p, t); };
    ellipse(0, 0, 186, 186, skin, whole);
    const auto& m = shown;
    ellipse(-104, 30, m[17], m[17] * 0.62f, cheek, inner); ellipse(104, 30, m[17], m[17] * 0.62f, cheek, inner);
    auto stroke = [&](const Path& p, float w, Colour col, const AffineTransform& t) { g.setColour(col); g.strokePath(p, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded), t); };
    Path eyes;
    for (int i = 0; i < 2; ++i) {
        const float* e = m.data() + i * 6; const float x = i ? 62.0f : -62.0f, y = -24;
        eyes.startNewSubPath(x + e[0], y + e[1]); eyes.quadraticTo(x + e[2], y + e[3], x + e[4], y + e[5]);
    }
    stroke(eyes, 15, black, inner);
    const float yl = m[12], yr = m[13], a = m[14], b = m[15], w = m[16], tear = jmax(0.0f, m[18]);
    Path mouth; mouth.startNewSubPath(-w, yl); mouth.cubicTo(-w * 0.6f, a, w * 0.6f, a, w, yr); mouth.cubicTo(w * 0.6f, b, -w * 0.6f, b, -w, yl); mouth.closeSubPath();
    g.setColour(black); g.fillPath(mouth, inner);
    Path lips;                                                                   // two open lines: a closed flat outline would cancel itself out at the corners
    lips.startNewSubPath(-w, yl); lips.cubicTo(-w * 0.6f, a, w * 0.6f, a, w, yr); stroke(lips, 13, black, inner);
    lips.clear(); lips.startNewSubPath(w, yr); lips.cubicTo(w * 0.6f, b, -w * 0.6f, b, -w, yl); stroke(lips, 13, black, inner);
    if (tear > 0.01f) { Path t; t.startNewSubPath(62, 18); t.lineTo(62, 18.1f + tear * 22); stroke(t, tear * 16, blue, inner); }
    Path hand; hand.startNewSubPath(0, -213); hand.lineTo(0, -198);
    stroke(hand, 7, black, AffineTransform::rotation(degreesToRadians(-135.0f + 2.7f * (float) getValue())).translated(c));
    if (hasKeyboardFocus(false) && ! dragging && ! isMouseOver()) { g.setColour(black.withAlpha(0.5f)); g.drawEllipse(Rectangle<float>(380, 380).withCentre(c), 1.5f); }
}

//==============================================================================
Level::Level() { setSliderStyle(LinearHorizontal); setTextBoxStyle(NoTextBox, true, 0, 0); setDoubleClickReturnValue(true, 0); setSliderSnapsToMousePosition(false); setWantsKeyboardFocus(true); setMouseCursor(MouseCursor::PointingHandCursor); setMouseDragSensitivity(200); }
void Level::paint(Graphics& g) {
    const auto r = getLocalBounds().toFloat(); const float y = r.getCentreY(), x = 6 + (r.getWidth() - 12) * (float) valueToProportionOfLength(getValue());
    g.setColour(black); g.fillRect(0.0f, y - 1, r.getWidth(), 2.0f); g.fillEllipse(x - 6, y - 6, 12, 12); focusRing(g, *this, black);
}

void Arrow::paintButton(Graphics& g, bool over, bool down) {
    const auto r = getLocalBounds().toFloat(); const auto c = r.getCentre(); const float s = right ? 1.0f : -1.0f;
    g.setColour(down ? Colour(0xff444444) : over ? Colour(0xff222222) : black); g.fillEllipse(r);
    Path p; p.startNewSubPath(c.x - 1.5f * s, c.y - 5.5f); p.lineTo(c.x + 4 * s, c.y); p.lineTo(c.x - 1.5f * s, c.y + 5.5f);
    g.setColour(white); g.strokePath(p, PathStrokeType(2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    if (hasKeyboardFocus(true) && ! over) { g.setColour(white.withAlpha(0.7f)); g.drawEllipse(r.reduced(2.5f), 1.5f); }
}

void TextButton::paintButton(Graphics& g, bool over, bool) {
    const auto f = font(px, bold, tracking); g.setFont(f); g.setColour(colour.withMultipliedAlpha(over && ! link ? 0.7f : 1.0f));
    GlyphArrangement a; a.addLineOfText(f, getButtonText(), 0, 0);               // centred by what you see, not by the letters' side gaps
    Path ink; a.createPath(ink); const auto b = ink.getBounds();
    const float x = link ? ((float) getWidth() - widthOf(f, getButtonText())) / 2 : (float) getWidth() / 2 - b.getCentreX();
    a.draw(g, AffineTransform::translation(x, ((float) getHeight() + f.getAscent() - f.getDescent()) / 2));
    if (link) { const float w = widthOf(f, getButtonText()), y = (float) getHeight() * 0.5f + px * 0.5f + 0.8f; g.fillRect(((float) getWidth() - w) / 2, y, w, over ? 1.4f : 0.9f); }
    if (! isMouseOver()) focusRing(g, *this, colour);
}

//==============================================================================
Pill::Pill() {
    setInterceptsMouseClicks(false, true); act.colour = white; act.setMouseCursor(MouseCursor::PointingHandCursor); close.setMouseCursor(MouseCursor::PointingHandCursor);
    addAndMakeVisible(act); addAndMakeVisible(close); act.onClick = [this] { NullCheckedInvocation::invoke(onAction); }; close.onClick = [this] { NullCheckedInvocation::invoke(onClose); };
}
void Pill::set(const String& message, const String& action, const String& closeTitle) {
    text = message; setVisible(text.isNotEmpty()); if (text.isEmpty()) return;
    const float tw = widthOf(font(11.5f, true), text), aw = action.isEmpty() ? 0 : widthOf(font(11.5f), action);
    const int w = 2 * roundToInt((56 + tw + (aw > 0 ? 8 + aw : 0)) / 2);        // even, so it can sit exactly on the centre line
    setBounds(W / 2 - w / 2, 43, w, 26); setTitle(text);
    act.setVisible(aw > 0); act.setButtonText(action); act.setTitle(action); act.setBounds(roundToInt(28 + tw + 8) - 2, 0, roundToInt(aw) + 4, 26);
    close.setTitle(closeTitle); close.setBounds(w - 28, 0, 28, 26); repaint();
}
Rectangle<float> Pill::textArea() const { return Rectangle<float>(28, 0, (float) getWidth() - 56, 26) + getPosition().toFloat(); }
void Pill::paint(Graphics& g) {
    g.setColour(black); g.fillRoundedRectangle(getLocalBounds().toFloat(), 13); g.setColour(dot); g.fillEllipse(11, 10, 6, 6);
    g.setColour(white); g.setFont(font(11.5f, true)); g.drawText(text, Rectangle<float>(28, 0, (float) getWidth(), 26), Justification::centredLeft, false);
}
void Pill::Close::paintButton(Graphics& g, bool over, bool) {
    Path p; p.startNewSubPath(11, 10); p.lineTo(17, 16); p.startNewSubPath(17, 10); p.lineTo(11, 16);
    g.setColour(white); g.strokePath(p, PathStrokeType(over ? 2.0f : 1.5f, PathStrokeType::curved, PathStrokeType::rounded)); if (! over) focusRing(g, *this, white);
}

//==============================================================================
class PresetList::Row final : public Button {
public:
    Row(String n, String h) : Button(n), hint(std::move(h)) {}
    void paintButton(Graphics& g, bool over, bool) override {
        const auto r = getLocalBounds().toFloat().reduced(0, 2); const bool on = getToggleState();
        if (on || over) { g.setColour(on ? black : black.withAlpha(0.08f)); g.fillRoundedRectangle(r, r.getHeight() / 2); }
        g.setColour(on ? white : black); g.setFont(font(17, true, -0.015f)); g.drawText(getName(), r.withHeight(26).translated(0, 3), Justification::centred, false);
        g.setFont(font(12.5f)); g.drawText(hint, r.withHeight(18).translated(0, 26), Justification::centred, false);
        if (! over) focusRing(g, *this, black);
    }
private:
    String hint;
};
PresetList::PresetList() {
    setTitle("Presets"); setWantsKeyboardFocus(true); addAndMakeVisible(view); view.setViewedComponent(&rows, false); view.setScrollBarsShown(false, false, true, false);
    rows.setInterceptsMouseClicks(false, true); view.setInterceptsMouseClicks(false, true);
    for (size_t i = 0; i < kPresets.size(); ++i) {
        auto* b = buttons.add(new Row(String::fromUTF8(kPresets[i].name), String::fromUTF8(kPresets[i].hint)));
        b->onClick = [this, i] { setVisible(false); NullCheckedInvocation::invoke(onPick, (int) i); }; rows.addAndMakeVisible(b);
    }
}
void PresetList::open(int selected, Colour c) {
    back = c; const int rowH = 55, all = rowH * buttons.size(), room = 552, h = jmin(all, room);
    view.setBounds(100, 84 + (room - h) / 2, 400, h); rows.setSize(400, all);
    for (int i = 0; i < buttons.size(); ++i) { buttons[i]->setBounds(0, i * rowH, 400, rowH); buttons[i]->setToggleState(i == selected, dontSendNotification); }
    view.setViewPosition(0, jmax(0, selected * rowH - (h - rowH) / 2)); setVisible(true); if (isShowing()) grabKeyboardFocus();
}
bool PresetList::keyPressed(const KeyPress& k) { if (k != KeyPress::escapeKey) return false; setVisible(false); return true; }
} // namespace ui

//==============================================================================
VoiceEditor::VoiceEditor(VoiceProcessor& p)
    : AudioProcessorEditor(p), proc(p), faceA(p.params, "blend", face), inputA(p.params, "input", input), outputA(p.params, "output", output),
      presetA(*p.params.getParameter("preset"), [this](float v) {
          preset = jlimit(0, (int) kPresets.size() - 1, roundToInt(v)); name.setButtonText(String::fromUTF8(kPresets[(size_t) preset].name));
          name.setTitle(name.getButtonText() + ", show all presets"); root.repaint();
      }) {
    calm = [] { return reducedMotion(); };
    setOpaque(true); addAndMakeVisible(root); root.setBounds(0, 0, ui::W, ui::H); root.setInterceptsMouseClicks(false, true);
    root.addAndMakeVisible(face); face.setBounds(80, 86, 440, 440);              // room around the disc for the pointer
    root.addAndMakeVisible(title); title.setBounds(47, 42, roundToInt(widthOf(ui::font(17, true, -0.01f), "Kauns")) + 1, 28); title.setTitle("Version and update checks");
    root.addAndMakeVisible(name); name.setBounds(100, 540, 400, 42);
    root.addAndMakeVisible(previous); previous.setBounds(48, 553, 44, 44); root.addAndMakeVisible(next); next.setBounds(508, 553, 44, 44);
    const auto small = ui::font(13); const int in = roundToInt(widthOf(small, "Input")), out = roundToInt(widthOf(small, "Output"));
    root.addAndMakeVisible(input); input.setBounds(48 + in + 12, 652, 88, 24); input.setTitle("Input"); root.addAndMakeVisible(output); output.setBounds(552 - out - 12 - 88, 652, 88, 24); output.setTitle("Output");
    root.addChildComponent(list); list.setBounds(root.getLocalBounds()); root.addChildComponent(pill);
    for (Button* b : std::initializer_list<Button*> { &title, &name, &previous, &next }) b->setMouseCursor(MouseCursor::PointingHandCursor);

    face.onValueChange = [this] { const auto was = root.getProperties()["face"]; const int now = ui::faceFor(face.getValue()); if (! was.equals(now)) root.getProperties().set("face", now); face.follow(calm()); root.repaint(); };
    input.onValueChange = [this] { levelMoved(input, "In"); }; output.onValueChange = [this] { levelMoved(output, "Out"); };
    input.onDragEnd = output.onDragEnd = [this] { levelText = {}; root.repaint(); };
    previous.onClick = [this] { step(-1); }; next.onClick = [this] { step(1); }; name.onClick = [this] { showList(); };
    list.onPick = [this](int i) { presetA.setValueAsCompleteGesture((float) i); };
    title.onClick = [this] { about = ! about; refreshPill(); };
    pill.onAction = [this] { if (about) updates->setEnabled(! updates->enabled()); else updates->openPage(); refreshPill(); };
    pill.onClose = [this] { if (about) about = false; else updates->dismiss(); refreshPill(); };
    presetA.sendInitialUpdate(); face.follow(true); levelText = {};
    updates->windowOpened(); refreshPill();

    const int w = proc.windowWidth.load();                                       // read first: the limits below already resize the window
    getConstrainer()->setFixedAspectRatio((double) ui::W / ui::H); setResizable(true, true); setResizeLimits(420, 504, 1200, 1440);
    if (resizableCorner != nullptr) resizableCorner->setAlpha(0.3f);
    setSize(w, roundToInt((double) w * ui::H / ui::W));
    vblank = VBlankAttachment(this, [this](double now) { frame(now); });
}
void VoiceEditor::frame(double now) { face.tick(now); if (seenChange != updates->change) refreshPill(); }
void VoiceEditor::showAbout() { about = true; refreshPill(); }
void VoiceEditor::showList() { about = false; refreshPill(); list.open(preset, ui::ground(ui::faceFor(face.getValue()))); }
void VoiceEditor::step(int by) { const int n = (int) kPresets.size(); presetA.setValueAsCompleteGesture((float) ((preset + by + n) % n)); }
void VoiceEditor::levelMoved(Slider& s, const char* label) {
    if (s.isMouseButtonDown()) levelText = String(label) + " " + (s.getValue() > 0 ? "+" : "") + String(s.getValue(), 1) + " dB";
    root.repaint();
}
void VoiceEditor::refreshPill() {
    seenChange = updates->change;
    if (about) {
        if (! updates->available()) pill.set("Version " KAUNS_VERSION, {}, "Close");
        else if (updates->enabled()) pill.set("Version " KAUNS_VERSION, "Turn off update checks", "Close");
        else pill.set("Update checks are off", "Turn on", "Close");
    } else if (const auto v = updates->notice(); v.isNotEmpty()) pill.set("Kauns " + v + " is out", "Download", "Skip this version");
    else pill.set({}, {}, {});
}
void VoiceEditor::paint(Graphics& g) { g.fillAll(ui::ground(ui::faceFor(face.getValue()))); }
void VoiceEditor::draw(Graphics& g) {
    g.fillAll(ui::ground(ui::faceFor(face.getValue()))); g.setColour(black);
    auto text = [&](const String& s, float px, bool bold, float track, Rectangle<float> r, Justification j) { g.setFont(ui::font(px, bold, track)); g.drawText(s, r, j, false); };
    text(String(roundToInt(face.getValue())), 17, true, -0.01f, { 452, 42, 100, 28 }, Justification::centredRight);
    text(String::fromUTF8(kPresets[(size_t) preset].hint), 14, false, 0, { 92, 582, 416, 20 }, Justification::centred);
    text("Input", 13, false, 0, { 46.5f, 652, 60, 24 }, Justification::centredLeft); text("Output", 13, false, 0, { 492, 652, 60, 24 }, Justification::centredRight);
    text(levelText.isNotEmpty() ? levelText : String(preset + 1) + " of " + String(kPresets.size()), 13, false, 0, { 240, 652, 120, 24 }, Justification::centred);
}
void VoiceEditor::resized() { root.setTransform(AffineTransform::scale((float) getWidth() / ui::W)); if (getWidth() >= 420) proc.windowWidth = getWidth(); }
