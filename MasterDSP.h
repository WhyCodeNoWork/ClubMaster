// ClubMaster - mastering DSP engine (pure C++17, no JUCE dependency so it can be unit-tested).
//
// Signal chain:
//   Low Cut -> Tone (Bass/Air shelves) -> 3-band dynamics (Punch) -> Stereo Width (+Bass Mono)
//   -> Warmth (soft saturation) -> Loudness gain -> Look-ahead true-peak limiter -> Output trim
// Plus: K-weighted short-term LUFS meter, bypass with latency-matched dry path.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace cm
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToLin (float db) { return std::pow (10.0f, db * 0.05f); }
inline float linToDb (float x)  { return 20.0f * std::log10 (std::max (x, 1.0e-9f)); }
inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

//==============================================================================
// Biquads (RBJ cookbook), double precision state
struct Coeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

inline Coeffs norm (double b0, double b1, double b2, double a0, double a1, double a2)
{
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline double safeFreq (double fs, double f) { return std::min (std::max (f, 5.0), fs * 0.45); }

inline Coeffs lowpass (double fs, double f, double q)
{
    const double w = 2.0 * kPi * safeFreq (fs, f) / fs, c = std::cos (w), a = std::sin (w) / (2.0 * q);
    return norm ((1 - c) * 0.5, 1 - c, (1 - c) * 0.5, 1 + a, -2 * c, 1 - a);
}

inline Coeffs highpass (double fs, double f, double q)
{
    const double w = 2.0 * kPi * safeFreq (fs, f) / fs, c = std::cos (w), a = std::sin (w) / (2.0 * q);
    return norm ((1 + c) * 0.5, -(1 + c), (1 + c) * 0.5, 1 + a, -2 * c, 1 - a);
}

inline Coeffs lowShelf (double fs, double f, double gainDb, double q = 0.7071)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * kPi * safeFreq (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
    const double sA = 2.0 * std::sqrt (A) * al;
    return norm (A * ((A + 1) - (A - 1) * c + sA), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sA),
                 (A + 1) + (A - 1) * c + sA, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sA);
}

inline Coeffs highShelf (double fs, double f, double gainDb, double q = 0.7071)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * kPi * safeFreq (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
    const double sA = 2.0 * std::sqrt (A) * al;
    return norm (A * ((A + 1) + (A - 1) * c + sA), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sA),
                 (A + 1) - (A - 1) * c + sA, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sA);
}

struct Biquad
{
    Coeffs c;
    double z1 = 0, z2 = 0;
    inline float process (float x)
    {
        const double xd = x;
        const double y = c.b0 * xd + z1;
        z1 = c.b1 * xd - c.a1 * y + z2;
        z2 = c.b2 * xd - c.a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
};

// Linkwitz-Riley 4th order split (two cascaded Butterworth 2nd-order sections)
struct LR4
{
    Biquad lp1, lp2, hp1, hp2;
    void set (double fs, double f)
    {
        const auto l = lowpass (fs, f, 0.70710678), h = highpass (fs, f, 0.70710678);
        lp1.c = lp2.c = l;
        hp1.c = hp2.c = h;
    }
    void reset() { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); }
    inline void split (float x, float& lo, float& hi)
    {
        lo = lp2.process (lp1.process (x));
        hi = hp2.process (hp1.process (x));
    }
};

//==============================================================================
struct Params
{
    float loudness = 0.4f;   // 0..1   (0..+12 dB pushed into the limiter)
    float punch    = 0.35f;  // 0..1   (multiband dynamics amount)
    float warmth   = 0.25f;  // 0..1   (soft saturation)
    float width    = 1.0f;   // 0..1.5 (stereo width above the bass-mono frequency)
    float bassDb   = 0.0f;   // -6..+6 low shelf @ 100 Hz
    float airDb    = 0.0f;   // -6..+6 high shelf @ 9 kHz
    float lowCutHz = 25.0f;  // 0 = off
    float ceilingDb = -1.0f; // limiter ceiling
    float outputDb = 0.0f;
    float releaseMs = 80.0f; // limiter release
    bool  bassMono = true;
    bool  bypass   = false;
};

struct Preset
{
    const char* name;
    float loudness, punch, warmth, width, bassDb, airDb, lowCutHz, releaseMs; // loudness/punch/warmth in %
};

