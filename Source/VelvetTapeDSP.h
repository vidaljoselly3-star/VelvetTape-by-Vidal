#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace vt
{
// Nivel operativo interno: 1.0 de flujo magnético = 0.7 de señal a Drive 0.
constexpr float kOpLevel = 0.7f;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float lerpf (float a, float b, float t) noexcept { return a + (b - a) * t; }

//==============================================================================
// Biquad RBJ sin asignaciones de memoria (seguro en el hilo de audio)
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;

    void reset() noexcept { z1 = z2 = 0.0f; }

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void copyCoeffs (const Biquad& o) noexcept { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }

    void setCoeffs (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
    {
        const double inv = 1.0 / A0;
        b0 = (float) (B0 * inv); b1 = (float) (B1 * inv); b2 = (float) (B2 * inv);
        a1 = (float) (A1 * inv); a2 = (float) (A2 * inv);
    }

    void setPeak (double fs, double f, double q, double gainDb) noexcept
    {
        f = std::min (f, fs * 0.45);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = juce::MathConstants<double>::twoPi * f / fs;
        const double cw = std::cos (w0), sw = std::sin (w0), al = sw / (2.0 * q);
        setCoeffs (1.0 + al * A, -2.0 * cw, 1.0 - al * A, 1.0 + al / A, -2.0 * cw, 1.0 - al / A);
    }

    void setLowShelf (double fs, double f, double S, double gainDb) noexcept
    {
        f = std::min (f, fs * 0.45);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = juce::MathConstants<double>::twoPi * f / fs;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double al = sw * 0.5 * std::sqrt ((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
        const double tb = 2.0 * std::sqrt (A) * al;
        setCoeffs (A * ((A + 1.0) - (A - 1.0) * cw + tb),
                   2.0 * A * ((A - 1.0) - (A + 1.0) * cw),
                   A * ((A + 1.0) - (A - 1.0) * cw - tb),
                   (A + 1.0) + (A - 1.0) * cw + tb,
                   -2.0 * ((A - 1.0) + (A + 1.0) * cw),
                   (A + 1.0) + (A - 1.0) * cw - tb);
    }

    void setHighShelf (double fs, double f, double S, double gainDb) noexcept
    {
        f = std::min (f, fs * 0.45);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = juce::MathConstants<double>::twoPi * f / fs;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double al = sw * 0.5 * std::sqrt ((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
        const double tb = 2.0 * std::sqrt (A) * al;
        setCoeffs (A * ((A + 1.0) + (A - 1.0) * cw + tb),
                   -2.0 * A * ((A - 1.0) + (A + 1.0) * cw),
                   A * ((A + 1.0) + (A - 1.0) * cw - tb),
                   (A + 1.0) - (A - 1.0) * cw + tb,
                   2.0 * ((A - 1.0) - (A + 1.0) * cw),
                   (A + 1.0) - (A - 1.0) * cw - tb);
    }
};

//==============================================================================
// Saturación magnética asimétrica con histéresis (memoria direccional)
struct SatParams
{
    float asym = 0.2f, tAsym = 0.2f, norm = 1.0f, hyst = 0.1f, gDir = 1000.0f, coef = 0.1f;
};

struct TapeSat
{
    float xPrev = 0.0f, dir = 0.0f;

    void reset() noexcept { xPrev = dir = 0.0f; }

    inline float process (float x, const SatParams& p) noexcept
    {
        const float d = x - xPrev;
        xPrev = x;
        // dirección de la magnetización (signo suavizado, independiente de la frecuencia)
        dir += (std::tanh (d * p.gDir) - dir) * p.coef;
        // la curva se desplaza según el sentido: lazo de histéresis
        const float h = x - p.hyst * dir;
        return (std::tanh (h + p.asym) - p.tAsym) * p.norm;
    }
};

//==============================================================================
// Wow & Flutter: deriva lenta + flutter rápido + jitter aleatorio (interpolación Hermite)
struct WowFlutter
{
    static constexpr int N = 4096, M = N - 1;

    std::array<float, N> buf {};
    int wp = 0;
    double phW = 0.0, phF = 0.0, incW = 0.0, incF = 0.0;
    float nSlow = 0.0f, nFast = 0.0f, cSlow = 0.01f, sSlow = 1.0f, cFast = 0.1f, sFast = 1.0f;
    uint32_t rng = 12345u;

    void prepare (double fs, double wowHz, double flutHz, uint32_t seed, double phase0)
    {
        const double twoPi = juce::MathConstants<double>::twoPi;
        incW = twoPi * wowHz / fs;
        incF = twoPi * flutHz / fs;
        phW = phase0;
        phF = phase0 * 1.7;
        rng = seed;
        cSlow = 1.0f - (float) std::exp (-twoPi * 0.6 / fs);
        cFast = 1.0f - (float) std::exp (-twoPi * 25.0 / fs);
        sSlow = 0.5f * std::sqrt ((2.0f - cSlow) / cSlow) * 0.57735f;
        sFast = 0.5f * std::sqrt ((2.0f - cFast) / cFast) * 0.57735f;
        buf.fill (0.0f);
        wp = 0;
        nSlow = nFast = 0.0f;
    }

    inline float rnd() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (float) (rng & 0xFFFFFFu) / 8388608.0f - 1.0f;
    }

    inline float process (float x, float amount, float baseDelay, float fs) noexcept
    {
        buf[(size_t) wp] = x;

        nSlow += (rnd() - nSlow) * cSlow;
        nFast += (rnd() - nFast) * cFast;
        const float rs = juce::jlimit (-1.0f, 1.0f, nSlow * sSlow);
        const float rf = juce::jlimit (-1.0f, 1.0f, nFast * sFast);

        // segundos de modulación: wow 0.35 ms, deriva 0.15 ms, flutter 12 us, jitter 6 us (a 100 %)
        const float mod = amount * (0.35e-3f * (float) std::sin (phW) + 0.15e-3f * rs
                                    + 0.012e-3f * (float) std::sin (phF) + 0.006e-3f * rf) * fs;
        phW += incW; if (phW > juce::MathConstants<double>::twoPi) phW -= juce::MathConstants<double>::twoPi;
        phF += incF; if (phF > juce::MathConstants<double>::twoPi) phF -= juce::MathConstants<double>::twoPi;

        const float rp = (float) wp - (baseDelay + mod);
        const int i1 = (int) std::floor (rp);
        const float f = rp - (float) i1;
        const float ym1 = buf[(size_t) ((i1 - 1) & M)];
        const float y0  = buf[(size_t) ( i1      & M)];
        const float y1  = buf[(size_t) ((i1 + 1) & M)];
        const float y2  = buf[(size_t) ((i1 + 2) & M)];
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);

        wp = (wp + 1) & M;
        return ((c3 * f + c2) * f + c1) * f + y0;
    }
};

//==============================================================================
struct Chan
{
    Biquad pre, de, tilt, bump, hfSpeed, lowTrim, highTrim;
    TapeSat sat;
    WowFlutter wf;
    float dcX = 0.0f, dcY = 0.0f;

    void reset() noexcept
    {
        pre.reset(); de.reset(); tilt.reset(); bump.reset(); hfSpeed.reset(); lowTrim.reset(); highTrim.reset();
        sat.reset();
        dcX = dcY = 0.0f;
    }
};

//==============================================================================
class VelvetTapeDSP
{
public:
    struct Params
    {
        float drive = 3.5f;      // 0..10
        float biasPct = 0.0f;    // -50..+50
        float wowPct = 12.0f;    // 0..100
        float lowDb = 0.0f;      // -6..+6
        float highDb = 0.0f;     // -6..+6
        float mixPct = 100.0f;   // 0..100
        int   speed = 0;         // 0 = 15 IPS, 1 = 30 IPS
        int   headroom = 1;      // 0 = +4, 1 = +6, 2 = +9 dB
        bool  hq = false;
        bool  autocal = true;
        bool  bypass = false;
    };

    // Medidores (leídos por el editor)
    std::atomic<float> vuIn { 0.0f }, vuOut { 0.0f }, satAmt { 0.0f }, peakIn { 0.0f };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        osOrder = (fs >= 88200.0) ? 1 : 2;          // 4x hasta 48 kHz, 2x a partir de 88.2 kHz
        osFactor = 1 << osOrder;
        os = std::make_unique<juce::dsp::Oversampling<float>> (2, (size_t) osOrder,
                 juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        os->initProcessing ((size_t) kSub);
        osLatency = juce::roundToInt (os->getLatencyInSamples());
        d0Samples = juce::roundToInt (0.0015 * fs);

        for (auto& d : dryBuf) d.assign ((size_t) kRing, 0.0f);
        dryWp = 0;

        chans[0].wf.prepare (fs, 0.55, 9.2, 0x1234ABCDu, 0.0);
        chans[1].wf.prepare (fs, 0.63, 10.4, 0x9E3779B9u, 2.1);

        const double sm = 0.02;
        gDriveSm.reset (fs, sm); outGSm.reset (fs, sm); mixSm.reset (fs, sm);
        bypSm.reset (fs, sm); autoSm.reset (fs, 0.05);
        speedSm.reset (fs, 0.08); biasSm.reset (fs, 0.05); wowSm.reset (fs, 0.05);
        lowSm.reset (fs, 0.03); highSm.reset (fs, 0.03);

        msCoef  = 1.0f - (float) std::exp (-1.0 / (0.010 * fs));
        eCoef   = 1.0f - (float) std::exp (-1.0 / (0.400 * fs));
        compCoef = 1.0f - (float) std::exp (-1.0 / (0.100 * fs));
        envAtk  = 1.0f - (float) std::exp (-1.0 / (0.0003 * fs));
        envRel  = 1.0f - (float) std::exp (-1.0 / (0.080 * fs));
        dcR     = 1.0f - (float) (juce::MathConstants<double>::twoPi * 10.0 / fs);

        reset();
    }

    void reset()
    {
        for (auto& c : chans) c.reset();
        if (os != nullptr) os->reset();
        msIn = msOut = eIn = eOut = env = satS = peakHold = 0.0f;
        compS = compTarget = 1.0f;
        fadeState = 0; fadeCount = 0;
        hqActive = hqTarget;
    }

    void setParams (const Params& p, bool snap)
    {
        hqTarget = p.hq;
        const int h = p.headroom == 0 ? 4 : (p.headroom == 1 ? 6 : 9);
        const float spd = p.speed == 1 ? 1.0f : 0.0f;
        const float driveDb = p.drive * 1.8f;                                  // 0..+18 dB
        const float g  = dbToGain (driveDb - (float) (h - 4) - spd * 1.5f);    // más headroom o 30 IPS = más margen
        const float og = dbToGain ((float) (h - 4)) / kOpLevel;
        ratio = 1.0f + 0.06f * p.drive;                                        // compresión de transitorios 1:1 .. 1.6:1

        auto set = [snap] (auto& sm, float v)
        {
            if (snap) sm.setCurrentAndTargetValue (v); else sm.setTargetValue (v);
        };
        set (gDriveSm, g);
        set (outGSm, og);
        set (mixSm, juce::jlimit (0.0f, 1.0f, p.mixPct * 0.01f));
        set (bypSm, p.bypass ? 1.0f : 0.0f);
        set (autoSm, p.autocal ? 1.0f : 0.0f);
        set (speedSm, spd);
        set (biasSm, p.biasPct * 0.01f * 2.0f);   // -50..+50 % -> -1..+1
        set (wowSm, p.wowPct * 0.01f);
        set (lowSm, p.lowDb);
        set (highSm, p.highDb);
        if (snap) hqActive = hqTarget;
    }

    int getLatency() const noexcept { return d0Samples + (hqActive ? osLatency : 0); }

    void process (float* l, float* r, int n)
    {
        int pos = 0;
        while (pos < n)
        {
            const int m = std::min (kSub, n - pos);
            processSub (l + pos, r + pos, m);
            pos += m;
        }
    }

private:
    static constexpr int kSub = 32, kRing = 8192, kRingMask = kRing - 1, kFade = 64;
    static constexpr float kThr = 0.6f;

    double fs = 44100.0;
    int osOrder = 2, osFactor = 4, osLatency = 0, d0Samples = 66;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    bool hqActive = false, hqTarget = false;
    int fadeState = 0, fadeCount = 0;

    std::array<Chan, 2> chans;
    std::vector<float> dryBuf[2];
    int dryWp = 0;

    juce::SmoothedValue<float> gDriveSm, outGSm, mixSm, bypSm, autoSm, speedSm, biasSm, wowSm, lowSm, highSm;

    float ratio = 1.0f, env = 0.0f, envAtk = 0.1f, envRel = 0.001f, dcR = 0.999f;
    float msIn = 0.0f, msOut = 0.0f, eIn = 0.0f, eOut = 0.0f, msCoef = 0.01f, eCoef = 0.0001f, compCoef = 0.001f;
    float compS = 1.0f, compTarget = 1.0f, satS = 0.0f, peakHold = 0.0f;

    SatParams makeSat (float b, float s, double fsEff) const
    {
        SatParams p;
        p.asym  = 0.225f - 0.125f * b;                         // bias bajo = más asimetría (armónicos pares, más cálido)
        p.tAsym = std::tanh (p.asym);
        p.norm  = 1.0f / (1.0f - p.tAsym * p.tAsym);           // ganancia de pequeña señal = 1
        p.hyst  = (0.10f - 0.07f * b) * lerpf (1.0f, 0.6f, s); // bias alto / 30 IPS = lazo más estrecho
        p.gDir  = 0.02f * (float) fsEff;
        p.coef  = 1.0f - std::exp (-1.0f / (0.0001f * (float) fsEff));
        return p;
    }

    void updateFilters (float s, float b, float lowDb, float highDb)
    {
        Biquad t;
        // Pre-énfasis (antes de la cinta) y de-énfasis exactamente inverso (después)
        const double preF = lerpf (3200.0f, 9000.0f, s);   // NAB 15 IPS  ->  AES 30 IPS
        const double preG = lerpf (6.0f, 4.0f, s);
        t.setHighShelf (fs, preF, 0.7, preG);
        for (auto& c : chans) c.pre.copyCoeffs (t);
        t.setHighShelf (fs, preF, 0.7, -preG);
        for (auto& c : chans) c.de.copyCoeffs (t);

        // Bias: linealidad de agudos (bias alto = más brillo y claridad, bajo = más suave)
        t.setHighShelf (fs, 6000.0, 0.7, (double) (b * 3.0f));
        for (auto& c : chans) c.tilt.copyCoeffs (t);

        // Head bump: ~70 Hz y +2.5 dB a 15 IPS; muy leve y más alto en 30 IPS
        t.setPeak (fs, lerpf (70.0f, 110.0f, s), lerpf (0.8f, 0.7f, s), lerpf (2.5f, 0.5f, s));
        for (auto& c : chans) c.bump.copyCoeffs (t);

        // Respuesta de agudos: 15 IPS más suave, 30 IPS extendida
        t.setHighShelf (fs, 12000.0, 0.7, lerpf (-1.5f, 0.4f, s));
        for (auto& c : chans) c.hfSpeed.copyCoeffs (t);

        // Low / High Trim: shelving suave en la salida de cinta
        t.setLowShelf (fs, 120.0, 0.7, lowDb);
        for (auto& c : chans) c.lowTrim.copyCoeffs (t);
        t.setHighShelf (fs, 7000.0, 0.7, highDb);
        for (auto& c : chans) c.highTrim.copyCoeffs (t);
    }

    void switchHQ()
    {
        hqActive = hqTarget;
        if (os != nullptr) os->reset();
        for (auto& c : chans) c.sat.reset();
    }

    void processSub (float* inL, float* inR, int n)
    {
        float* io[2] = { inL, inR };

        const float s     = speedSm.skip (n);
        const float b     = juce::jlimit (-1.0f, 1.0f, biasSm.skip (n));
        const float wow   = wowSm.skip (n);
        const float lowT  = lowSm.skip (n);
        const float highT = highSm.skip (n);
        updateFilters (s, b, lowT, highT);

        if (fadeState == 0 && hqTarget != hqActive)
        {
            fadeState = 1;           // fade-out corto, cambio de modo y fade-in (sin clics)
            fadeCount = kFade;
        }

        const int lat = getLatency();
        float dryD[2][kSub];
        float w[2][kSub];
        float sumPk = 0.0f;

        // --- A: entrada, copia seca, compresión de transitorios, pre-énfasis
        for (int i = 0; i < n; ++i)
        {
            const float gd = gDriveSm.getNextValue() * kOpLevel;
            const float l = io[0][i], r = io[1][i];

            dryBuf[0][(size_t) dryWp] = l;
            dryBuf[1][(size_t) dryWp] = r;
            const size_t rp = (size_t) ((dryWp - lat) & kRingMask);
            dryD[0][i] = dryBuf[0][rp];
            dryD[1][i] = dryBuf[1][rp];
            dryWp = (dryWp + 1) & kRingMask;

            sumPk = std::max (sumPk, std::max (std::abs (l), std::abs (r)));
            const float pw = 0.5f * (l * l + r * r);
            msIn += (pw - msIn) * msCoef;
            eIn  += (pw - eIn) * eCoef;

            float xl = l * gd, xr = r * gd;
            const float pk = std::max (std::abs (xl), std::abs (xr));
            env += (pk - env) * (pk > env ? envAtk : envRel);
            if (env > kThr)
            {
                const float gr = (kThr + (env - kThr) / ratio) / env;
                xl *= gr; xr *= gr;
            }
            w[0][i] = chans[0].pre.process (xl);
            w[1][i] = chans[1].pre.process (xr);
        }

        // --- Saturación magnética (con oversampling en HQ)
        float sumX = 0.0f, sumY = 0.0f;
        {
            const SatParams sp = makeSat (b, s, fs * (hqActive ? (double) osFactor : 1.0));
            auto run = [&] (float* const* data, int num)
            {
                for (int c = 0; c < 2; ++c)
                {
                    float* d = data[c];
                    TapeSat& st = chans[(size_t) c].sat;
                    for (int i = 0; i < num; ++i)
                    {
                        const float x = d[i];
                        const float y = st.process (x, sp);
                        d[i] = y;
                        sumX += std::abs (x);
                        sumY += std::abs (y);
                    }
                }
            };

            if (hqActive && os != nullptr)
            {
                float* wp[2] = { w[0], w[1] };
                juce::dsp::AudioBlock<float> blk (wp, 2, (size_t) n);
                auto up = os->processSamplesUp (blk);
                float* upPtr[2] = { up.getChannelPointer (0), up.getChannelPointer (1) };
                run (upPtr, (int) up.getNumSamples());
                os->processSamplesDown (blk);
            }
            else
            {
                float* wp[2] = { w[0], w[1] };
                run (wp, n);
            }
        }

        // --- B: DC, de-énfasis, bias, ganancia, auto-cal, EQ de cinta, wow & flutter, mix, bypass
        const float halfPi = juce::MathConstants<float>::halfPi;
        for (int i = 0; i < n; ++i)
        {
            const float og   = outGSm.getNextValue();
            const float mixv = mixSm.getNextValue();
            const float byp  = bypSm.getNextValue();
            const float aut  = autoSm.getNextValue();
            const float wetG = std::sin (mixv * halfPi);   // mezcla de potencia constante
            const float dryG = std::cos (mixv * halfPi);

            float fg = 1.0f;
            if (fadeState == 1)      fg = (float) fadeCount / (float) kFade;
            else if (fadeState == 2) fg = 1.0f - (float) fadeCount / (float) kFade;
            if (fadeCount > 0) --fadeCount;

            compS += (compTarget - compS) * compCoef;
            const float comp = 1.0f + (compS - 1.0f) * aut;   // AUTO-CAL (auto-gain)

            float m[2];
            for (int c = 0; c < 2; ++c)
            {
                Chan& ch = chans[(size_t) c];
                const float x = w[c][i];
                const float dc = x - ch.dcX + dcR * ch.dcY;
                ch.dcX = x; ch.dcY = dc;
                m[c] = ch.tilt.process (ch.de.process (dc)) * og;
            }
            eOut += (0.5f * (m[0] * m[0] + m[1] * m[1]) - eOut) * eCoef;

            float osum = 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                Chan& ch = chans[(size_t) c];
                float x = ch.bump.process (m[c]);
                x = ch.hfSpeed.process (x);
                x = ch.lowTrim.process (x);
                x = ch.highTrim.process (x);
                x = ch.wf.process (x, wow, (float) d0Samples, (float) fs) * comp;

                const float d = dryD[c][i];
                const float outS = (byp * d + (1.0f - byp) * (d * dryG + x * wetG)) * fg;
                io[c][i] = outS;
                osum += outS * outS;
            }
            msOut += (0.5f * osum - msOut) * msCoef;
        }

        compTarget = (eIn > 1.0e-8f && eOut > 1.0e-10f) ? juce::jlimit (0.25f, 4.0f, std::sqrt (eIn / eOut)) : 1.0f;

        const float satTarget = sumX > 1.0e-9f ? juce::jlimit (0.0f, 1.0f, 1.0f - sumY / sumX) : 0.0f;
        satS += (satTarget - satS) * 0.25f;
        peakHold = std::max (peakHold * (float) std::exp (-(double) n / (0.4 * fs)), sumPk);
        vuIn.store (msIn);
        vuOut.store (msOut);
        satAmt.store (satS);
        peakIn.store (peakHold);

        if (fadeCount <= 0)
        {
            if (fadeState == 1)      { switchHQ(); fadeState = 2; fadeCount = kFade; }
            else if (fadeState == 2) { fadeState = 0; }
        }
    }
};
} // namespace vt
