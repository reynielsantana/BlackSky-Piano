#pragma once
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
// BlackSky Piano - motor de sintesis modelada + reproductor de samples.
// C++ puro (sin JUCE) para poder probarlo en consola y compartirlo
// entre BlackSky Piano (VST3/standalone) y BlackSky Sample.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace blacksky {

inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
inline double midiToFreq(double note) { return 440.0 * std::pow(2.0, (note - 69.0) / 12.0); }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }

enum class Instrument : int {
    GrandPiano = 0, BrightPiano, Rhodes, WarmPad, SoftStrings, SoftOrgan, SubBass, Sampled
};
inline const char* instrumentName(Instrument i) {
    switch (i) {
        case Instrument::GrandPiano: return "Piano de cola";
        case Instrument::BrightPiano: return "Piano brillante";
        case Instrument::Rhodes: return "Rhodes / EP";
        case Instrument::WarmPad: return "Pad calido";
        case Instrument::SoftStrings: return "Cuerdas suaves";
        case Instrument::SoftOrgan: return "Organo suave";
        case Instrument::SubBass: return "Bajo (split)";
        case Instrument::Sampled: return "Sample (.bspiano)";
    }
    return "?";
}

struct LayerConfig {
    bool enabled = true;
    Instrument instrument = Instrument::GrandPiano;
    float volumeDb = 0.0f;
    float pan = 0.0f;              // -1..1
    int transpose = 0;             // semitonos (incluye octavas x12)
    int keyLow = 0, keyHigh = 127; // split
    int velLow = 1, velHigh = 127;
    bool mute = false, solo = false;
    std::string samplePath;        // solo para Instrument::Sampled
};

struct Patch {
    std::string name = "Piano solo";
    std::vector<LayerConfig> layers;
    float reverb = 0.25f, chorus = 0.0f, delay = 0.0f, brightness = 0.0f; // 0..1, brillo -1..1
};

inline std::vector<Patch> factoryPatches() {
    auto L = [](Instrument i, float db = 0.f) { LayerConfig l; l.instrument = i; l.volumeDb = db; return l; };
    std::vector<Patch> p;
    { Patch x; x.name = "Piano solo"; x.layers = {L(Instrument::GrandPiano)}; x.reverb = .28f; p.push_back(x); }
    { Patch x; x.name = "Piano + Pad"; x.layers = {L(Instrument::GrandPiano), L(Instrument::WarmPad, -9)}; x.reverb = .38f; x.chorus = .25f; p.push_back(x); }
    { Patch x; x.name = "Piano + Cuerdas"; x.layers = {L(Instrument::GrandPiano), L(Instrument::SoftStrings, -11)}; x.reverb = .42f; p.push_back(x); }
    { Patch x; x.name = "Split Bajo + Piano";
      auto bass = L(Instrument::SubBass, -2); bass.keyHigh = 47; bass.transpose = -12;
      auto piano = L(Instrument::GrandPiano); piano.keyLow = 48;
      x.layers = {bass, piano}; x.reverb = .22f; p.push_back(x); }
    { Patch x; x.name = "Rhodes + Pad"; x.layers = {L(Instrument::Rhodes, -2), L(Instrument::WarmPad, -12)};
      x.reverb = .35f; x.chorus = .4f; x.delay = .18f; p.push_back(x); }
    { Patch x; x.name = "Piano brillante + Organo"; x.layers = {L(Instrument::BrightPiano), L(Instrument::SoftOrgan, -14)};
      x.reverb = .3f; p.push_back(x); }
    { Patch x; x.name = "Adoracion suave"; x.layers = {L(Instrument::GrandPiano, -2), L(Instrument::WarmPad, -8), L(Instrument::SoftStrings, -15)};
      x.reverb = .5f; x.chorus = .3f; x.delay = .12f; p.push_back(x); }
    return p;
}

// ---------- Samples (.bspiano ya decodificado a RAM) ----------
struct SampleZone {
    std::vector<float> left, right;   // PCM float, right vacio = mono
    double sampleRate = 44100.0;
    int rootNote = 60;
    int keyLow = 0, keyHigh = 127;
    int velLow = 1, velHigh = 127;
    int roundRobin = 0;
    int loopStart = -1, loopEnd = -1; // -1 = sin loop
    float fineTuneCents = 0.0f;
    float volumeDb = 0.0f, pan = 0.0f;
    float attack = 0.002f, decay = 0.0f, sustain = 1.0f, release = 0.25f; // ADSR s/nivel
    std::string fileName;
};
struct SampleInstrument {
    std::string name, author, description, sourcePath;
    std::vector<SampleZone> zones;
    bool empty() const { return zones.empty(); }
};

