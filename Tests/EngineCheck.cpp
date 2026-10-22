// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.
//
// The engine's own checks, with no JUCE: pitch, the six voices and their stealing, HOLD, the
// chorus, stability at the extremes, and the 106's patch format both ways.
//

#include "Engine.h"
#include "Patch.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace j106;

namespace
{
    int checks = 0, failures = 0;
    char buf[200];

    void check(bool ok, const char* what, const char* detail = "")
    {
        ++checks;
        if (! ok) ++failures;
        std::printf("%s  %-60s %s\n", ok ? "ok  " : "FAIL", what, detail);
    }

    const double rate = 48000.0;

    struct Out { std::vector<float> l, r; };

    Out run(Engine& e, int samples)
    {
        Out o { std::vector<float>((size_t) samples), std::vector<float>((size_t) samples) };
        e.render(o.l.data(), o.r.data(), samples);
        return o;
    }

    double frequency(const std::vector<float>& x)
    {
        int first = -1, last = -1, n = 0;
        for (size_t i = 1; i < x.size(); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f) { if (first < 0) first = (int) i; last = (int) i; ++n; }
        return n > 1 ? (n - 1) * rate / (last - first) : 0.0;
    }

    double peak(const std::vector<float>& x, size_t from = 0)
    {
        double p = 0;
        for (size_t i = from; i < x.size(); ++i) p = std::fmax(p, std::fabs(x[i]));
        return p;
    }

    Settings plain()
    {
        Settings s;
        s.chorus = Chorus::Off;
        s.hiss = 0.0f;
        s.spread = 0.0f;
        return s;
    }
}