// Starting points, tuned by ear-style rules of thumb - tweak to taste.
inline const std::array<Preset, 8>& presets()
{
    static const std::array<Preset, 8> p { {
        { "Neutral Polish",          30, 20, 10, 100,  0.0f, 0.0f, 20, 100 },
        { "House - Warm & Punchy",   45, 45, 35, 110,  1.0f, 0.5f, 25,  90 },
        { "Deep House - Smooth",     35, 30, 45, 110,  0.5f, 1.0f, 25, 120 },
        { "Tech House - Tight",      50, 55, 30, 100,  0.5f, 0.5f, 30,  70 },
        { "Bass House / Future",     60, 60, 40, 120,  1.0f, 1.5f, 30,  60 },
        { "EDM - Big Room Loud",     75, 60, 35, 125,  1.0f, 1.5f, 30,  50 },
        { "Festival Anthem - Max",   90, 70, 45, 130,  1.5f, 2.0f, 35,  40 },
        { "Gentle Glue - Light",     20, 15, 15, 100,  0.0f, 0.5f, 20, 120 },
    } };
    return p;
}

struct Meters
{
    float inPeakDb = -100.0f, outPeakDb = -100.0f, limiterGrDb = 0.0f, compGrDb = 0.0f, lufsShort = -70.0f;
};

//==============================================================================
// One band of auto-threshold, peak-detecting, stereo-linked compressor.
// Threshold follows the band's long-term level, so "Punch" behaves consistently
// regardless of how loud/quiet the mix is.
struct BandComp
{
    double fs = 44100.0;
    float ratio = 1.0f, thrOffsetDb = 6.0f;
    float avgSq = 1.0e-6f, grDb = 0.0f;
    float aAvg = 0, aAtk = 0, aRel = 0;

    void prepare (double sampleRate, float atkMs, float relMs)
    {
        fs = sampleRate;
        aAvg = (float) (1.0 - std::exp (-1.0 / (1.2 * fs)));
        aAtk = (float) std::exp (-1.0 / (atkMs * 0.001 * fs));
        aRel = (float) std::exp (-1.0 / (relMs * 0.001 * fs));
        avgSq = 1.0e-6f;
        grDb = 0.0f;
    }

    inline void process (float& l, float& r)
    {
        const float pk = std::max (std::fabs (l), std::fabs (r));
        avgSq += (0.5f * (l * l + r * r) - avgSq) * aAvg;

        float target = 0.0f;
        if (ratio > 1.001f)
        {
            const float avgDb = std::max (10.0f * std::log10 (std::max (avgSq, 1.0e-10f)), -50.0f);
            const float over = linToDb (pk) - (avgDb + thrOffsetDb);
            const float slope = 1.0f - 1.0f / ratio;
            constexpr float knee = 6.0f;
            if (over > knee * 0.5f)       target = over * slope;
            else if (over > -knee * 0.5f) target = (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee) * slope;
            target = std::min (target, 10.0f);
        }

        grDb += (target - grDb) * (1.0f - (target > grDb ? aAtk : aRel));
        const float g = dbToLin (-grDb);
        l *= g;
        r *= g;
    }
};

// 3-band phase-aligned split (LR4 @ f1, f2) with a compressor per band.
struct MultiBand
{
    LR4 x2[2], x1[2], x1h[2];
    BandComp comp[3];

    void prepare (double fs, double f1, double f2)
    {
        for (int c = 0; c < 2; ++c)
        {
            x2[c].set (fs, f2);  x1[c].set (fs, f1);  x1h[c].set (fs, f1);
            x2[c].reset(); x1[c].reset(); x1h[c].reset();
        }
        comp[0].prepare (fs, 30.0f, 150.0f); // lows: let the kick transient through
        comp[1].prepare (fs, 15.0f, 100.0f);
        comp[2].prepare (fs,  5.0f,  60.0f);
    }

    void setPunch (float punch)
    {
        static const float maxRatio[3] = { 3.0f, 2.5f, 2.0f };
        for (int b = 0; b < 3; ++b)
        {
            comp[b].ratio = 1.0f + punch * (maxRatio[b] - 1.0f);
            comp[b].thrOffsetDb = 6.0f - 4.0f * punch;
        }
    }

    float maxGr() const { return std::max ({ comp[0].grDb, comp[1].grDb, comp[2].grDb }); }