// ---------- Voz ----------
struct Voice {
    bool active = false, releasing = false, pedalHeld = false;
    Instrument instrument = Instrument::GrandPiano;
    int note = 60, layerIndex = 0;
    float velocity = 0.8f, gainL = 1, gainR = 1;
    double freq = 440.0, phase[16] = {}, age = 0.0, releaseAge = 0.0;
    float lpState = 0, lpState2 = 0, noiseState = 0;
    uint32_t rng = 22222;
    // sample
    const SampleZone* zone = nullptr;
    double pos = 0.0, rate = 1.0;
    float envLevel = 0.0f;
    float nextNoise() { rng = rng * 1664525u + 1013904223u; return (float)((rng >> 9) & 0x7FFFFF) / 4194304.0f - 1.0f; }
};

struct FxParams {
    float masterDb = 0.0f, reverb = 0.25f, chorus = 0.0f, delay = 0.0f;
    float brightness = 0.0f;      // -1..1
    float eqLowDb = 0.0f, eqHighDb = 0.0f;
    int globalTranspose = 0;
    float fineTuneCents = 0.0f;
};

class Engine {
public:
    void prepare(double sr) {
        sampleRate = sr;
        for (auto& v : voices) v = Voice{};
        initFx();
    }
    void setPatch(const Patch& p) { patch = p; }
    const Patch& getPatch() const { return patch; }
    void setFx(const FxParams& f) { fx = f; }
    void setSampleInstrument(std::shared_ptr<const SampleInstrument> inst) { sampleInst = std::move(inst); }
    bool hasSampleInstrument() const { return sampleInst && !sampleInst->empty(); }
    std::string sampleInstrumentName() const { return sampleInst ? sampleInst->name : std::string(); }

    void noteOn(int note, float velocity01) {
        velocity01 = clampf(velocity01, 0.01f, 1.0f);
        int vel127 = (int)std::round(velocity01 * 127.0f);
        bool anySolo = false;
        for (auto& l : patch.layers) anySolo = anySolo || (l.enabled && l.solo);
        for (int li = 0; li < (int)patch.layers.size(); ++li) {
            const auto& l = patch.layers[(size_t)li];
            if (!l.enabled || l.mute || (anySolo && !l.solo)) continue;
            if (note < l.keyLow || note > l.keyHigh) continue;
            if (vel127 < l.velLow || vel127 > l.velHigh) continue;
            int playNote = note + l.transpose + fx.globalTranspose;
            if (playNote < 0 || playNote > 127) continue;
            if (l.instrument == Instrument::Sampled) startSampleVoices(li, l, playNote, velocity01, vel127);
            else startSynthVoice(li, l, playNote, velocity01);
        }
    }
    void noteOff(int note) {
        for (auto& v : voices) {
            if (!v.active || v.releasing) continue;
            // la nota guardada ya lleva transposicion de capa; comparamos contra
            // todas las transposiciones posibles de su capa
            int li = v.layerIndex;
            int tr = (li >= 0 && li < (int)patch.layers.size()) ? patch.layers[(size_t)li].transpose : 0;
            if (v.note - tr - fx.globalTranspose != note) continue;
            if (pedalDown && isPianoLike(v.instrument)) v.pedalHeld = true;
            else { v.releasing = true; v.releaseAge = 0; }
        }
    }
    void setPedal(bool down) {
        pedalDown = down;
        if (!down) for (auto& v : voices) if (v.active && v.pedalHeld) { v.pedalHeld = false; v.releasing = true; v.releaseAge = 0; }
    }
    bool pedalIsDown() const { return pedalDown; }
    void setModWheel(float v) { modWheel = clampf(v, 0, 1); }
    void setPitchBend(float semis) { pitchBendSemis = clampf(semis, -2, 2); }
    void allNotesOff() { for (auto& v : voices) if (v.active) { v.releasing = true; v.releaseAge = 0; } pedalDown = false; }
    int activeVoices() const { int n = 0; for (auto& v : voices) n += v.active ? 1 : 0; return n; }
    float peakLevel() const { return peak; }

