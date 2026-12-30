// Offline renderer: stereo f64 44.1k on stdin -> stdout. Args: preset-file blend bpm
// SPDX-License-Identifier: AGPL-3.0-only
#include "PresetIO.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
int main(int c, char** v) {
    if (c < 4) return 1;
    voice::Preset p; std::ifstream f(v[1]); if (!f || !voice::readPreset(f, p)) return 2;
    voice::VoiceChain ch; ch.prepare(44100, p, atof(v[3])); ch.setBlend(atof(v[2]));
    double s[2];
    while (fread(s, 8, 2, stdin) == 2) { ch.process(s[0], s[1]); fwrite(s, 8, 2, stdout); }
}
