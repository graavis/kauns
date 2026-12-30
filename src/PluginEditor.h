// SPDX-License-Identifier: AGPL-3.0-only
// The window, drawn on a 600 x 720 grid and scaled as a whole. Side margins 48, everything centred on x = 300.
#pragma once
#include "PluginProcessor.h"
#include "Updates.h"
#include <array>

namespace ui {
constexpr int W = 600, H = 720;
juce::Font font(float px, bool bold = false, float tracking = 0);
inline int faceFor(double v) { return juce::jlimit(0, 4, (int) (v / 20)); }
juce::Colour ground(int face);
using Face = std::array<float, 19>;   // eyes (6 + 6), mouth (5), cheek size, tear

// The big knob: a face that snaps between five shapes
class FaceKnob final : public juce::Slider {
public:
    FaceKnob();
    void paint(juce::Graphics&) override;
    bool hitTest(int, int) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void tick(double now);                      // seconds
    void follow(bool instantly);                // aim at the face for the current value
private:
    Face shown, from, to;
    int face = 2;
    double start = -1, value = 0;
    float pop = 1;
    bool dragging = false;
    juce::Point<float> last;
};

// A 2 px line with a round thumb
class Level final : public juce::Slider {
public:
    Level();
    void paint(juce::Graphics&) override;
};

class Arrow final : public juce::Button {
public:
    explicit Arrow(bool next) : Button(next ? "Next preset" : "Previous preset"), right(next) {}
    void paintButton(juce::Graphics&, bool, bool) override;
private:
    bool right;
};

class TextButton final : public juce::Button {
public:
    TextButton(const juce::String& name, float size, bool isBold, float track, bool isLink = false) : Button(name), px(size), tracking(track), bold(isBold), link(isLink) {}
    void paintButton(juce::Graphics&, bool, bool) override;
    juce::Colour colour = juce::Colours::black;
private:
    float px, tracking; bool bold, link;
};

// Black pill, top centre: new version, or version and the switch for update checks
class Pill final : public juce::Component {
public:
    Pill();
    void set(const juce::String& message, const juce::String& action, const juce::String& closeTitle);   // empty message hides it
    void paint(juce::Graphics&) override;
    std::function<void()> onAction, onClose;
    juce::Rectangle<float> textArea() const;    // message and action together, for the tests
private:
    struct Close final : juce::Button { Close() : Button("Close") {} void paintButton(juce::Graphics&, bool, bool) override; } close;
    TextButton act { "Action", 11.5f, false, 0, true };
    juce::String text;
};

// All presets, opened by clicking the name
class PresetList final : public juce::Component {
public:
    PresetList();
    void open(int selected, juce::Colour ground);
    void paint(juce::Graphics& g) override { g.fillAll(back); }
    void mouseUp(const juce::MouseEvent&) override { setVisible(false); }
    bool keyPressed(const juce::KeyPress&) override;
    std::function<void(int)> onPick;
private:
    class Row;
    juce::Viewport view;
    juce::Component rows;
    juce::OwnedArray<juce::Button> buttons;
    juce::Colour back;
};
} // namespace ui

class VoiceEditor final : public juce::AudioProcessorEditor {
public:
    explicit VoiceEditor(VoiceProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void frame(double now);
    std::function<bool()> calm;                               // the system asks for less motion
    void showAbout();
    void showList();
    ui::Pill pill;
private:
    struct Root final : juce::Component { explicit Root(VoiceEditor& e) : ed(e) {} void paint(juce::Graphics& g) override { ed.draw(g); } VoiceEditor& ed; } root { *this };
    void draw(juce::Graphics&);
    void step(int by);
    void refreshPill();
    void levelMoved(juce::Slider&, const char* name);
    VoiceProcessor& proc;
    ui::FaceKnob face;
    ui::Level input, output;
    ui::Arrow previous { false }, next { true };
    ui::TextButton title { "Kauns", 17, true, -0.01f }, name { "Preset", 26, true, -0.025f };
    ui::PresetList list;
    using Attach = juce::AudioProcessorValueTreeState::SliderAttachment;
    Attach faceA, inputA, outputA;
    juce::ParameterAttachment presetA;
    juce::SharedResourcePointer<updates::Checker> updates;   // one for all windows in this app
    int preset = 0, seenChange = -1;
    bool about = false;
    juce::String levelText;
    juce::VBlankAttachment vblank;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoiceEditor)
};
