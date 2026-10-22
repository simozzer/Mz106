// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.
//
// Every factory patch, played: it must sound, stay finite and under full scale, and - the
// chorus's hiss aside, which never stops - die away once let go.
//
//     BankCheck                   the checks
//     BankCheck --wav <folder>    and a preview of each: a chord, a phrase, a low note
//     BankCheck --syx <file>      the bank as a .syx of 128 patch dumps
//

#include "Banks.h"
#include "Engine.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace j106;

namespace
{
    const double Rate = 48000.0;

    void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
    {
        std::ofstream f(path, std::ios::binary);
        auto u32 = [&] (uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
        auto u16 = [&] (uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
        const uint32_t bytes = (uint32_t) l.size() * 4;
        f.write("RIFF", 4); u32(36 + bytes); f.write("WAVEfmt ", 8);
        u32(16); u16(1); u16(2); u32((uint32_t) Rate); u32((uint32_t) Rate * 4); u16(4); u16(16);
        f.write("data", 4); u32(bytes);
        for (size_t i = 0; i < l.size(); ++i)
            for (float s : { l[i], r[i] })
                u16((uint16_t) (int16_t) std::lround(std::fmax(-1.0f, std::fmin(1.0f, s)) * 32767.0f));
    }

    Settings settingsOf(const Patch& p)
    {
        Settings s;
        p.applyTo(s);
        return s;
    }

    void audition(const Patch& p, std::vector<float>& l, std::vector<float>& r)
    {
        Engine e;
        e.prepare(Rate);
        e.setSettings(settingsOf(p));

        auto run = [&] (double seconds)
        {
            const size_t n = (size_t) (seconds * Rate), at = l.size();
            l.resize(at + n); r.resize(at + n);
            e.render(l.data() + at, r.data() + at, (int) n);
        };

        for (int k : { 60, 64, 67, 71 }) e.noteOn(k);
        run(1.8);
        for (int k : { 60, 64, 67, 71 }) e.noteOff(k);
        run(1.2);
        for (int k : { 60, 62, 64, 67, 69, 72, 76, 79 }) { e.noteOn(k); run(0.22); e.noteOff(k); }
        run(1.0);
        e.noteOn(36);
        run(1.4);
        e.noteOff(36);
        run(1.4);
    }
}

int main(int argc, char** argv)
{
    std::string wavDir, syxFile;
    for (int a = 1; a + 1 < argc; ++a)
    {
        if (std::strcmp(argv[a], "--wav") == 0) wavDir = argv[a + 1];
        if (std::strcmp(argv[a], "--syx") == 0) syxFile = argv[a + 1];
    }

    const Bank& bank = factoryBank();

    if (! syxFile.empty())
    {
        const auto s = bankSysex(bank);
        std::ofstream(syxFile, std::ios::binary).write(reinterpret_cast<const char*>(s.data()), (std::streamsize) s.size());
        std::printf("  %s, %zu bytes\n", syxFile.c_str(), s.size());
        return 0;
    }

    int checks = 0, failures = 0;
    for (int i = 0; i < 128; ++i)
    {
        const Patch& p = bank.patches[(size_t) i];
        std::vector<float> l, r;
        audition(p, l, r);

        double peak = 0, energy = 0;
        bool finite = true;
        for (size_t k = 0; k < l.size(); ++k)
        {
            if (! std::isfinite(l[k]) || ! std::isfinite(r[k])) finite = false;
            peak = std::fmax(peak, std::fmax(std::fabs(l[k]), std::fabs(r[k])));
            energy += (double) l[k] * l[k];
        }
        const double rms = std::sqrt(energy / (double) l.size());

        // one note, held a second, then twenty to fall below -60 dB - without the hiss
        double tail = 0;
        {
            Engine e;
            e.prepare(Rate);
            Settings s = settingsOf(p);
            s.hiss = 0.0f;
            e.setSettings(s);
            std::vector<float> y((size_t) (21.0 * Rate)), z(y.size());
            e.noteOn(60);
            e.render(y.data(), z.data(), (int) Rate);
            e.noteOff(60);
            e.render(y.data() + (size_t) Rate, z.data() + (size_t) Rate, (int) (y.size() - (size_t) Rate));
            for (size_t k = y.size() - (size_t) (0.5 * Rate); k < y.size(); ++k) tail = std::fmax(tail, std::fabs(y[k]));
        }

        const bool ok = finite && peak > 0.02 && peak < 0.99 && tail < 0.001;
        ++checks;
        if (! ok) ++failures;
        std::printf("%s  %s %-14s peak %5.2f  rms %6.1f dB  tail %7.4f\n", ok ? "ok  " : "FAIL",
                    Bank::number(i).c_str(), p.name.c_str(), peak, 20 * std::log10(rms + 1e-9), tail);

        if (! wavDir.empty())
        {
            std::string n = Bank::number(i) + "-";
            for (char ch : p.name) n += std::isalnum((unsigned char) ch) ? (char) std::tolower((unsigned char) ch) : '-';
            writeWav(wavDir + "/" + n + ".wav", l, r);
        }
    }

    std::printf("\n%d patches, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