    inline void process (float& l, float& r)
    {
        float in[2] = { l, r }, lo[2], mid[2], hi[2];
        for (int c = 0; c < 2; ++c)
        {
            float lm, h, a, b, ha, hb;
            x2[c].split (in[c], lm, h);
            x1[c].split (lm, a, b);
            x1h[c].split (h, ha, hb); // all-pass compensation for the high band
            lo[c] = a;  mid[c] = b;  hi[c] = ha + hb;
        }
        comp[0].process (lo[0], lo[1]);
        comp[1].process (mid[0], mid[1]);
        comp[2].process (hi[0], hi[1]);
        l = lo[0] + mid[0] + hi[0];
        r = lo[1] + mid[1] + hi[1];
    }
};

//==============================================================================
// Look-ahead limiter with 4x windowed-sinc inter-sample (true) peak detection.
// Detection looks at the segment between history samples h[7] and h[8] (16 taps).
//   Mapping: sample x[j] and the segment (j-1,j) are covered by req[j+P], P = 7.
//   Audio delay D = L + P + 1 and a min-window of L+2 guarantee gain[n] <= every
//   requirement that applies to the audio output at time n.
class Limiter
{
public:
    static constexpr int kTaps = 16, kP = 7;

    void prepare (double sampleRate, float lookaheadMs = 5.0f)
    {
        fs = sampleRate;
        L = std::max (8, (int) (fs * lookaheadMs * 0.001));
        D = L + kP + 1;
        W = L + 2;
        dl[0].assign ((size_t) D, 0.0f);  dl[1].assign ((size_t) D, 0.0f);
        req.assign ((size_t) W, 1.0f);
        avgBuf.assign ((size_t) L, 1.0f);
        dlPos = reqPos = avgPos = 0;
        avgSum = (double) L;
        env = 1.0f;
        for (auto& h : hist) h.fill (0.0f);
        for (int ph = 0; ph < 3; ++ph)
        {
            const double mu = 0.25 * (ph + 1);
            for (int i = 0; i < kTaps; ++i)
            {
                const double d = (double) kP + mu - (double) i;
                const double sinc = std::fabs (d) < 1.0e-9 ? 1.0 : std::sin (kPi * d) / (kPi * d);
                const double win = 0.5 * (1.0 + std::cos (kPi * d / 8.0));
                taps[(size_t) ph][(size_t) i] = (float) (sinc * win);
            }
        }
        setParams (-1.0f, 80.0f);
    }

    int latency() const { return D; }

    void setParams (float ceilingDb, float releaseMs)
    {
        ceil = dbToLin (ceilingDb);
        detect = ceil * 0.9661f;
        relCoef = (float) std::exp (-1.0 / (std::max (5.0f, releaseMs) * 0.001 * fs));
    }

    float takeMinGain() { const float g = minGain; minGain = 1.0f; return g; }

    inline void process (float& l, float& r)
    {
        const float x[2] = { l, r };
        float pk = 0.0f;
        for (int c = 0; c < 2; ++c)
        {
            auto& h = hist[(size_t) c];
            for (int i = 0; i < kTaps - 1; ++i) h[(size_t) i] = h[(size_t) i + 1];
            h[kTaps - 1] = x[c];
            pk = std::max (pk, std::fabs (h[kP + 1]));
            for (int ph = 0; ph < 3; ++ph)
            {
                float v = 0.0f;
                for (int i = 0; i < kTaps; ++i) v += taps[(size_t) ph][(size_t) i] * h[(size_t) i];
                pk = std::max (pk, std::fabs (v));
            }
        }

        // detect against a ceiling 0.3 dB lower: margin for the sinc estimator's error
        req[(size_t) reqPos] = pk > detect ? detect / pk : 1.0f;
        if (++reqPos >= W) reqPos = 0;

        float gmin = 1.0f;
        for (int i = 0; i < W; ++i) gmin = std::min (gmin, req[(size_t) i]);

        env = gmin < env ? gmin : gmin + (env - gmin) * relCoef;

        avgSum += (double) env - (double) avgBuf[(size_t) avgPos];
        avgBuf[(size_t) avgPos] = env;
        if (++avgPos >= L) avgPos = 0;
        const float g = (float) (avgSum / (double) L);
        minGain = std::min (minGain, g);

        const float outL = dl[0][(size_t) dlPos], outR = dl[1][(size_t) dlPos];
        dl[0][(size_t) dlPos] = x[0];  dl[1][(size_t) dlPos] = x[1];
        if (++dlPos >= D) dlPos = 0;

        l = clampf (outL * g, -ceil, ceil);   // safety net only; normally never engages
        r = clampf (outR * g, -ceil, ceil);
    }

private:
    double fs = 44100.0;
    int L = 0, D = 0, W = 0, dlPos = 0, reqPos = 0, avgPos = 0;
    float ceil = 0.89f, detect = 0.86f, relCoef = 0.99f, env = 1.0f, minGain = 1.0f;
    double avgSum = 0.0;
    std::vector<float> dl[2], req, avgBuf;
    std::array<std::array<float, kTaps>, 2> hist {};
    std::array<std::array<float, kTaps>, 3> taps {};
};

