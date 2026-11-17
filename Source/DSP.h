#pragma once
// MasterChain – DSP jadro (bez zavislosti na JUCE, da sa testovat samostatne)

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <numeric>
#include <vector>

namespace mc
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

//==============================================================================
// Biquad (RBJ cookbook), stav v double kvoli presnosti pri nizkych frekvenciach
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

struct BiquadState
{
    double z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    inline float process (const BiquadCoeffs& c, float in) noexcept
    {
        const double x = in;
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }
};

// Amplitudova odozva biquadu v dB na frekvencii f
inline double magnitudeDb (const BiquadCoeffs& c, double f, double fs)
{
    const double w = 2.0 * kPi * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    const auto num = c.b0 + c.b1 * z1 + c.b2 * z2;
    const auto den = 1.0 + c.a1 * z1 + c.a2 * z2;
    return 20.0 * std::log10 (std::max (1.0e-12, std::abs (num / den)));
}

namespace design
{
    inline double clampFreq (double f, double fs) { return std::clamp (f, 5.0, fs * 0.45); }

    inline BiquadCoeffs norm (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        BiquadCoeffs c;
        c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0;
        c.a1 = a1 / a0; c.a2 = a2 / a0;
        return c;
    }

    inline BiquadCoeffs highPass (double fs, double f, double q)
    {
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        return norm ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al);
    }

    inline BiquadCoeffs peak (double fs, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        return norm (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
    }

    inline BiquadCoeffs lowShelf (double fs, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), sA = std::sqrt (A);
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        return norm (A * ((A + 1) - (A - 1) * cw + 2 * sA * al),
                     2 * A * ((A - 1) - (A + 1) * cw),
                     A * ((A + 1) - (A - 1) * cw - 2 * sA * al),
                     (A + 1) + (A - 1) * cw + 2 * sA * al,
                     -2 * ((A - 1) + (A + 1) * cw),
                     (A + 1) + (A - 1) * cw - 2 * sA * al);
    }

    inline BiquadCoeffs highShelf (double fs, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), sA = std::sqrt (A);
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        return norm (A * ((A + 1) + (A - 1) * cw + 2 * sA * al),
                     -2 * A * ((A - 1) + (A + 1) * cw),
                     A * ((A + 1) + (A - 1) * cw - 2 * sA * al),
                     (A + 1) - (A - 1) * cw + 2 * sA * al,
                     2 * ((A - 1) - (A + 1) * cw),
                     (A + 1) - (A - 1) * cw - 2 * sA * al);
    }
} // namespace design

//==============================================================================
// Kompresor pre jedno pasmo: feed-forward, soft knee, vyhladzovanie v dB
class BandCompressor
{
public:
    void prepare (double sampleRate) { fs = sampleRate; grDb = 0.0; }
    void reset() { grDb = 0.0; }

    void set (float thresholdDb, float ratio, float attackMs, float releaseMs, float makeupDb)
    {
        thr    = thresholdDb;
        slope  = 1.0f / std::max (1.0f, ratio) - 1.0f;
        atk    = std::exp (-1.0 / (std::max (0.05f, attackMs)  * 0.001 * fs));
        rel    = std::exp (-1.0 / (std::max (1.0f,  releaseMs) * 0.001 * fs));
        makeup = makeupDb;
    }

    // level = linkovana spickova uroven (max |L|,|R|); vracia linearny gain
    inline float process (float level) noexcept
    {
        const float over = gainToDb (level) - thr;
        float target;

        if (2.0f * over < -knee)                 target = 0.0f;
        else if (2.0f * std::abs (over) <= knee) { const float t = over + knee * 0.5f; target = slope * t * t / (2.0f * knee); }
        else                                     target = slope * over;

        const double c = target < grDb ? atk : rel;
        grDb = target + c * (grDb - target);
        return dbToGain ((float) grDb + makeup);
    }

    float getGainReductionDb() const noexcept { return (float) grDb; }

private:
    double fs = 44100.0, atk = 0.0, rel = 0.0, grDb = 0.0;
    float thr = 0.0f, slope = 0.0f, makeup = 0.0f, knee = 6.0f;
};

//==============================================================================
// Brickwall limiter s lookahead.
// Pozadovany gain -> klzave minimum cez okno N -> klzavy priemer cez N
// -> release. Tato kombinacia garantuje, ze gain dosiahne potrebnu hodnotu
// presne vtedy, ked oneskorena vzorka opusti delay line (ziadne pretecenie).
class LookaheadLimiter
{
public:
    void prepare (double sampleRate, double lookaheadMs)
    {
        fs = sampleRate;
        n  = std::max (1, (int) std::lround (lookaheadMs * 0.001 * fs));
        dl.assign ((size_t) n, 0.0f);
        dr.assign ((size_t) n, 0.0f);
        req.assign ((size_t) n, 1.0f);
        avg.assign ((size_t) n, 1.0f);
        sum = n; pos = 0; env = 1.0;
    }

    int getLatency() const noexcept { return n - 1; }

    void set (float ceilingDb, float releaseMs)
    {
        ceil = dbToGain (ceilingDb);
        rel  = std::exp (-1.0 / (std::max (1.0f, releaseMs) * 0.001 * fs));
    }

