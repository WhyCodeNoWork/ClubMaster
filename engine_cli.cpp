// Test harness: engine_cli in.raw out.raw sampleRate [key=value ...]
// Raw files are interleaved stereo float32.
#include "../Source/MasterDSP.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

int main (int argc, char** argv)
{
    if (argc < 4) { std::fprintf (stderr, "usage\n"); return 1; }
    const double fs = std::atof (argv[3]);
    cm::Params p;
    for (int i = 4; i < argc; ++i)
    {
        std::string a = argv[i];
        const auto eq = a.find ('=');
        const std::string k = a.substr (0, eq);
        const float v = (float) std::atof (a.substr (eq + 1).c_str());
        if (k == "loud") p.loudness = v; else if (k == "punch") p.punch = v; else if (k == "warm") p.warmth = v;
        else if (k == "width") p.width = v; else if (k == "bass") p.bassDb = v; else if (k == "air") p.airDb = v;
        else if (k == "lowcut") p.lowCutHz = v; else if (k == "ceil") p.ceilingDb = v; else if (k == "out") p.outputDb = v;
        else if (k == "rel") p.releaseMs = v; else if (k == "bassmono") p.bassMono = v > 0.5f; else if (k == "bypass") p.bypass = v > 0.5f;
    }

    FILE* f = std::fopen (argv[1], "rb");
    if (! f) return 2;
    std::fseek (f, 0, SEEK_END); const long bytes = std::ftell (f); std::fseek (f, 0, SEEK_SET);
    std::vector<float> buf ((size_t) bytes / sizeof (float));
    if (std::fread (buf.data(), sizeof (float), buf.size(), f) != buf.size()) return 3;
    std::fclose (f);

    const int n = (int) (buf.size() / 2);
    std::vector<float> l ((size_t) n), r ((size_t) n);
    for (int i = 0; i < n; ++i) { l[(size_t) i] = buf[(size_t) i * 2]; r[(size_t) i] = buf[(size_t) i * 2 + 1]; }

    cm::MasterEngine e;
    e.prepare (fs);
    e.setParams (p);
    e.prepare (fs); // re-prepare so smoothed params start at target
    e.setParams (p);

    // process in odd-sized host-like blocks
    int pos = 0, blk = 0;
    const int sizes[] = { 256, 512, 100, 1024, 77 };
    while (pos < n) { const int len = std::min (sizes[blk++ % 5], n - pos); e.process (l.data() + pos, r.data() + pos, len); pos += len; }

    const auto m = e.fetchMeters();
    std::printf ("latency=%d lufs=%.2f outPeak=%.2f\n", e.latencySamples(), m.lufsShort, m.outPeakDb);

    for (int i = 0; i < n; ++i) { buf[(size_t) i * 2] = l[(size_t) i]; buf[(size_t) i * 2 + 1] = r[(size_t) i]; }
    f = std::fopen (argv[2], "wb");
    std::fwrite (buf.data(), sizeof (float), buf.size(), f);
    std::fclose (f);
    return 0;
}