//==============================================================================
// ITU-R BS.1770 style K-weighted short-term (3 s) loudness
class LufsMeter
{
public:
    void prepare (double fs)
    {
        shelfC = highShelf (fs, 1681.974450955533, 3.999843853973347, 0.7071752369554196);
        hpC    = highpass  (fs, 38.13547087602444, 0.5003270373238773);
        for (int c = 0; c < 2; ++c) { shelf[c].c = shelfC; hp[c].c = hpC; shelf[c].reset(); hp[c].reset(); }
        blockLen = std::max (1, (int) (fs * 0.1));
        acc = 0.0; cnt = 0; ringN = ringPos = 0; ring.fill (0.0);
    }

    inline void push (float l, float r)
    {
        const float a = hp[0].process (shelf[0].process (l));
        const float b = hp[1].process (shelf[1].process (r));
        acc += (double) a * a + (double) b * b;
        if (++cnt >= blockLen)
        {
            ring[(size_t) ringPos] = acc / cnt;
            ringPos = (ringPos + 1) % (int) ring.size();
            ringN = std::min (ringN + 1, (int) ring.size());
            acc = 0.0; cnt = 0;
        }
    }

    float shortTerm() const
    {
        if (ringN == 0) return -70.0f;
        double s = 0.0;
        for (int i = 0; i < ringN; ++i) s += ring[(size_t) i];
        s /= ringN;
        return s <= 1.0e-10 ? -70.0f : (float) std::max (-70.0, -0.691 + 10.0 * std::log10 (s));
    }

private:
    Coeffs shelfC, hpC;
    Biquad shelf[2], hp[2];
    std::array<double, 30> ring {};
    double acc = 0.0;
    int blockLen = 4410, cnt = 0, ringN = 0, ringPos = 0;
};

//==============================================================================
class MasterEngine
{
public:
    static constexpr int kSub = 32;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        limiter.prepare (fs, 5.0f);
        multi.prepare (fs, 140.0, 3500.0);
        lufs.prepare (fs);
        for (int c = 0; c < 2; ++c)
        {
            hp1[c].reset(); hp2[c].reset(); lowS[c].reset(); highS[c].reset();
            sideHp1.reset(); sideHp2.reset();
        }
        sideHp1.c = sideHp2.c = highpass (fs, 120.0, 0.70710678);
        dry[0].assign ((size_t) limiter.latency(), 0.0f);
        dry[1].assign ((size_t) limiter.latency(), 0.0f);
        dryPos = 0;
        smoothK = (float) (1.0 - std::exp (-(double) kSub / (fs * 0.03)));
        sm = tg;
        bypassAmt = tg.bypass ? 1.0f : 0.0f;
        resetMeterAccumulators();
    }

    int latencySamples() const { return limiter.latency(); }
    void setParams (const Params& p) { tg = p; }

    Meters fetchMeters()
    {
        Meters m;
        m.inPeakDb = linToDb (inPeak);
        m.outPeakDb = linToDb (outPeak);
        m.limiterGrDb = -linToDb (limiter.takeMinGain());
        m.compGrDb = compGrMax;
        m.lufsShort = lufs.shortTerm();
        resetMeterAccumulators();
        return m;
    }

    void process (float* l, float* r, int n)
    {
        int pos = 0;
        while (pos < n)
        {
            const int len = std::min (kSub, n - pos);
            smoothStep();
            updateCoeffs();
            for (int i = 0; i < len; ++i) processSample (l[pos + i], r[pos + i]);
            pos += len;
        }
    }