    // Renderiza stereo entrelazado por canales separados. Limpia (suma sobre cero).
    void render(float* outL, float* outR, int numSamples) {
        for (int i = 0; i < numSamples; ++i) { outL[i] = 0; outR[i] = 0; }
        for (auto& v : voices) if (v.active) renderVoice(v, outL, outR, numSamples);
        processFx(outL, outR, numSamples);
        float p = 0;
        for (int i = 0; i < numSamples; ++i) p = std::max(p, std::max(std::abs(outL[i]), std::abs(outR[i])));
        peak = std::max(p, peak * 0.92f);
    }

private:
    static bool isPianoLike(Instrument i) {
        return i == Instrument::GrandPiano || i == Instrument::BrightPiano || i == Instrument::Rhodes || i == Instrument::Sampled;
    }
    Voice* allocVoice() {
        for (auto& v : voices) if (!v.active) return &v;
        // roba la voz mas vieja en release, si no la mas vieja
        Voice* best = &voices[0];
        for (auto& v : voices) if (v.releasing && v.age > best->age) best = &v;
        return best;
    }
    void setupGains(Voice& v, const LayerConfig& l) {
        float g = dbToGain(l.volumeDb);
        float pan = clampf(l.pan, -1, 1);
        v.gainL = g * std::sqrt(0.5f * (1.0f - pan));
        v.gainR = g * std::sqrt(0.5f * (1.0f + pan));
    }
    void startSynthVoice(int li, const LayerConfig& l, int note, float vel) {
        Voice* v = allocVoice(); *v = Voice{};
        v->active = true; v->instrument = l.instrument; v->note = note; v->layerIndex = li;
        v->velocity = vel;
        v->freq = midiToFreq(note + fx.fineTuneCents / 100.0);
        v->rng = 22222u + (uint32_t)note * 7919u;
        setupGains(*v, l);
    }
    void startSampleVoices(int li, const LayerConfig& l, int note, float vel, int vel127) {
        if (!hasSampleInstrument()) return;
        // zonas candidatas por tecla; entre capas de velocidad que se solapan
        // hacemos crossfade triangular; round robin rota dentro del mismo grupo.
        std::vector<const SampleZone*> cand;
        for (auto& z : sampleInst->zones)
            if (note >= z.keyLow && note <= z.keyHigh && vel127 >= z.velLow && vel127 <= z.velHigh)
                cand.push_back(&z);
        if (cand.empty()) { // sin zona exacta: usa la mas cercana en tecla
            const SampleZone* best = nullptr; int bd = 999;
            for (auto& z : sampleInst->zones) {
                int d = std::abs(z.rootNote - note);
                if (d < bd) { bd = d; best = &z; }
            }
            if (best) cand.push_back(best);
        }
        // agrupa por (velLow,velHigh): elige un RR por grupo
        std::vector<const SampleZone*> chosen;
        for (auto* z : cand) {
            bool seen = false;
            for (auto* c : chosen) if (c->velLow == z->velLow && c->velHigh == z->velHigh && c->rootNote == z->rootNote) seen = true;
            if (seen) continue;
            std::vector<const SampleZone*> group;
            for (auto* g : cand) if (g->velLow == z->velLow && g->velHigh == z->velHigh && g->rootNote == z->rootNote) group.push_back(g);
            chosen.push_back(group[(size_t)(rrCounter++ % (int)group.size())]);
        }
        for (auto* z : chosen) {
            Voice* v = allocVoice(); *v = Voice{};
            v->active = true; v->instrument = Instrument::Sampled; v->note = note; v->layerIndex = li;
            v->velocity = vel; v->zone = z; v->pos = 0.0;
            double semis = (note - z->rootNote) + (z->fineTuneCents + fx.fineTuneCents) / 100.0;
            v->rate = std::pow(2.0, semis / 12.0) * (z->sampleRate / sampleRate);
            // crossfade de velocidad: peso segun posicion dentro del rango
            float w = 1.0f;
            if (chosen.size() > 1) {
                float centre = 0.5f * (z->velLow + z->velHigh);
                float half = std::max(1.0f, 0.5f * (z->velHigh - z->velLow));
                w = clampf(1.0f - std::abs(vel127 - centre) / (half * 1.6f), 0.15f, 1.0f);
            }
            setupGains(*v, l);
            float zg = dbToGain(z->volumeDb) * w;
            float pan = clampf(l.pan + z->pan, -1, 1);
            v->gainL = dbToGain(l.volumeDb) * zg * std::sqrt(0.5f * (1.0f - pan)) * 1.4142f;
            v->gainR = dbToGain(l.volumeDb) * zg * std::sqrt(0.5f * (1.0f + pan)) * 1.4142f;
            v->rng = 12345u + (uint32_t)note;
        }
    }

