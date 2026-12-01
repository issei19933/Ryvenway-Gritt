// Ryvenway Grit — moteur granulaire sale (C++ pur, sans JUCE)
// Chaîne : entrée -> tampon circulaire -> grains -> + parasites (bruit blanc, crépitements, ronflement)
//          -> saturation -> bitcrush -> sous-échantillonnage -> coupures -> filtre -> largeur -> mix
#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <atomic>

namespace ryv
{

struct GritParams
{
    // GRAINS
    float density    = 20.0f;   // grains par seconde (1..200)
    float sizeMs     = 80.0f;   // taille d'un grain (5..500 ms)
    float spreadMs   = 250.0f;  // dispersion dans le passé (0..2000 ms)
    float pitch      = 0.0f;    // transposition (-24..+24 demi-tons)
    float pitchRand  = 0.0f;    // hauteur aléatoire (0..24 demi-tons)
    float reverse    = 0.0f;    // probabilité de grain inversé (0..1)
    float shape      = 0.2f;    // enveloppe : 0 = douce (Hann), 1 = carrée (clics)
    float feedback   = 0.0f;    // réinjection (0..0.95)
    bool  freeze     = false;   // fige le tampon
    // SALETÉ
    float drive      = 6.0f;    // dB (0..40)
    float bits       = 16.0f;   // résolution (2..16)
    float rateHz     = 48000.f; // fréquence d'échantillonnage simulée (300..48000)
    // PARASITES
    float noise      = 0.2f;    // bruit blanc (0..1)
    float noiseTone  = 0.5f;    // couleur : 0 sombre, 0.5 blanc, 1 strident
    float noiseFollow= 0.5f;    // 0 = souffle constant, 1 = le bruit suit les grains
    float crackle    = 0.1f;    // crépitements (0..1)
    float dropout    = 0.0f;    // coupures aléatoires (0..1)
    float hum        = 0.0f;    // ronflement électrique 50 Hz (0..1)
    // SORTIE
    float toneHz     = 18000.f; // filtre passe-bas (300..20000)
    float width      = 0.7f;    // largeur stéréo des grains (0..1)
    float mix        = 0.5f;    // sec / traité (0..1)
    float outDb      = 0.0f;    // gain de sortie (-24..+12)
};

// Petite file sans verrou pour l'affichage des grains dans l'interface
struct GrainViz
{
    static constexpr int size = 256;
    std::atomic<float> delay[size];   // 0 = maintenant, 1 = loin dans le passé
    std::atomic<float> pan[size];     // -1..1
    std::atomic<float> pitch[size];   // demi-tons
    std::atomic<int>   writeIndex { 0 };
    std::atomic<float> level { 0.0f };
    GrainViz() { for (int i = 0; i < size; ++i) { delay[i] = 0; pan[i] = 0; pitch[i] = 0; } }

    void push (float d, float p, float st)
    {
        const int i = writeIndex.load (std::memory_order_relaxed);
        delay[i & (size - 1)].store (d, std::memory_order_relaxed);
        pan  [i & (size - 1)].store (p, std::memory_order_relaxed);
        pitch[i & (size - 1)].store (st, std::memory_order_relaxed);
        writeIndex.store (i + 1, std::memory_order_release);
    }
};

class GritEngine
{
public:
    static constexpr int maxGrains = 96;

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 48000.0;
        int n = 1;
        while (n < (int) (sr * 6.0)) n <<= 1;          // ~6 s de mémoire
        bufL.assign ((size_t) n, 0.0f);
        bufR.assign ((size_t) n, 0.0f);
        mask = n - 1;
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        writePos = 0;
        for (auto& g : grains) g.active = false;
        untilNext = 0;
        fbL = fbR = 0; dcInL = dcInR = dcOutL = dcOutR = 0;
        holdL = holdR = 0; holdPhase = 1.0;
        nLp = 0; nLp2 = 0; crackleEnv = 0; humPhase = 0;
        dropCount = 0; dropGain = 1.0f;
        t1L = t2L = t1R = t2R = 0;
        sMix = p.mix; sOut = dbToGain (p.outDb); sNoise = noiseLevel (p.noise);
        sDrive = dbToGain (p.drive); sTone = p.toneHz;
    }

    void setParams (const GritParams& np) { p = np; }
    GrainViz& viz() { return vizData; }