int main()
{
    // ---- pitch: a saw at A4 through an open filter, with no LFO, is 440 Hz
    {
        Engine e;
        e.prepare(rate);
        Settings s = plain();
        s.cutoff = 6.0f;                      // about 700 Hz: the saw's upper harmonics gone
        e.setSettings(s);
        e.noteOn(69);
        auto o = run(e, 48000);
        std::vector<float> steady(o.l.begin() + 9600, o.l.end());
        const double f = frequency(steady);
        std::snprintf(buf, sizeof buf, "%.3f Hz", f);
        check(std::fabs(f - 440.0) < 0.2, "a saw at A4 is 440 Hz", buf);

        s.range = Range::Feet16;
        e.setSettings(s);
        auto o2 = run(e, 48000);
        std::vector<float> s2(o2.l.begin() + 9600, o2.l.end());
        std::snprintf(buf, sizeof buf, "%.3f Hz", frequency(s2));
        check(std::fabs(frequency(s2) - 220.0) < 0.2, "and 16' is an octave down", buf);
    }

    // ---- the counter's pitch: whole ticks of 8 MHz
    {
        const double top = Dco::counted(4186.009);
        std::snprintf(buf, sizeof buf, "%.4f Hz, %.2f cents", top, 1200.0 * std::log2(top / 4186.009));
        check(std::fabs(1200.0 * std::log2(top / 4186.009)) < 0.5, "the top C, counted, is within half a cent", buf);
    }

    // ---- six voices: a seventh note steals; all six sound together
    {
        Engine e;
        e.prepare(rate);
        e.setSettings(plain());
        for (int k = 0; k < 6; ++k) e.noteOn(48 + k * 4);
        run(e, 4800);
        const int six = e.activeVoices();
        e.noteOn(80);
        run(e, 4800);
        std::snprintf(buf, sizeof buf, "%d, then %d", six, e.activeVoices());
        check(six == 6 && e.activeVoices() == 6, "six notes take six voices, and a seventh steals one", buf);
    }

    // ---- release, and HOLD
    {
        Engine e;
        e.prepare(rate);
        Settings s = plain();
        s.release = 3.0f;
        e.setSettings(s);
        e.hold(true);
        e.noteOn(60);
        run(e, 4800);
        e.noteOff(60);
        auto held = run(e, 24000);
        e.hold(false);
        auto after = run(e, 96000);
        std::snprintf(buf, sizeof buf, "held %.3f, at the end %.5f", peak(held.l, 12000), peak(after.l, 86000));
        check(peak(held.l, 12000) > 0.05 && peak(after.l, 86000) < 1e-3 && e.activeVoices() == 0,
              "HOLD keeps a released note; letting go of it, it dies", buf);
    }

    // ---- the chorus: stereo where it is on, mono where off; and its hiss
    {
        Engine e;
        e.prepare(rate);
        Settings s = plain();
        s.chorus = Chorus::II;
        e.setSettings(s);
        e.noteOn(60);
        auto o = run(e, 48000);
        double diff = 0;
        for (size_t i = 0; i < o.l.size(); ++i) diff = std::fmax(diff, std::fabs(o.l[i] - o.r[i]));
        std::snprintf(buf, sizeof buf, "left and right differ by up to %.3f", diff);
        check(diff > 0.01, "chorus II spreads one note into stereo", buf);

        Engine q;
        q.prepare(rate);
        s.hiss = 1.0f;
        q.setSettings(s);
        auto silent = run(q, 48000);
        const double hiss = peak(silent.l, 4800);
        std::snprintf(buf, sizeof buf, "peak %.5f (%.0f dB)", hiss, 20 * std::log10(hiss + 1e-12));
        check(hiss > 2e-4 && hiss < 3e-3, "with nothing playing, the chorus hisses quietly", buf);
    }

    // ---- stability: everything up, resonance self-oscillating, chords, all modes
    {
        bool fine = true;
        double loudest = 0;
        for (int mode = 0; mode < 3; ++mode)
        {
            Engine e;
            e.prepare(rate);
            Settings s;
            s.chorus = mode;
            s.saw = s.pulse = true;
            s.sub = s.noise = 10.0f;
            s.res = 10.0f;
            s.cutoff = 6.0f;
            s.vcfEnv = 10.0f;
            s.vcfLfo = 10.0f;
            s.dcoLfo = 10.0f;
            s.pwm = 10.0f;
            s.level = 10.0f;
            s.hpf = mode;
            e.setSettings(s);
            for (int k : { 36, 48, 55, 60, 64, 67 }) e.noteOn(k);
            auto o = run(e, 48000);
            for (size_t i = 0; i < o.l.size(); ++i)
                if (! std::isfinite(o.l[i]) || ! std::isfinite(o.r[i])) fine = false;
            loudest = std::fmax(loudest, std::fmax(peak(o.l), peak(o.r)));
        }
        std::snprintf(buf, sizeof buf, "loudest %.3f", loudest);
        check(fine && loudest < 4.0, "everything up, six notes, every chorus: finite and bounded", buf);
    }

    // ---- the patch format: settings out to a patch, and the patch back, are the same
    {
        Settings s;
        s.lfoRate = 6.3f; s.pwm = 4.0f; s.pwmMode = PwmMode::Manual; s.pulse = true; s.saw = false;
        s.range = Range::Feet4; s.sub = 7.0f; s.hpf = 0; s.envInvert = true; s.vcaMode = VcaMode::Gate;
        s.chorus = Chorus::I; s.release = 9.0f;
        const Patch p = Patch::from(s, "TEST");
        Settings back;
        p.applyTo(back);
        const Patch again = Patch::from(back);
        check(p.sameSound(again) && back.range == Range::Feet4 && back.hpf == 0 && back.chorus == Chorus::I
              && back.pwmMode == PwmMode::Manual && back.envInvert && back.vcaMode == VcaMode::Gate && back.pulse && ! back.saw,
              "a patch survives the trip through the 106's bytes");

        Bank b;
        for (int i = 0; i < 128; ++i) { b.patches[(size_t) i] = p; b.patches[(size_t) i].slider[0] = (uint8_t) i; }
        const auto sx = bankSysex(b);
        Bank in;
        int count = 0;
        std::string error;
        const bool ok = readSysex(sx.data(), sx.size(), in, count, error);
        bool same = ok && count == 128;
        for (int i = 0; i < 128 && same; ++i) same = in.patches[(size_t) i].sameSound(b.patches[(size_t) i]);
        std::snprintf(buf, sizeof buf, "%zu bytes", sx.size());
        check(same, "a bank of 128 patch dumps reads back slot for slot", buf);
    }

    std::printf("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