    inline void process (float& l, float& r, bool active) noexcept
    {
        dl[(size_t) pos] = l;
        dr[(size_t) pos] = r;

        const float pk = std::max (std::abs (l), std::abs (r));
        req[(size_t) pos] = (active && pk > ceil) ? ceil / pk : 1.0f;

        const float m = *std::min_element (req.begin(), req.end());
        sum += (double) m - avg[(size_t) pos];
        avg[(size_t) pos] = m;

        const double s = sum / n;
        env = (s < env) ? s : s + rel * (env - s);

        int rp = pos + 1;
        if (rp >= n) rp = 0;

        l = dl[(size_t) rp] * (float) env;
        r = dr[(size_t) rp] * (float) env;

        if (active)
        {
            l = std::clamp (l, -ceil, ceil);
            r = std::clamp (r, -ceil, ceil);
        }

        pos = rp;
        if (pos == 0) // obcas prepocitaj sucet, aby sa nenahromadila chyba
            sum = std::accumulate (avg.begin(), avg.end(), 0.0);
    }

    float getGain() const noexcept { return (float) env; }

private:
    double fs = 44100.0, rel = 0.0, sum = 1.0, env = 1.0;
    float ceil = 1.0f;
    int n = 1, pos = 0;
    std::vector<float> dl, dr, req, avg;
};

//==============================================================================
// Meranie hlasitosti podla ITU-R BS.1770 / EBU R128
// (Momentary 400 ms, Short-term 3 s, Integrated s gatingom -70 LUFS / -10 LU)
class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        blockLen = std::max (1, (int) std::lround (0.1 * fs));

        // K-weighting, stage 1: high shelf (+4 dB), prepocitane pre lubovolny sample rate
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (kPi * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
            shelf.b1 = 2.0 * (K * K - Vh) / a0;
            shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.a1 = 2.0 * (K * K - 1.0) / a0;
            shelf.a2 = (1.0 - K / Q + K * K) / a0;
        }
        // stage 2: high pass ~38 Hz
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (kPi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
            hp.a1 = 2.0 * (K * K - 1.0) / a0;
            hp.a2 = (1.0 - K / Q + K * K) / a0;
        }

        gated.reserve (kMaxBlocks);
        reset();
    }

    void reset()
    {
        for (auto* s : { &shL, &shR, &hpL, &hpR })
            s->reset();
        acc = 0.0; count = 0; ringPos = 0; ringCount = 0;
        std::fill (std::begin (ring), std::end (ring), 0.0);
        gated.clear();
        momentary = shortTerm = integrated = -100.0f;
    }

    inline void process (float l, float r) noexcept
    {
        const double zl = hpL.process (hp, shL.process (shelf, l));
        const double zr = hpR.process (hp, shR.process (shelf, r));
        acc += zl * zl + zr * zr;
        if (++count >= blockLen)
            finishBlock();
    }

    float getMomentary()  const noexcept { return momentary; }
    float getShortTerm()  const noexcept { return shortTerm; }
    float getIntegrated() const noexcept { return integrated; }

private:
    static constexpr int kRing = 30;                    // 30 x 100 ms = 3 s
    static constexpr size_t kMaxBlocks = 10 * 60 * 60 * 3; // 3 hodiny

    static float toLufs (double e) { return e <= 1.0e-12 ? -100.0f : (float) (-0.691 + 10.0 * std::log10 (e)); }

    double meanLast (int k) const
    {
        const int c = std::min (k, ringCount);
        if (c == 0) return 0.0;
        double s = 0.0;
        for (int i = 0; i < c; ++i)
            s += ring[(ringPos - 1 - i + kRing) % kRing];
        return s / c;
    }

    void finishBlock()
    {
        const double e = acc / count;
        acc = 0.0; count = 0;
        ring[ringPos] = e;
        ringPos = (ringPos + 1) % kRing;
        ringCount = std::min (ringCount + 1, kRing);

        const double m = meanLast (4);
        momentary = toLufs (m);
        shortTerm = toLufs (meanLast (kRing));

        if (ringCount >= 4)
        {
            if (momentary > -70.0f && gated.size() < kMaxBlocks)
                gated.push_back (m);
            computeIntegrated();
        }
    }

    void computeIntegrated()
    {
        if (gated.empty()) { integrated = -100.0f; return; }
        const double absMean = std::accumulate (gated.begin(), gated.end(), 0.0) / (double) gated.size();
        const double relGate = absMean * 0.1; // -10 LU
        double s = 0.0; size_t c = 0;
        for (double e : gated)
            if (e > relGate) { s += e; ++c; }
        integrated = c > 0 ? toLufs (s / (double) c) : -100.0f;
    }

    double fs = 48000.0;
    BiquadCoeffs shelf, hp;
    BiquadState shL, shR, hpL, hpR;
    double acc = 0.0;
    int count = 0, blockLen = 4800;
    double ring[kRing] {};
    int ringPos = 0, ringCount = 0;
    std::vector<double> gated;
    float momentary = -100.0f, shortTerm = -100.0f, integrated = -100.0f;
};

} // namespace mc