    float sampleAt(const std::vector<float>& buf, double pos) const {
        // interpolacion cubica Catmull-Rom
        int i = (int)pos;
        float t = (float)(pos - i);
        auto g = [&](int idx) -> float {
            if (idx < 0 || idx >= (int)buf.size()) return 0.0f;
            return buf[(size_t)idx];
        };
        float p0 = g(i - 1), p1 = g(i), p2 = g(i + 1), p3 = g(i + 2);
        return p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
    }

    void renderVoice(Voice& v, float* outL, float* outR, int n) {
        const double dt = 1.0 / sampleRate;
        const float bend = std::pow(2.0f, pitchBendSemis / 12.0f);
        for (int i = 0; i < n; ++i) {
            if (!v.active) break;
            v.age += dt;
            if (v.releasing) v.releaseAge += dt;
            float s = 0.0f;
            switch (v.instrument) {
                case Instrument::GrandPiano: case Instrument::BrightPiano: s = pianoSample(v, bend); break;
                case Instrument::Rhodes: s = rhodesSample(v, bend); break;
                case Instrument::WarmPad: s = padSample(v, bend, false); break;
                case Instrument::SoftStrings: s = padSample(v, bend, true); break;
                case Instrument::SoftOrgan: s = organSample(v, bend); break;
                case Instrument::SubBass: s = bassSample(v, bend); break;
                case Instrument::Sampled: s = sampledSample(v); break;
            }
            if (!v.active) break;
            // release global suave
            float rel = 1.0f;
            if (v.releasing) {
                double relTime = isPianoLike(v.instrument) ? 0.18 : 0.45;
                if (v.instrument == Instrument::Sampled && v.zone) relTime = std::max(0.02f, v.zone->release);
                rel = (float)std::exp(-v.releaseAge / (relTime * 0.35));
                if (rel < 0.0005f) { v.active = false; break; }
            }
            float amp = s * rel * (0.25f + 0.75f * v.velocity);
            outL[i] += amp * v.gainL;
            outR[i] += amp * v.gainR;
        }
    }