    // Traitement en place : left/right peuvent être identiques (mono)
    void process (float* left, float* right, int numSamples)
    {
        if (bufL.empty()) return;
        const bool mono = (left == right);
        const float smoothK = (float) (1.0 - std::exp (-1.0 / (0.02 * sr)));

        const float targetMix   = clampf (p.mix, 0.f, 1.f);
        const float targetOut   = dbToGain (p.outDb);
        const float targetNoise = noiseLevel (p.noise);
        const float targetDrive = dbToGain (p.drive);
        const float targetTone  = clampf (p.toneHz, 200.f, (float) (0.45 * sr));

        const float sizeSamples = std::max (16.0f, p.sizeMs * 0.001f * (float) sr);
        const float overlap     = std::max (1.0f, p.density * p.sizeMs * 0.001f);
        const float grainGain   = 1.0f / std::sqrt (overlap);
        const float interval    = (float) sr / clampf (p.density, 0.5f, 400.f);

        const float q          = std::pow (2.0f, clampf (p.bits, 1.f, 24.f) - 1.0f);
        const bool  crush      = p.bits < 15.95f;
        const double holdInc   = clampf (p.rateHz, 100.f, (float) sr) / sr;

        // bruit : filtre 1 pôle pour la couleur
        const float tone = clampf (p.noiseTone, 0.f, 1.f);
        const float noiseCut = tone < 0.5f ? 150.0f * std::pow (130.0f, tone * 2.0f)            // 150 Hz -> ~20 kHz
                                           : 20.0f  * std::pow (250.0f, (tone - 0.5f) * 2.0f);  // passe-haut 20 Hz -> 5 kHz
        const float nA = 1.0f - std::exp (-2.0f * 3.14159265f * std::min (noiseCut, (float) (0.45 * sr)) / (float) sr);

        const float crackleProb = p.crackle * p.crackle * 900.0f / (float) sr;
        const float dropProb    = p.dropout * p.dropout * 6.0f / (float) sr;
        const float humInc      = (float) (50.0 / sr);
        const float fb          = clampf (p.feedback, 0.f, 0.95f);
        const float dcR         = 1.0f - (float) (2.0 * 3.14159265 * 15.0 / sr);

        float peak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            sMix   += smoothK * (targetMix   - sMix);
            sOut   += smoothK * (targetOut   - sOut);
            sNoise += smoothK * (targetNoise - sNoise);
            sDrive += smoothK * (targetDrive - sDrive);
            sTone  += smoothK * (targetTone  - sTone);

            const float dryL = left[i];
            const float dryR = mono ? dryL : right[i];

            // 1) écriture dans le tampon (+ réinjection), sauf en mode Freeze
            if (! p.freeze)
            {
                bufL[(size_t) writePos] = dryL + fb * fastTanh (fbL);
                bufR[(size_t) writePos] = dryR + fb * fastTanh (fbR);
                writePos = (writePos + 1) & mask;
            }

            // 2) déclenchement des grains
            if (--untilNext <= 0)
            {
                spawnGrain (sizeSamples);
                untilNext = std::max (1, (int) (interval * (0.5f + rnd01())));   // rythme irrégulier
            }

            // 3) lecture des grains
            float gL = 0, gR = 0, envSum = 0;
            for (auto& g : grains)
            {
                if (! g.active) continue;
                const float ph = (float) g.age / (float) g.length;
                float w = 0.5f - 0.5f * std::cos (6.2831853f * ph);
                if (p.shape > 0.001f) w = std::pow (w, 1.0f - 0.98f * clampf (p.shape, 0.f, 1.f));
                const float l = readInterp (bufL, g.pos);
                const float r = readInterp (bufR, g.pos);
                gL += l * w * g.gL;
                gR += r * w * g.gR;
                envSum += w;
                g.pos += g.inc;
                if (g.pos < 0) g.pos += (double) (mask + 1);
                if (g.pos >= (double) (mask + 1)) g.pos -= (double) (mask + 1);
                if (++g.age >= g.length) g.active = false;
            }
            gL *= grainGain; gR *= grainGain;
            const float envNorm = std::min (1.0f, envSum * grainGain);

            // 4) parasites : bruit blanc coloré, crépitements, ronflement
            float nL = rndBipolar(), nR = rndBipolar();
            nLp  += nA * (nL - nLp);
            nLp2 += nA * (nR - nLp2);
            if (tone < 0.5f) { nL = nLp; nR = nLp2; }
            else             { nL = nL - nLp; nR = nR - nLp2; }
            const float follow = clampf (p.noiseFollow, 0.f, 1.f);
            const float nGain = sNoise * ((1.0f - follow) + follow * envNorm * 1.5f);
            gL += nL * nGain;
            gR += nR * nGain;

            if (rnd01() < crackleProb)
                crackleEnv = (rnd01() < 0.5f ? -1.0f : 1.0f) * (0.2f + 0.8f * rnd01()) * (0.3f + p.crackle);
            const float cr = crackleEnv;
            crackleEnv *= 0.55f;
            gL += cr;
            gR += cr * (0.6f + 0.4f * rnd01());

            if (p.hum > 0.0005f)
            {
                humPhase += humInc; if (humPhase >= 1.0f) humPhase -= 1.0f;
                const float h = fastTanh (5.0f * std::sin (6.2831853f * humPhase)) * 0.25f * p.hum * p.hum
                              + 0.03f * p.hum * rndBipolar();
                gL += h; gR += h;
            }

            // 5) saturation asymétrique (crade)
            const float bias = 0.15f;
            const float comp = 1.0f / std::sqrt (sDrive);
            gL = (fastTanh (gL * sDrive + bias) - fastTanh (bias)) * comp;
            gR = (fastTanh (gR * sDrive + bias) - fastTanh (bias)) * comp;

            // 6) bitcrush + sous-échantillonnage (sample & hold)
            holdPhase += holdInc;
            if (holdPhase >= 1.0)
            {
                holdPhase -= 1.0;
                holdL = crush ? std::round (gL * q) / q : gL;
                holdR = crush ? std::round (gR * q) / q : gR;
            }
            gL = holdL; gR = holdR;

            // 7) coupures aléatoires (signal qui « décroche »)
            if (dropCount > 0) { --dropCount; dropGain += 0.02f * (0.0f - dropGain); }
            else
            {
                dropGain += 0.02f * (1.0f - dropGain);
                if (rnd01() < dropProb) dropCount = (int) (sr * (0.008 + 0.09 * rnd01()));
            }
            gL *= dropGain; gR *= dropGain;

            // anti-DC puis mémorisation pour la réinjection
            dcOutL = gL - dcInL + dcR * dcOutL; dcInL = gL; gL = dcOutL;
            dcOutR = gR - dcInR + dcR * dcOutR; dcInR = gR; gR = dcOutR;
            fbL = gL; fbR = gR;

            // 8) filtre de tonalité (2 pôles)
            const float tA = 1.0f - std::exp (-2.0f * 3.14159265f * sTone / (float) sr);
            t1L += tA * (gL - t1L); t2L += tA * (t1L - t2L);
            t1R += tA * (gR - t1R); t2R += tA * (t1R - t2R);
            float wL = t2L, wR = t2R;

            // 9) mix + sortie
            float oL = (dryL * (1.0f - sMix) + wL * sMix) * sOut;
            float oR = (dryR * (1.0f - sMix) + wR * sMix) * sOut;
            if (! std::isfinite (oL) || ! std::isfinite (oR)) { reset(); oL = oR = 0; }

            if (mono) left[i] = 0.5f * (oL + oR);
            else    { left[i] = oL; right[i] = oR; }
            peak = std::max (peak, std::abs (wL) + std::abs (wR));
        }
        vizData.level.store (0.5f * peak, std::memory_order_relaxed);
    }

