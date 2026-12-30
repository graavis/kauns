// One-knob vocal chain: EQ -> compressor -> saturation -> EQ -> lo-fi -> doubler -> chorus -> reverb + tempo-synced echo. Header only, no dependencies.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace voice {
constexpr double kPi = 3.14159265358979323846;

struct Biquad {
    enum Type { Peak, LowShelf, HighShelf, HighPass, LowPass };
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(Type t, double fs, double f, double q, double db = 0) {
        f = std::min(f, fs * 0.475);
        const double A = std::pow(10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos(w),
                     al = std::sin(w) / (2 * q), r = 2 * std::sqrt(A) * al;
        double a0 = 1;
        switch (t) {
            case Peak: b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A;
                a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
            case LowShelf: b0 = A * ((A + 1) - (A - 1) * c + r); b1 = 2 * A * ((A - 1) - (A + 1) * c);
                b2 = A * ((A + 1) - (A - 1) * c - r); a0 = (A + 1) + (A - 1) * c + r;
                a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - r; break;
            case HighShelf: b0 = A * ((A + 1) + (A - 1) * c + r); b1 = -2 * A * ((A - 1) + (A + 1) * c);
                b2 = A * ((A + 1) + (A - 1) * c - r); a0 = (A + 1) - (A - 1) * c + r;
                a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - r; break;
            case HighPass: b0 = b2 = (1 + c) / 2; b1 = -(1 + c); a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
            case LowPass: b0 = b2 = (1 - c) / 2; b1 = 1 - c; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
        }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    double operator()(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

struct DelayLine {
    std::vector<double> buf;
    size_t pos = 0;
    void init(size_t n) { buf.assign(n + 2, 0.0); pos = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0); pos = 0; }
    double read(double d) const {
        const size_t n = buf.size(), i = (size_t) d;
        const double f = d - (double) i;
        return buf[(pos + n - i) % n] * (1 - f) + buf[(pos + n - i - 1) % n] * f;
    }
    void write(double x) { buf[pos] = x; pos = (pos + 1) % buf.size(); }
};

struct Band { Biquad::Type type; double freq, q, db; };

struct Preset {
    std::vector<Band> preEq, postEq;                            // tone before / after the dynamics
    double thresholdDb = 0, ratio = 1, kneeDb = 6, attackMs = 5, releaseMs = 80;
    double drive = 0.01, bias = 0, outputDb = 0, ceiling = 1;                // drive -> 0 is clean
    std::vector<Band> verbEq;                                   // tone of the reverb send
    double verbDb = -120, verbSeconds = 1, verbDampHz = 10000, preDelayMs = 10;
    // Off by default. An effect that is off is skipped, so it can't change a preset that doesn't use it.
    double lofiHz = 0, lofiBits = 16;                           // lofiHz: rate of the bad converter, 0 = off
    double doubleDb = -120, doubleCents = 9, doubleMs = 22;     // two extra voices, one left and one right
    double chorusMix = 0, chorusHz = 0.6, chorusMs = 3;         // 0 = off
    double echoDb = -120, echoFeedback = 0.5, echoBeats = 1, echoLowCut = 150, echoHighCut = 12000;
};

class EqChain {
public:
    void set(const std::vector<Band>& bands, double fs) {
        f.assign(bands.size(), {});
        for (size_t i = 0; i < bands.size(); ++i) f[i].set(bands[i].type, fs, bands[i].freq, bands[i].q, bands[i].db);
    }
    double operator()(double x) { for (auto& b : f) x = b(x); return x; }
    void reset() { for (auto& b : f) b.reset(); }
private:
    std::vector<Biquad> f;
};

// Second-order all-pass. A fixed set of these gives dry and wet the same phase, so the knob mixes cleanly.
struct AllPass {
    Biquad b;
    void set(double fs, double hz) {
        const double w = 2 * kPi * std::min(hz, fs * 0.475) / fs, al = std::sin(w) / std::sqrt(2.0), a0 = 1 + al;
        b.b0 = b.a2 = (1 - al) / a0; b.b1 = b.a1 = -2 * std::cos(w) / a0; b.b2 = 1;
    }
    double operator()(double x) { return b(x); }
    void reset() { b.reset(); }
};

// Everything before the reverb and echo. Stereo-linked gain reduction.
class Tone {
public:
    void prepare(double fs, const Preset& p) {
        for (int c = 0; c < 2; ++c) { pre[c].set(p.preEq, fs); post[c].set(p.postEq, fs); }
        thr = p.thresholdDb; slope = 1 / p.ratio - 1; knee = std::max(0.1, p.kneeDb);
        att = std::exp(-1 / (p.attackMs * 0.001 * fs)); rel = std::exp(-1 / (p.releaseMs * 0.001 * fs));
        drive = std::max(1e-4, p.drive); bias = p.bias;
        ceil = p.ceiling; lim = 1; limRel = 1 - std::exp(-1 / (0.05 * fs));
        t0 = std::tanh(bias); norm = 1 / (drive * (1 - t0 * t0));
        out = std::pow(10.0, p.outputDb / 20); env = 0;
    }
    void process(double& l, double& r) {
        l = pre[0](l); r = pre[1](r);
        const double pk = std::max(std::abs(l), std::abs(r));
        env = pk + (env - pk) * (pk > env ? att : rel);
        const double over = 20 * std::log10(env + 1e-9) - thr;
        double gr = 0;
        if (over > knee / 2) gr = slope * over;
        else if (over > -knee / 2) gr = slope * (over + knee / 2) * (over + knee / 2) / (2 * knee);
        const double g = gr == 0 ? 1.0 : std::pow(10.0, gr / 20);
        l = post[0](shape(l * g)) * out; r = post[1](shape(r * g)) * out;
        // fast limiter: catches loud word starts the compressor is too slow for
        const double top = std::max(std::abs(l), std::abs(r));
        lim += (1 - lim) * limRel;
        if (top * lim > ceil) lim = ceil / top;
        l *= lim; r *= lim;
    }
    void reset() { for (int c = 0; c < 2; ++c) { pre[c].reset(); post[c].reset(); } env = 0; lim = 1; }
private:
    double shape(double x) const { return (std::tanh(drive * x + bias) - t0) * norm; }
    EqChain pre[2], post[2];
    double thr = 0, slope = 0, knee = 6, att = 0, rel = 0, drive = 1, bias = 0, t0 = 0, norm = 1, out = 1, env = 0, ceil = 1, lim = 1, limRel = 0;
};

// Cheap speaker: too few samples and too few steps. The narrow band comes from the preset's own EQ.
class LoFi {
public:
    void prepare(double fs, const Preset& p) { on = p.lofiHz > 0; inc = std::min(1.0, p.lofiHz / fs); steps = std::pow(2.0, p.lofiBits - 1); lpf[0].set(Biquad::LowPass, fs, 9000, 0.7); lpf[1] = lpf[0]; reset(); }
    void reset() { phase = 1; held[0] = held[1] = 0; for (auto& f : lpf) f.reset(); }
    void process(double& l, double& r) {
        if (! on) return;
        if ((phase += inc) >= 1) { phase -= 1; held[0] = std::round(l * steps) / steps; held[1] = std::round(r * steps) / steps; }
        l = lpf[0](held[0]); r = lpf[1](held[1]);
    }
private:
    bool on = false; double inc = 1, steps = 1, phase = 1, held[2] {}; Biquad lpf[2];
};

// Two more takes of the same voice: late, a few cents off and slowly drifting, one on each side.
class Doubler {
public:
    void prepare(double fs, const Preset& p) {
        on = p.doubleDb > -100; gain = std::pow(10.0, p.doubleDb / 20); rate = fs; window = 0.06 * fs; line.init((size_t) (0.3 * fs));
        for (int v = 0; v < 2; ++v) {
            base[v] = (v ? 1.45 : 1.0) * p.doubleMs * 0.001 * fs; drift[v] = 2 * kPi * (v ? 0.31 : 0.23) / fs;
            step[v] = (1 - std::pow(2.0, (v ? -1 : 1) * p.doubleCents / 1200)) / window; hp[v].set(Biquad::HighPass, fs, 160, 0.707);
        }
        reset();
    }
    void reset() { line.clear(); for (int v = 0; v < 2; ++v) { at[v] = 0.25 + 0.3 * v; lfo[v] = v; hp[v].reset(); } }
    void process(double& l, double& r) {
        if (! on) return;
        line.write(0.5 * (l + r)); double out[2];
        for (int v = 0; v < 2; ++v) {
            at[v] += step[v]; at[v] -= std::floor(at[v]); lfo[v] = std::fmod(lfo[v] + drift[v], 2 * kPi);
            const double b = base[v] + 0.0012 * rate * std::sin(lfo[v]), q = at[v] < 0.5 ? at[v] + 0.5 : at[v] - 0.5, w = std::sin(kPi * at[v]);
            out[v] = hp[v](w * w * line.read(b + at[v] * window) + (1 - w * w) * line.read(b + q * window));
        }
        l += gain * (out[0] + 0.25 * out[1]); r += gain * (out[1] + 0.25 * out[0]);
    }
private:
    bool on = false; double gain = 0, rate = 44100, window = 1, base[2] {}, step[2] {}, drift[2] {}, at[2] {}, lfo[2] {}; DelayLine line; Biquad hp[2];
};

// Three slow voices per side, a third of a turn apart
class Chorus {
public:
    void prepare(double fs, const Preset& p) {
        on = p.chorusMix > 0; mix = p.chorusMix; centre = 0.011 * fs; depth = std::min(p.chorusMs, 8.0) * 0.001 * fs; inc = 2 * kPi * p.chorusHz / fs;
        for (auto& d : line) d.init((size_t) (0.03 * fs));
        reset();
    }
    void reset() { for (auto& d : line) d.clear(); phase = 0; }
    void process(double& l, double& r) {
        if (! on) return;
        phase = std::fmod(phase + inc, 2 * kPi); double* io[2] { &l, &r };
        for (int c = 0; c < 2; ++c) {
            line[c].write(*io[c]); double v = 0;
            for (int k = 0; k < 3; ++k) v += line[c].read(centre + depth * std::sin(phase + 2 * kPi * k / 3 + c * kPi / 2));
            *io[c] = (1 - 0.5 * mix) * *io[c] + mix * v * 0.5;
        }
    }
private:
    bool on = false; double mix = 0, centre = 1, depth = 0, inc = 0, phase = 0; DelayLine line[2];
};

// Mono in, wet stereo out: 16-line reverb plus echo.
class Space {
public:
    void prepare(double fs, const Preset& p, double bpm) {
        verbEq.set(p.verbEq, fs);
        pre.init((size_t) (fs * 0.2)); preSamples = std::max(1.0, p.preDelayMs * 0.001 * fs);
        static const double ms[N] = { 13.7, 16.3, 19.1, 22.9, 26.3, 29.9, 33.1, 37.9,
                                      41.3, 45.1, 49.7, 53.9, 58.7, 63.1, 68.3, 73.7 };
        damp = std::exp(-2 * kPi * std::min(p.verbDampHz, fs * 0.45) / fs);
        for (int i = 0; i < N; ++i) {
            len[i] = std::floor(ms[i] * 0.001 * fs); lines[i].init((size_t) len[i] + 4);
            gain[i] = std::pow(10.0, -3.0 * len[i] / fs / p.verbSeconds); lp[i] = 0;
        }
        static const double apMs[4] = { 4.77, 3.59, 12.73, 9.31 };
        for (int i = 0; i < 4; ++i) { apLen[i] = std::floor(apMs[i] * 0.001 * fs); ap[i].init((size_t) apLen[i] + 4); }
        verbGain = std::pow(10.0, p.verbDb / 20);
        rate = fs; beats = p.echoBeats;
        echo.init((size_t) (maxEchoSeconds * fs) + 4);
        fadeStep = 1 / (0.05 * fs);
        echoSamples = oldEcho = echoLength(bpm); fade = 1; fb = p.echoFeedback;
        echoHp.set(Biquad::HighPass, fs, p.echoLowCut, 0.707); echoLp.set(Biquad::LowPass, fs, p.echoHighCut, 0.707);
        echoGain = std::pow(10.0, p.echoDb / 20);
    }
    // Real-time safe. Fades from the old echo time to the new one, so a tempo change doesn't click.
    void setTempo(double bpm) {
        const double n = echoLength(bpm);
        if (fade < 1 || std::abs(n - echoSamples) < 0.01) return;   // mid-fade: picked up on the next call
        oldEcho = echoSamples; echoSamples = n; fade = 0;
    }
    void reset() {
        verbEq.reset(); pre.clear(); echo.clear(); echoHp.reset(); echoLp.reset(); oldEcho = echoSamples; fade = 1;
        for (auto& d : ap) d.clear();
        for (int i = 0; i < N; ++i) { lines[i].clear(); lp[i] = 0; }
    }
    void process(double in, double& outL, double& outR) {
        double e = echo.read(echoSamples);
        if (fade < 1) { e = fade * e + (1 - fade) * echo.read(oldEcho); fade = std::min(1.0, fade + fadeStep); }
        echo.write(echoLp(echoHp(in)) + fb * e);
        double z = pre.read(preSamples);
        pre.write(verbEq(in + echoGain * e));   // echoes feed the reverb too
        for (int i = 0; i < 4; ++i) { const double q = ap[i].read(apLen[i]), w = z - 0.6 * q; ap[i].write(w); z = q + 0.6 * w; }
        double s[N], vl = 0, vr = 0;
        for (int i = 0; i < N; ++i) {
            const double o = lines[i].read(len[i]);
            (i & 1 ? vr : vl) += (i & 2 ? -o : o);
            lp[i] = o + (lp[i] - o) * damp;
            s[i] = lp[i] * gain[i];
        }
        for (int h = 1; h < N; h *= 2)
            for (int i = 0; i < N; i += 2 * h)
                for (int j = i; j < i + h; ++j) { const double a = s[j], b = s[j + h]; s[j] = a + b; s[j + h] = a - b; }
        for (int i = 0; i < N; ++i) lines[i].write(s[i] * 0.25 + (i & 4 ? -z : z));
        outL = echoGain * e + verbGain * vl; outR = echoGain * e + verbGain * vr;
    }
private:
    static constexpr int N = 16;
    static constexpr double maxEchoSeconds = 3;
    double echoLength(double bpm) const { return std::clamp(beats * 60.0 / std::max(1.0, bpm), 0.01, maxEchoSeconds) * rate; }
    double rate = 44100, beats = 1, oldEcho = 1, fade = 1, fadeStep = 1;
    EqChain verbEq;
    DelayLine pre, echo, lines[N], ap[4];
    Biquad echoHp, echoLp;
    double len[N] {}, gain[N] {}, lp[N] {}, apLen[4] {}, damp = 0, preSamples = 1, verbGain = 0, echoSamples = 1, echoGain = 0, fb = 0;
};

class VoiceChain {
public:
    void prepare(double fs, const Preset& p, double bpm) {
        static const double hz[4] = { 146, 1772, 3443, 6273 };
        for (auto& ch : ap) for (int i = 0; i < 4; ++i) ch[i].set(fs, hz[i]);
        tone.prepare(fs, p); lofi.prepare(fs, p); doubler.prepare(fs, p); chorus.prepare(fs, p); space.prepare(fs, p, bpm);
    }
    void setTempo(double bpm) { space.setTempo(bpm); }
    void reset() { for (auto& c : ap) for (auto& a : c) a.reset(); tone.reset(); lofi.reset(); doubler.reset(); chorus.reset(); space.reset(); }
    void setBlend(double b) { blend = std::clamp(b, 0.0, 1.0); }   // 0 = dry, 1 = full effect
    void process(double& l, double& r) {
        for (auto& a : ap[0]) l = a(l);
        for (auto& a : ap[1]) r = a(r);
        double wl = l, wr = r, sl, sr;
        tone.process(wl, wr);
        lofi.process(wl, wr); doubler.process(wl, wr); chorus.process(wl, wr);
        space.process(0.5 * (wl + wr), sl, sr);
        l += blend * (wl + sl - l); r += blend * (wr + sr - r);
    }
private:
    AllPass ap[2][4];
    Tone tone;
    LoFi lofi;
    Doubler doubler;
    Chorus chorus;
    Space space;
    double blend = 0.5;
};
} // namespace voice