    float pianoSample(Voice& v, float bend) {
        bool bright = v.instrument == Instrument::BrightPiano;
        double f0 = v.freq * bend;
        // inarmonicidad de cuerda de piano: B crece en graves
        double B = (bright ? 0.00045 : 0.00035) * std::pow(110.0 / std::max(30.0, f0), 0.7);
        // decaimiento: graves largos, agudos cortos; mas velocidad = mas brillo y algo mas largo
        double baseDecay = clampf((float)(7.5 * std::pow(110.0 / std::max(30.0, f0), 0.45)), 0.7f, 9.0f);
        baseDecay *= 0.75 + 0.45 * v.velocity;
        int partials = f0 < 200 ? 14 : (f0 < 800 ? 11 : 8);
        double sum = 0.0;
        float brightAmt = (bright ? 1.5f : 1.0f) * (0.45f + 0.9f * v.velocity) * (1.0f + 0.6f * fx.brightness);
        for (int p = 1; p <= partials; ++p) {
            double fn = p * f0 * std::sqrt(1.0 + B * p * p);
            if (fn > sampleRate * 0.45) break;
            v.phase[p - 1] += fn / sampleRate;
            if (v.phase[p - 1] >= 1.0) v.phase[p - 1] -= std::floor(v.phase[p - 1]);
            double decay = baseDecay / (1.0 + 0.55 * (p - 1) * (bright ? 0.8 : 1.0));
            double amp = std::exp(-v.age / decay) / std::pow((double)p, 1.15) * std::pow(brightAmt, (p - 1) * 0.16);
            // doble decaimiento tipico del piano (prompt + aftersound)
            amp *= 0.72 + 0.28 * std::exp(-v.age / (baseDecay * 2.6));
            sum += amp * std::sin(2.0 * M_PI * v.phase[p - 1]);
        }
        // ataque de martillo: ruido filtrado muy corto
        if (v.age < 0.03) {
            float nz = v.nextNoise();
            v.noiseState += 0.35f * (nz - v.noiseState);
            sum += v.noiseState * 0.22 * v.velocity * std::exp(-v.age / 0.006);
        }
        if (v.age > baseDecay * 4.5 && !v.pedalHeld) v.active = false;
        // filtro suave dependiente de velocidad
        float cut = clampf(0.08f + 0.5f * v.velocity * (bright ? 1.4f : 1.0f), 0.02f, 0.95f);
        v.lpState += cut * ((float)sum - v.lpState);
        return v.lpState * 0.85f;
    }
    float rhodesSample(Voice& v, float bend) {
        double f0 = v.freq * bend;
        double decay = clampf((float)(4.5 * std::pow(220.0 / std::max(40.0, f0), 0.35)), 0.8f, 5.0f);
        const double ratios[4] = {1.0, 2.0, 3.98, 7.9};
        const double amps[4] = {1.0, 0.32, 0.20, 0.06};
        double sum = 0;
        for (int p = 0; p < 4; ++p) {
            v.phase[p] += f0 * ratios[p] / sampleRate;
            if (v.phase[p] >= 1.0) v.phase[p] -= std::floor(v.phase[p]);
            double d = decay / (1.0 + p * 1.8);
            double a = amps[p] * std::exp(-v.age / d) * (p == 0 ? 1.0 : (0.35 + 0.9 * v.velocity));
            sum += a * std::sin(2.0 * M_PI * v.phase[p]);
        }
        double trem = 0.88 + 0.12 * std::sin(2.0 * M_PI * 4.6 * v.age);
        if (v.age > decay * 4.0 && !v.pedalHeld) v.active = false;
        return (float)(sum * trem) * 0.7f;
    }
    float padSample(Voice& v, float bend, bool strings) {
        double f0 = v.freq * bend;
        double attack = strings ? 0.35 : 0.7;
        double env = std::min(1.0, v.age / attack);
        env = env * env * (3 - 2 * env);
        double vib = 1.0 + (strings ? 0.004 + 0.006 * modWheel : 0.0015) * std::sin(2.0 * M_PI * 5.2 * v.age);
        double sum = 0;
        const double detunes[3] = {-0.004, 0.0, 0.0045};
        for (int o = 0; o < 3; ++o) {
            v.phase[o] += f0 * vib * (1.0 + detunes[o]) / sampleRate;
            if (v.phase[o] >= 1.0) v.phase[o] -= std::floor(v.phase[o]);
            double ph = v.phase[o];
            double saw = 2.0 * ph - 1.0;
            sum += saw / 3.0;
        }
        float cut = strings ? 0.06f + 0.10f * v.velocity : 0.025f + 0.05f * v.velocity;
        cut *= (1.0f + 0.7f * fx.brightness);
        v.lpState += clampf(cut, 0.005f, 0.6f) * ((float)sum - v.lpState);
        v.lpState2 += clampf(cut, 0.005f, 0.6f) * (v.lpState - v.lpState2);
        return v.lpState2 * (float)env * (strings ? 0.55f : 0.7f);
    }
    float organSample(Voice& v, float bend) {
        double f0 = v.freq * bend;
        const double draw[6] = {1.0, 2.0, 3.0, 4.0, 6.0, 8.0};
        const double amp[6] = {0.9, 0.55, 0.30, 0.22, 0.10, 0.06};
        double env = std::min(1.0, v.age / 0.02);
        double sum = 0;
        for (int p = 0; p < 6; ++p) {
            if (f0 * draw[p] > sampleRate * 0.45) break;
            v.phase[p] += f0 * draw[p] / sampleRate;
            if (v.phase[p] >= 1.0) v.phase[p] -= std::floor(v.phase[p]);
            sum += amp[p] * std::sin(2.0 * M_PI * v.phase[p]);
        }
        return (float)(sum * env) * 0.42f;
    }
    float bassSample(Voice& v, float bend) {
        double f0 = v.freq * bend;
        v.phase[0] += f0 / sampleRate; if (v.phase[0] >= 1.0) v.phase[0] -= 1.0;
        v.phase[1] += 2.0 * f0 / sampleRate; if (v.phase[1] >= 1.0) v.phase[1] -= std::floor(v.phase[1]);
        double env = std::min(1.0, v.age / 0.008) * (0.75 + 0.25 * std::exp(-v.age / 0.6));
        return (float)((std::sin(2.0 * M_PI * v.phase[0]) + 0.25 * std::sin(2.0 * M_PI * v.phase[1])) * env) * 0.8f;
    }
    float sampledSample(Voice& v) {
        const SampleZone* z = v.zone;
        if (!z || z->left.empty()) { v.active = false; return 0; }
        double len = (double)z->left.size();
        if (v.pos >= len - 2) {
            if (z->loopStart >= 0 && z->loopEnd > z->loopStart && !v.releasing) v.pos = z->loopStart + (v.pos - z->loopEnd);
            else { v.active = false; return 0; }
        }
        if (z->loopStart >= 0 && z->loopEnd > z->loopStart && v.pos >= z->loopEnd && !v.releasing)
            v.pos = z->loopStart + (v.pos - z->loopEnd);
        float s = sampleAt(z->left, v.pos);
        if (!z->right.empty()) s = 0.5f * (s + sampleAt(z->right, v.pos));
        v.pos += v.rate * std::pow(2.0, pitchBendSemis / 12.0);
        // ADSR simple
        float target;
        if (v.age < z->attack) target = z->attack > 0 ? (float)(v.age / z->attack) : 1.0f;
        else if (z->decay > 0 && v.age < z->attack + z->decay)
            target = 1.0f - (1.0f - z->sustain) * (float)((v.age - z->attack) / z->decay);
        else target = z->decay > 0 ? z->sustain : 1.0f;
        v.envLevel = target;
        return s * v.envLevel;
    }

