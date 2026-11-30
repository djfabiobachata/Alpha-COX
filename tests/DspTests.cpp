// Test del motore di compressione: verifica rapporto statico, stabilita' e assenza di NaN.
#include "dsp/CompressorEngine.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace alphacox;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); ++failures; } } while (0)

int main()
{
    const double fs = 48000.0;
    const double pi = 3.14159265358979323846;

    // 1) Ogni stile deve raggiungere circa la riduzione statica attesa (-9 dB: sinusoide a -6 dBFS, soglia -18, 4:1)
    for (int st = 0; st < (int) Style::NumStyles; ++st)
    {
        CompressorEngine e;
        e.prepare (fs * 4.0, 20.0f);
        e.setSampleRate (fs);
        CompressorSettings s;
        s.style = (Style) st; s.kneeDb = 0.0f; s.thresholdDb = -18.0f; s.ratio = 4.0f; s.attackMs = 5.0f; s.releaseMs = 200.0f;
        e.setSettings (s);
        e.setLookaheadSamples (48);

        const int n = (int) fs;
        std::vector<float> l (n), r (n), sl (n), sr (n), g (n);
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = sl[i] = sr[i] = (float) (0.5 * std::sin (2.0 * pi * 1000.0 * i / fs));

        float* m[2] = { l.data(), r.data() };
        float* sc[2] = { sl.data(), sr.data() };
        e.process (m, sc, 2, n, g.data());

        const float grEnd = g[(size_t) n - 1];
        std::printf ("%-8s GR %.2f dB\n", styleName (st), grEnd);
        const float tol = (Style) st == Style::Pumping ? 2.5f : 1.5f;
        CHECK (std::abs (grEnd + 9.0f) < tol, "style %s GR %.2f expected -9", styleName (st), grEnd);
        for (float v : l) if (! std::isfinite (v)) { CHECK (false, "NaN in style %d", st); break; }
    }

    // 2) Range limita la riduzione massima
    {
        CompressorEngine e; e.prepare (fs, 20.0f); e.setSampleRate (fs);
        CompressorSettings s; s.thresholdDb = -40.0f; s.ratio = 100.0f; s.kneeDb = 0.0f; s.rangeDb = 6.0f;
        e.setSettings (s);
        std::vector<float> a (20000), b (20000), g (20000);
        for (int i = 0; i < 20000; ++i) a[i] = b[i] = (float) (0.9 * std::sin (2.0 * pi * 1000.0 * i / fs));
        float* m[1] = { a.data() }; float* sc[1] = { b.data() };
        e.process (m, sc, 1, 20000, g.data());
        CHECK (g.back() >= -6.05f && g.back() < -5.5f, "range: GR %.2f expected -6", g.back());
    }

    // 3) Segnale sotto soglia: guadagno unitario, lookahead = ritardo puro
    {
        CompressorEngine e; e.prepare (fs, 20.0f); e.setSampleRate (fs);
        CompressorSettings s; s.thresholdDb = -10.0f;
        e.setSettings (s); e.setLookaheadSamples (10);
        std::vector<float> a (100, 0.0f), b; a[0] = 0.1f; b = a;
        float* m[1] = { a.data() }; float* sc[1] = { b.data() };
        e.process (m, sc, 1, 100, nullptr);
        CHECK (std::abs (a[10] - 0.1f) < 1e-6f && std::abs (a[0]) < 1e-9f, "lookahead delay wrong");
    }

    // 4) Saturazione e filtri estremi: nessun NaN/Inf
    for (int ch = 0; ch < 3; ++ch)
    {
        CompressorEngine e; e.prepare (192000.0, 20.0f); e.setSampleRate (192000.0);
        CompressorSettings s; s.character = (Character) ch; s.drive = 1.0f; s.scBellGainDb = 24.0f; s.scHighpassHz = 2000.0f;
        s.scLowpassHz = 1000.0f; s.attackMs = 0.01f; s.releaseMs = 5.0f; s.holdMs = 500.0f;
        e.setSettings (s);
        std::vector<float> a (5000), b (5000);
        for (int i = 0; i < 5000; ++i) a[i] = b[i] = (i % 7) ? 4.0f : -8.0f;
        float* m[1] = { a.data() }; float* sc[1] = { b.data() };
        e.process (m, sc, 1, 5000, nullptr);
        for (float v : a) if (! std::isfinite (v)) { CHECK (false, "NaN with character %d", ch); break; }
    }

    if (failures == 0) std::printf ("ALL TESTS PASSED\n");
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