private:
    struct Grain
    {
        bool active = false;
        double pos = 0, inc = 1;
        int length = 1, age = 0;
        float gL = 1, gR = 1;
    };

    void spawnGrain (float sizeSamples)
    {
        Grain* g = nullptr;
        for (auto& c : grains) if (! c.active) { g = &c; break; }
        if (g == nullptr) return;

        const float semis = p.pitch + p.pitchRand * rndBipolar();
        double ratio = std::pow (2.0, semis / 12.0);
        const bool rev = rnd01() < p.reverse;

        const int len = std::max (16, (int) (sizeSamples * (0.75f + 0.5f * rnd01())));
        const double bufLen = (double) (mask + 1);

        // retard de départ : dispersion aléatoire + marge pour ne pas dépasser la tête d'écriture
        const double spread = (double) p.spreadMs * 0.001 * sr * rnd01();
        double minDelay = 64.0;
        if (! rev && ratio > 1.0 && ! p.freeze) minDelay += (double) len * (ratio - 1.0);
        if (rev) minDelay += (double) len * ratio;
        double delay = std::min (bufLen * 0.9, minDelay + spread);

        double start = (double) writePos - delay;
        while (start < 0) start += bufLen;

        g->active = true;
        g->pos = start;
        g->inc = rev ? -ratio : ratio;
        g->length = len;
        g->age = 0;

        const float pan = clampf (p.width, 0.f, 1.f) * rndBipolar();
        g->gL = std::min (1.0f, 1.0f - pan);
        g->gR = std::min (1.0f, 1.0f + pan);

        vizData.push ((float) std::min (1.0, delay / std::max (1.0, 2.0 * sr)), pan, semis);
    }

    float readInterp (const std::vector<float>& b, double pos) const
    {
        const int i0 = (int) pos;
        const float f = (float) (pos - i0);
        const float a = b[(size_t) (i0 & mask)];
        const float c = b[(size_t) ((i0 + 1) & mask)];
        return a + f * (c - a);
    }

    static float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
    static float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
    static float noiseLevel (float n) { return 0.6f * n * n; }
    static float fastTanh (float x)
    {
        if (x > 4.97f) return 1.0f;
        if (x < -4.97f) return -1.0f;
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    float rnd01()      { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
    float rndBipolar() { return rnd01() * 2.0f - 1.0f; }

    GritParams p;
    GrainViz vizData;
    double sr = 48000.0;
    std::vector<float> bufL, bufR;
    int mask = 0, writePos = 0, untilNext = 0;
    Grain grains[maxGrains];
    uint32_t rng = 0x9E3779B9u;

    float fbL = 0, fbR = 0, dcInL = 0, dcInR = 0, dcOutL = 0, dcOutR = 0;
    float holdL = 0, holdR = 0; double holdPhase = 1.0;
    float nLp = 0, nLp2 = 0, crackleEnv = 0, humPhase = 0;
    int dropCount = 0; float dropGain = 1.0f;
    float t1L = 0, t2L = 0, t1R = 0, t2R = 0;
    float sMix = 0.5f, sOut = 1.0f, sNoise = 0.0f, sDrive = 1.0f, sTone = 18000.0f;
};

} // namespace ryv