    // ---------- FX ----------
    struct Biquad { float b0=1,b1=0,b2=0,a1=0,a2=0,x1=0,x2=0,y1=0,y2=0;
        float process(float x){ float y=b0*x+b1*x1+b2*x2-a1*y1-a2*y2; x2=x1;x1=x;y2=y1;y1=y; return y; } };
    struct Comb { std::vector<float> buf; size_t idx=0; float store=0;
        float process(float x,float fb,float damp){ float y=buf[idx]; store=y*(1-damp)+store*damp; buf[idx]=x+store*fb; idx=(idx+1)%buf.size(); return y; } };
    struct Allpass { std::vector<float> buf; size_t idx=0;
        float process(float x){ float y=buf[idx]; float out=-x+y*0.5f; buf[idx]=x+y*0.5f; idx=(idx+1)%buf.size(); return out; } };
    void initFx() {
        auto scale = [&](int n){ return std::max(16,(int)std::round(n*sampleRate/44100.0)); };
        const int combT[8]={1116,1188,1277,1356,1422,1491,1557,1617};
        for(int c=0;c<2;++c){ for(int i=0;i<8;++i){ combs[c][i].buf.assign((size_t)scale(combT[i]+c*23),0); combs[c][i].idx=0; combs[c][i].store=0; }
            const int apT[4]={556,441,341,225};
            for(int i=0;i<4;++i){ allpasses[c][i].buf.assign((size_t)scale(apT[i]+c*17),0); allpasses[c][i].idx=0; } }
        delayBufL.assign((size_t)sampleRate*2,0); delayBufR.assign((size_t)sampleRate*2,0); delayIdx=0;
        chorusBufL.assign((size_t)sampleRate/10,0); chorusBufR.assign((size_t)sampleRate/10,0); chorusIdx=0;
        compEnv=0;
    }
    void setShelf(Biquad& b, bool low, float db) {
        double A=std::pow(10.0,db/40.0), w=2*M_PI*(low?180.0:6500.0)/sampleRate;
        double alpha=std::sin(w)/2*std::sqrt(2.0), cw=std::cos(w), sq=2*std::sqrt(A)*alpha;
        double b0,b1,b2,a0,a1,a2;
        if(low){ b0=A*((A+1)-(A-1)*cw+sq); b1=2*A*((A-1)-(A+1)*cw); b2=A*((A+1)-(A-1)*cw-sq);
                 a0=(A+1)+(A-1)*cw+sq; a1=-2*((A-1)+(A+1)*cw); a2=(A+1)+(A-1)*cw-sq; }
        else { b0=A*((A+1)+(A-1)*cw+sq); b1=-2*A*((A-1)+(A+1)*cw); b2=A*((A+1)+(A-1)*cw-sq);
               a0=(A+1)-(A-1)*cw+sq; a1=2*((A-1)-(A+1)*cw); a2=(A+1)-(A-1)*cw-sq; }
        b.b0=(float)(b0/a0); b.b1=(float)(b1/a0); b.b2=(float)(b2/a0); b.a1=(float)(a1/a0); b.a2=(float)(a2/a0);
    }
    void processFx(float* L, float* R, int n) {
        setShelf(eqLowL,true,fx.eqLowDb); setShelf(eqLowR,true,fx.eqLowDb);
        setShelf(eqHighL,false,fx.eqHighDb+fx.brightness*4.0f); setShelf(eqHighR,false,fx.eqHighDb+fx.brightness*4.0f);
        float master = dbToGain(fx.masterDb);
        int delaySamples = (int)(sampleRate*0.34);
        for (int i=0;i<n;++i) {
            float l=eqHighL.process(eqLowL.process(L[i]));
            float r=eqHighR.process(eqLowR.process(R[i]));
            // chorus
            if (fx.chorus>0.001f) {
                chorusPhase += 0.55/sampleRate; if(chorusPhase>=1)chorusPhase-=1;
                double mod=0.5+0.5*std::sin(2*M_PI*chorusPhase);
                int d=(int)(sampleRate*(0.008+0.010*mod));
                size_t sz=chorusBufL.size();
                float cl=chorusBufL[(chorusIdx+sz-(size_t)d)%sz];
                float cr=chorusBufR[(chorusIdx+sz-(size_t)(d*0.85))%sz];
                chorusBufL[chorusIdx]=l; chorusBufR[chorusIdx]=r; chorusIdx=(chorusIdx+1)%sz;
                l+=cl*fx.chorus*0.55f; r+=cr*fx.chorus*0.55f;
            }
            // delay con realimentacion
            if (fx.delay>0.001f) {
                size_t sz=delayBufL.size();
                float dl=delayBufL[(delayIdx+sz-(size_t)delaySamples)%sz];
                float dr=delayBufR[(delayIdx+sz-(size_t)(delaySamples*0.75))%sz];
                delayBufL[delayIdx]=l+dr*0.34f; delayBufR[delayIdx]=r+dl*0.34f; delayIdx=(delayIdx+1)%sz;
                l+=dl*fx.delay*0.7f; r+=dr*fx.delay*0.7f;
            }
            // reverb Freeverb simplificado
            if (fx.reverb>0.001f) {
                float in=(l+r)*0.5f*0.28f;
                float wetL=0,wetR=0;
                for(int c=0;c<8;++c){ wetL+=combs[0][c].process(in,0.84f,0.28f); wetR+=combs[1][c].process(in,0.84f,0.28f); }
                wetL/=8; wetR/=8;
                for(int c=0;c<4;++c){ wetL=allpasses[0][c].process(wetL); wetR=allpasses[1][c].process(wetR); }
                l+=wetL*fx.reverb*1.5f; r+=wetR*fx.reverb*1.5f;
            }
            l*=master; r*=master;
            // compresor suave + limitador tanh
            float level=std::max(std::abs(l),std::abs(r));
            float coeff=level>compEnv?0.01f:0.0004f;
            compEnv+=coeff*(level-compEnv);
            float gr=compEnv>0.7f?0.7f/compEnv:1.0f;
            gr=1.0f-(1.0f-gr)*0.65f;
            L[i]=std::tanh(l*gr*1.05f)*0.96f;
            R[i]=std::tanh(r*gr*1.05f)*0.96f;
        }
    }

    double sampleRate = 44100.0;
    Patch patch;
    FxParams fx;
    std::vector<Voice> voices = std::vector<Voice>(160);
    std::shared_ptr<const SampleInstrument> sampleInst;
    bool pedalDown = false;
    float modWheel = 0, pitchBendSemis = 0, peak = 0;
    int rrCounter = 0;
    Comb combs[2][8]; Allpass allpasses[2][4];
    std::vector<float> delayBufL, delayBufR, chorusBufL, chorusBufR;
    size_t delayIdx=0, chorusIdx=0; double chorusPhase=0;
    Biquad eqLowL,eqLowR,eqHighL,eqHighR;
    float compEnv=0;
};

} // namespace blacksky