private:
    void resetMeterAccumulators() { inPeak = outPeak = 0.0f; compGrMax = 0.0f; }

    static void sm1 (float& s, float t, float k) { s += (t - s) * k; }

    void smoothStep()
    {
        sm1 (sm.loudness, tg.loudness, smoothK); sm1 (sm.punch, tg.punch, smoothK);
        sm1 (sm.warmth, tg.warmth, smoothK);     sm1 (sm.width, tg.width, smoothK);
        sm1 (sm.bassDb, tg.bassDb, smoothK);     sm1 (sm.airDb, tg.airDb, smoothK);
        sm1 (sm.lowCutHz, tg.lowCutHz, smoothK); sm1 (sm.outputDb, tg.outputDb, smoothK);
        sm.ceilingDb = tg.ceilingDb; sm.releaseMs = tg.releaseMs;
        sm.bassMono = tg.bassMono;   sm.bypass = tg.bypass;
    }

    void updateCoeffs()
    {
        hpOn = tg.lowCutHz > 0.5f;
        if (hpOn)
            for (int c = 0; c < 2; ++c) hp1[c].c = hp2[c].c = highpass (fs, sm.lowCutHz, 0.70710678);
        const auto ls = lowShelf (fs, 100.0, sm.bassDb), hs = highShelf (fs, 9000.0, sm.airDb);
        for (int c = 0; c < 2; ++c) { lowS[c].c = ls; highS[c].c = hs; }
        multi.setPunch (sm.punch);
        limiter.setParams (sm.ceilingDb, sm.releaseMs);
        satDrive = 1.0f + 1.5f * sm.warmth;
        satMix = std::min (1.0f, sm.warmth * 1.5f);
        loudGain = dbToLin (sm.loudness * 12.0f);
        outGain = dbToLin (sm.outputDb);
    }

    inline void processSample (float& l, float& r)
    {
        const float inL = l, inR = r;
        inPeak = std::max (inPeak, std::max (std::fabs (inL), std::fabs (inR)));

        const size_t dp = (size_t) dryPos;
        const float dryL = dry[0][dp], dryR = dry[1][dp];
        dry[0][dp] = inL; dry[1][dp] = inR;
        if (++dryPos >= (int) dry[0].size()) dryPos = 0;

        float xl = inL, xr = inR;

        if (hpOn) { xl = hp2[0].process (hp1[0].process (xl)); xr = hp2[1].process (hp1[1].process (xr)); }
        xl = highS[0].process (lowS[0].process (xl));
        xr = highS[1].process (lowS[1].process (xr));

        multi.process (xl, xr);
        compGrMax = std::max (compGrMax, multi.maxGr());

        // Stereo width on the side signal, optionally keeping lows mono
        {
            const float m = 0.5f * (xl + xr);
            float s = 0.5f * (xl - xr);
            if (sm.bassMono) s = sideHp2.process (sideHp1.process (s));
            s *= sm.width;
            xl = m + s; xr = m - s;
        }

        // Warmth: soft saturation (unity small-signal gain, gently rounds peaks)
        if (satMix > 0.0001f)
        {
            const float d = satDrive;
            xl += satMix * (std::tanh (d * xl) / d - xl);
            xr += satMix * (std::tanh (d * xr) / d - xr);
        }

        xl *= loudGain; xr *= loudGain;
        limiter.process (xl, xr);
        xl *= outGain;  xr *= outGain;

        lufs.push (xl, xr);
        outPeak = std::max (outPeak, std::max (std::fabs (xl), std::fabs (xr)));

        // Latency-matched bypass crossfade
        const float target = sm.bypass ? 1.0f : 0.0f;
        bypassAmt += (target - bypassAmt) * 0.002f;
        if (std::fabs (target - bypassAmt) < 1.0e-4f) bypassAmt = target;
        l = xl + (dryL - xl) * bypassAmt;
        r = xr + (dryR - xr) * bypassAmt;
    }

    double fs = 44100.0;
    Params tg, sm;
    float smoothK = 0.05f;
    bool hpOn = true;
    Biquad hp1[2], hp2[2], lowS[2], highS[2], sideHp1, sideHp2;
    MultiBand multi;
    Limiter limiter;
    LufsMeter lufs;
    float satDrive = 1.0f, satMix = 0.0f, loudGain = 1.0f, outGain = 1.0f, bypassAmt = 0.0f;
    std::vector<float> dry[2];
    int dryPos = 0;
    float inPeak = 0.0f, outPeak = 0.0f, compGrMax = 0.0f;
};

} // namespace cm
