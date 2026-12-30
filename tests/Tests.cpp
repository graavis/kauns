// SPDX-License-Identifier: AGPL-3.0-only
// Tests [folder] : checks the processor and window without a DAW, and saves pictures of the window.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>
#include <iostream>
#include <sstream>
using namespace juce;
static int fails = 0;
static void check(bool ok, const String& what) { std::cout << (ok ? "ok   " : "FAIL ") << what << std::endl; fails += ! ok; }

struct Host : AudioPlayHead {
    double bpm = 120;
    Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm(bpm); return i; }
};
static void setParam(VoiceProcessor& p, const char* id, float v) { auto* q = p.params.getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); }

// Voice-like test signal: bursts of harmonics with gaps
static float voiceAt(double t) {
    const double g = std::fmod(t, 0.8) < 0.45 ? std::sin(MathConstants<double>::pi * std::fmod(t, 0.8) / 0.45) : 0;
    double s = 0; for (int h = 1; h < 20; ++h) s += std::sin(MathConstants<double>::twoPi * 180 * h * t) / h;
    return (float) (0.2 * g * s);
}
static AudioBuffer<float> run(VoiceProcessor& p, Host& host, double sr, int block, double secs, int outs, const std::function<void(double)>& on = {}, bool impulse = false) {
    p.setPlayHead(&host); p.setRateAndBufferSizeDetails(sr, block); p.prepareToPlay(sr, block);
    const int n = (int) (secs * sr); AudioBuffer<float> out(outs, n); MidiBuffer midi;
    for (int pos = 0; pos < n;) {
        const int m = jmin(block, n - pos);
        if (on) on(pos / sr);
        AudioBuffer<float> b(jmax(p.getMainBusNumInputChannels(), outs), m); b.clear();
        for (int c = 0; c < p.getMainBusNumInputChannels(); ++c) for (int i = 0; i < m; ++i) b.setSample(c, i, impulse ? (pos + i == 0 ? 0.5f : 0.0f) : voiceAt((pos + i) / sr));
        p.processBlock(b, midi);
        for (int c = 0; c < outs; ++c) out.copyFrom(c, pos, b, c, 0, m);
        pos += m;
    }
    return out;
}
static bool finite(const AudioBuffer<float>& b) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite(b.getSample(c, i)) || std::abs(b.getSample(c, i)) > 8) return false; return true; }
static float maxStep(const AudioBuffer<float>& b, int from, int to) { float m = 0; for (int i = from + 1; i < to; ++i) m = jmax(m, std::abs(b.getSample(0, i) - b.getSample(0, i - 1))); return m; }
static int echoAt(const AudioBuffer<float>& b, double sr, double lo, double hi) { int k = (int) (lo * sr); for (int i = k; i < (int) (hi * sr); ++i) if (std::abs(b.getSample(0, i) + b.getSample(1, i)) > std::abs(b.getSample(0, k) + b.getSample(1, k))) k = i; return k; }

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui; Host host;
    { // plugin output = the tuned chain, sample for sample
        for (int i = 0; i < (int) kPresets.size(); ++i) {
            VoiceProcessor p; setParam(p, "preset", (float) i);
            auto out = run(p, host, 44100, 512, 4, 2);
            int size = 0; const char* d = BinaryData::getNamedResource(kPresets[(size_t) i].resource, size);
            voice::Preset pr; std::istringstream t(std::string(d ? d : "", (size_t) size)); const bool read = d && voice::readPreset(t, pr);
            voice::VoiceChain c; c.prepare(44100, pr, 120); c.setBlend(0.5); double worst = 0;
            for (int s = 0; s < out.getNumSamples(); ++s) { double l = voiceAt(s / 44100.0), r = l; c.process(l, r); worst = jmax(worst, std::abs(l - out.getSample(0, s)), std::abs(r - out.getSample(1, s))); }
            check(read && worst < 1e-5, String("preset ") + kPresets[(size_t) i].resource + " matches the tuned chain, worst difference " + String(worst, 8));
        }
    }
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int block : { 1, 64, 1000 }) {
        if (block == 1 && sr > 50000) continue;
        VoiceProcessor p; auto o = run(p, host, sr, block, 1.5, 2); check(finite(o) && o.getMagnitude(0, o.getNumSamples()) > 0.05f, "runs at " + String(sr) + " Hz, block " + String(block));
    }
    for (double bpm : { 129.0, 60.0 }) { // echo lands on the beat
        VoiceProcessor p; setParam(p, "blend", 100); host.bpm = bpm; const double sr = 48000, beat = 60 / bpm;
        auto o = run(p, host, sr, 256, beat + 0.3, 2, {}, true); const double ms = 1000 * echoAt(o, sr, beat - 0.05, beat + 0.05) / sr;
        check(std::abs(ms - 1000 * beat) < 2, "echo at " + String(ms, 1) + " ms for " + String(bpm) + " BPM");
    }
    { // changing things while playing must not click
        host.bpm = 120; VoiceProcessor a; auto ref = run(a, host, 48000, 128, 3, 2); const float base = maxStep(ref, 0, ref.getNumSamples());
        VoiceProcessor b; auto o = run(b, host, 48000, 128, 3, 2, [&](double t) { host.bpm = t < 1 ? 120 : 87; });
        check(maxStep(o, 0, o.getNumSamples()) < base * 1.2f, "tempo change is smooth");
        host.bpm = 120; float worst = 0;
        for (int i = 0; i < (int) kPresets.size(); ++i) { VoiceProcessor q; setParam(q, "preset", (float) i); auto z = run(q, host, 48000, 128, 3, 2); worst = jmax(worst, maxStep(z, 0, z.getNumSamples())); }
        VoiceProcessor c; auto s = run(c, host, 48000, 128, 3, 2, [&](double t) { setParam(c, "preset", (float) ((int) (t * 7) % (int) kPresets.size())); });
        check(finite(s) && maxStep(s, 0, s.getNumSamples()) < worst * 1.3f, "preset switching is smooth, biggest step " + String(maxStep(s, 0, s.getNumSamples()), 3) + " vs " + String(worst, 3) + " when not switching");
    }
    { // doubler: one side a little sharp, the other a little flat
        voice::Preset pr; pr.doubleDb = 0; pr.doubleCents = 10; pr.doubleMs = 20; const double sr = 48000, f = 1000;
        voice::Doubler d; d.prepare(sr, pr); double turn[2] {}, last[2] {}; const int n = (int) (sr * 20); double re[2] {}, im[2] {}, cents[2];
        for (int i = 0; i < n; ++i) {
            const double x = std::sin(MathConstants<double>::twoPi * f * i / sr); double l = x, r = x; d.process(l, r);
            // take the other side's quarter out again, so each side is one voice
            const double a = l - x, b = r - x, v[2] { (a - 0.25 * b) / 0.9375, (b - 0.25 * a) / 0.9375 };
            for (int c = 0; c < 2; ++c) {
                re[c] += 0.002 * (v[c] * std::cos(MathConstants<double>::twoPi * f * i / sr) - re[c]); im[c] += 0.002 * (v[c] * std::sin(MathConstants<double>::twoPi * f * i / sr) - im[c]);
                const double ph = std::atan2(re[c], im[c]); if (i > sr) turn[c] += std::remainder(ph - last[c], MathConstants<double>::twoPi); last[c] = ph;
            }
        }
        for (int c = 0; c < 2; ++c) cents[c] = 1200 * std::log2(1 + turn[c] / (MathConstants<double>::twoPi * f * 19));
        check(std::abs(cents[0] - 10) < 4 && std::abs(cents[1] + 10) < 4, "doubler voices are " + String(cents[0], 1) + " and " + String(cents[1], 1) + " cents off");
    }
    { // effects that are off leave the signal alone
        voice::Preset pr; voice::LoFi a; voice::Doubler b; voice::Chorus c; a.prepare(48000, pr); b.prepare(48000, pr); c.prepare(48000, pr); bool same = true;
        for (int i = 0; i < 48000; ++i) { const double x = voiceAt(i / 48000.0); double l = x, r = -x; a.process(l, r); b.process(l, r); c.process(l, r); same = same && l == x && r == -x; }
        check(same, "doubler, chorus and lo-fi change nothing when off");
    }
    for (int outs : { 1, 2 }) {
        VoiceProcessor p; AudioProcessor::BusesLayout l; l.inputBuses.add(AudioChannelSet::mono()); l.outputBuses.add(AudioChannelSet::canonicalChannelSet(outs));
        check(p.setBusesLayout(l), "accepts mono in, " + String(outs) + " out"); check(finite(run(p, host, 48000, 256, 1, outs)), "  and runs");
    }
    { VoiceProcessor a, b; setParam(a, "preset", 3); setParam(a, "blend", 73); setParam(a, "input", -6); MemoryBlock m; a.getStateInformation(m); b.setStateInformation(m.getData(), (int) m.getSize());
      check(std::abs(*b.params.getRawParameterValue("blend") - 73) < 0.11f && (int) *b.params.getRawParameterValue("preset") == 3 && std::abs(*b.params.getRawParameterValue("input") + 6) < 0.11f, "project save and reload keeps settings"); }
    { VoiceProcessor p; const auto t0 = Time::getMillisecondCounterHiRes(); run(p, host, 48000, 256, 20, 2); std::cout << "info CPU load " << (Time::getMillisecondCounterHiRes() - t0) / 200 << "% of one core at 48 kHz" << std::endl; }
    { VoiceProcessor a, b; a.windowWidth = 900; MemoryBlock m; a.getStateInformation(m); b.setStateInformation(m.getData(), (int) m.getSize()); std::unique_ptr<AudioProcessorEditor> e(b.createEditor()); check(e->getWidth() == 900 && e->getHeight() == 1080, "window size is remembered"); }
    { // the window: pictures of every face, both boxes and the list, and measured centring
        VoiceProcessor p; std::unique_ptr<AudioProcessorEditor> made(p.createEditor()); auto& e = dynamic_cast<VoiceEditor&>(*made);
        const File dir = argc > 1 ? File::getCurrentWorkingDirectory().getChildFile(argv[1]) : File();
        auto shot = [&](const String& n) { const auto img = e.createComponentSnapshot(e.getLocalBounds(), true, 2.0f); if (argc > 1) { dir.createDirectory(); auto f = dir.getChildFile(n + ".png"); f.deleteFile(); FileOutputStream os(f); PNGImageFormat().writeImageToStream(img, os); } return img; };
        // ink bounds of everything unlike the background inside an area, in grid units
        auto ink = [&](const Image& img, Rectangle<int> a) { const auto bg = img.getPixelAt(4, 4); int l = 9999, r = -1; for (int y = a.getY() * 2; y < a.getBottom() * 2; ++y) for (int x = a.getX() * 2; x < a.getRight() * 2; ++x) if (const auto c = img.getPixelAt(x, y); std::abs(c.getRed() - bg.getRed()) + std::abs(c.getGreen() - bg.getGreen()) + std::abs(c.getBlue() - bg.getBlue()) > 90) { l = jmin(l, x); r = jmax(r, x + 1); } return Range<float>((float) l / 2, (float) r / 2); };
        auto centred = [&](Range<float> r) { return r.getLength() > 0 && std::abs((r.getStart() + r.getEnd()) / 2 - 300) <= 1.0f; };
        double now = 1; auto settle = [&] { for (int i = 0; i < 20; ++i) e.frame(now += 0.016); };
        bool names = true, notes = true, rows = true, margins = true, arrows = true;
        for (int i = 0; i < (int) kPresets.size(); ++i) {
            setParam(p, "preset", (float) i); setParam(p, "blend", (float) (i % 5) * 20 + 10); settle(); const auto img = shot("face-" + String(i + 1));
            const auto n = ink(img, { 94, 540, 412, 42 }); names = names && centred(n); arrows = arrows && n.getStart() > 116 && n.getEnd() < 484;
            notes = notes && centred(ink(img, { 94, 582, 412, 20 })); rows = rows && centred(ink(img, { 240, 652, 120, 24 }));
            for (auto y : { 42, 553, 652 }) { const auto r = ink(img, { 0, y, 600, 28 }); margins = margins && std::abs(r.getStart() - 48) <= 2 && std::abs(r.getEnd() - 552) <= 2; }
        }
        check(names && notes && rows, "preset name, description and count sit on the centre line"); check(arrows, "preset names stay clear of the arrows"); check(margins, "48 px margins on the top, preset and bottom rows");
        e.calm = [] { return false; };                          // whatever this computer is set to
        setParam(p, "blend", 50); settle(); shot("plain"); setParam(p, "blend", 70); e.frame(now += 0.016); e.frame(now += 0.05); const auto mid = shot("snap-midway"); e.frame(now += 0.08); const auto done = shot("snap-done"); settle(); const auto later = shot("snap-later");
        auto same = [](const Image& a, const Image& b) { for (int y = 0; y < a.getHeight(); y += 3) for (int x = 0; x < a.getWidth(); x += 3) if (a.getPixelAt(x, y) != b.getPixelAt(x, y)) return false; return true; };
        check(! same(mid, done) && same(done, later), "the face finishes its snap in 120 ms and then holds still");
        e.calm = [] { return true; }; setParam(p, "blend", 50); const auto still = e.createComponentSnapshot(e.getLocalBounds()); settle(); check(same(still, e.createComponentSnapshot(e.getLocalBounds())), "with reduced motion the face switches at once"); e.calm = [] { return false; };
        setParam(p, "blend", 65); e.frame(now += 0.016); const auto a65 = e.createComponentSnapshot({ 180, 150, 240, 300 }); setParam(p, "blend", 78); e.frame(now += 0.016); check(same(a65, e.createComponentSnapshot({ 180, 150, 240, 300 })), "it doesn't morph between switches");
        e.showAbout(); shot("about"); check(std::abs(e.pill.getBounds().toFloat().getCentreX() - 300) < 0.01f && std::abs(e.pill.textArea().getCentreX() - 300) < 0.01f, "version box is centred");
        e.showList(); shot("list");
        auto weight = [](bool bold) { Image img(Image::ARGB, 800, 80, true); { Graphics g(img); g.setColour(Colours::white); g.setFont(ui::font(40, bold)); g.drawText("Whispers in the Dark", img.getBounds(), Justification::centred, false); } double a = 0; for (int y = 0; y < 80; ++y) for (int x = 0; x < 800; ++x) a += img.getPixelAt(x, y).getAlpha() / 255.0; return a; };
        const double heavy = weight(true) / weight(false); check(heavy > 1.25, "bold text is bold, " + String(heavy, 2) + " times the ink");
    }
    std::cout << (fails ? "FAILED: " : "all passed: ") << fails << " failures" << std::endl; return fails ? 1 : 0;
}
