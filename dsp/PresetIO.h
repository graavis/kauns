// SPDX-License-Identifier: AGPL-3.0-only
// Text presets: "pre|post|verbeq type freq q db" per band and "name value" per setting.
#pragma once
#include "VoiceChain.h"
#include <istream>
#include <locale>
#include <map>
#include <string>
namespace voice {
inline bool readPreset(std::istream& f, Preset& p) {
    const std::map<std::string, double*> m { {"thresholdDb",&p.thresholdDb},{"ratio",&p.ratio},{"kneeDb",&p.kneeDb},{"attackMs",&p.attackMs},
        {"releaseMs",&p.releaseMs},{"drive",&p.drive},{"bias",&p.bias},{"outputDb",&p.outputDb},{"ceiling",&p.ceiling},{"lofiHz",&p.lofiHz},{"lofiBits",&p.lofiBits},{"doubleDb",&p.doubleDb},{"doubleCents",&p.doubleCents},{"doubleMs",&p.doubleMs},
        {"chorusMix",&p.chorusMix},{"chorusHz",&p.chorusHz},{"chorusMs",&p.chorusMs},{"verbDb",&p.verbDb},{"verbSeconds",&p.verbSeconds},
        {"verbDampHz",&p.verbDampHz},{"preDelayMs",&p.preDelayMs},{"echoDb",&p.echoDb},{"echoFeedback",&p.echoFeedback},{"echoBeats",&p.echoBeats},
        {"echoLowCut",&p.echoLowCut},{"echoHighCut",&p.echoHighCut} };
    f.imbue(std::locale::classic());   // presets always use a decimal point
    std::string k;
    while (f >> k) {
        if (k == "pre" || k == "post" || k == "verbeq") {
            int t; Band b; if (!(f >> t >> b.freq >> b.q >> b.db)) return false;
            b.type = (Biquad::Type) t; (k == "pre" ? p.preEq : k == "post" ? p.postEq : p.verbEq).push_back(b);
        } else { auto it = m.find(k); if (it == m.end() || !(f >> *it->second)) return false; }
    }
    return true;
}
}
