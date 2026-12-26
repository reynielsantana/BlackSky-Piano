// BlackSky Piano para Android: motor C++ existente + AAudio + JNI.
// UI nativa Android (Java) porque JUCE Android no es viable en esta maquina;
// el motor blacksky::Engine es el mismo de Windows/Mac/Linux/Raspberry.
#include <jni.h>
#include <aaudio/AAudio.h>
#include <android/log.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>
#include <zlib.h>
#include "../../../../../Source/BlackSkyEngine.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "BlackSky", __VA_ARGS__)
using namespace blacksky;

namespace {
Engine engine;
std::mutex mutex;
std::vector<Patch> patches = factoryPatches();
int currentPatch = 0;
FxParams fx;
float knobMasterDb = 0, knobBrightness = 0, knobReverb = .28f, knobChorus = 0, knobDelay = 0;
int transposeSemis = 0;
std::string sampleStatus = "Sin instrumento .bspiano cargado";
AAudioStream* stream = nullptr;
double sampleRate = 48000;
std::atomic<float> peak{0};
std::atomic<bool> pedalState{false};
// metronomo
std::atomic<bool> metroOn{false};
std::atomic<double> metroBpm{72};
std::atomic<int> metroBeats{4}, beatIndex{-1};
double metroPhase = 0; int metroBeat = 0; double clickAge = 1; bool clickAccent = false;
// grabadora
std::atomic<bool> recording{false}, playing{false};
std::vector<float> recL, recR; size_t playPos = 0;

struct BankPreset { const char* category; Patch patch; };
LayerConfig bl(Instrument i, float db = 0) { LayerConfig l; l.instrument = i; l.volumeDb = db; return l; }
std::vector<BankPreset> bank() {
    using I = Instrument; std::vector<BankPreset> b;
    auto add = [&](const char* cat, const char* name, std::vector<LayerConfig> layers,
                   float rev = .3f, float cho = 0, float del = 0) {
        Patch x; x.name = name; x.layers = std::move(layers); x.reverb = rev; x.chorus = cho; x.delay = del;
        b.push_back({cat, x});
    };
    add("Piano", "Piano solo", {bl(I::GrandPiano)}, .28f);
    add("Piano", "Piano brillante", {bl(I::BrightPiano)}, .22f);
    add("Piano", "Piano + Pad", {bl(I::GrandPiano), bl(I::WarmPad, -9)}, .38f, .25f);
    add("Piano", "Piano + Cuerdas", {bl(I::GrandPiano), bl(I::SoftStrings, -11)}, .42f);
    add("Piano", u8"Adoración suave", {bl(I::GrandPiano, -2), bl(I::WarmPad, -8), bl(I::SoftStrings, -15)}, .5f, .3f, .12f);
    add(u8"Piano eléctrico", "Rhodes solo", {bl(I::Rhodes)}, .25f, .3f);
    add(u8"Piano eléctrico", "Rhodes + Pad", {bl(I::Rhodes, -2), bl(I::WarmPad, -12)}, .35f, .4f, .18f);
    add(u8"Piano eléctrico", "Rhodes + Cuerdas", {bl(I::Rhodes, -2), bl(I::SoftStrings, -13)}, .4f, .35f);
    add(u8"Órgano", u8"Órgano suave", {bl(I::SoftOrgan)}, .35f);
    add(u8"Órgano", "Piano brillante + Organo", {bl(I::BrightPiano), bl(I::SoftOrgan, -14)}, .3f);
    add(u8"Órgano", u8"Órgano + Pad", {bl(I::SoftOrgan, -2), bl(I::WarmPad, -12)}, .45f, .2f);
    add("Cuerdas", "Cuerdas suaves", {bl(I::SoftStrings)}, .45f);
    add("Cuerdas", "Cuerdas + Pad", {bl(I::SoftStrings, -2), bl(I::WarmPad, -10)}, .5f, .25f);
    add("Cuerdas", "Piano + Cuerdas", {bl(I::GrandPiano), bl(I::SoftStrings, -11)}, .42f);
    add("Pad", u8"Pad cálido", {bl(I::WarmPad)}, .5f, .3f);
    add("Pad", "Pad + Cuerdas", {bl(I::WarmPad, -2), bl(I::SoftStrings, -12)}, .55f, .3f);
    add("Pad", "Piano + Pad", {bl(I::GrandPiano), bl(I::WarmPad, -9)}, .38f, .25f);
    add("Bajo", "Bajo solo", {bl(I::SubBass)}, .08f);
    { auto bass = bl(I::SubBass, -2); bass.keyHigh = 47; bass.transpose = -12;
      auto piano = bl(I::GrandPiano); piano.keyLow = 48;
      add("Bajo", "Split Bajo + Piano", {bass, piano}, .22f);
      auto rhodes = bl(I::Rhodes); rhodes.keyLow = 48;
      add("Bajo", "Split Bajo + Rhodes", {bass, rhodes}, .25f, .3f); }
    add("Sample", "Sample solo", {bl(I::Sampled)}, .25f);
    add("Sample", "Sample + Pad", {bl(I::Sampled), bl(I::WarmPad, -12)}, .4f, .2f);
    add("Sample", "Sample + Cuerdas", {bl(I::Sampled), bl(I::SoftStrings, -13)}, .42f);
    return b;
}
void applyFxLocked() {
    fx.masterDb = knobMasterDb; fx.brightness = knobBrightness;
    fx.reverb = knobReverb; fx.chorus = knobChorus; fx.delay = knobDelay;
    fx.globalTranspose = transposeSemis;
    engine.setFx(fx);
}
void selectPatchLocked(int idx) {
    if (patches.empty()) return;
    currentPatch = ((idx % (int)patches.size()) + (int)patches.size()) % (int)patches.size();
    engine.allNotesOff();
    engine.setPatch(patches[(size_t)currentPatch]);
    knobReverb = patches[(size_t)currentPatch].reverb;
    knobChorus = patches[(size_t)currentPatch].chorus;
    knobDelay = patches[(size_t)currentPatch].delay;
    knobBrightness = patches[(size_t)currentPatch].brightness;
    applyFxLocked();
}
std::string jsonEscape(const std::string& s) {
    std::string o; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char)c >= 0x20) o += c; } return o;
}
// ---- ZIP minimo (stored + deflate via zlib) para .bspiano ----
uint16_t rd16(const uint8_t* p) { return p[0] | (p[1] << 8); }
uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
bool zipRead(const std::vector<uint8_t>& zip, const std::string& name, std::vector<uint8_t>& out) {
    if (zip.size() < 22) return false;
    size_t eocd = zip.size() - 22;
    while (eocd > 0 && rd32(&zip[eocd]) != 0x06054b50) --eocd;
    if (rd32(&zip[eocd]) != 0x06054b50) return false;
    uint32_t cdOff = rd32(&zip[eocd + 16]); int count = rd16(&zip[eocd + 10]);
    size_t p = cdOff;
    for (int i = 0; i < count && p + 46 <= zip.size(); ++i) {
        if (rd32(&zip[p]) != 0x02014b50) return false;
        uint16_t method = rd16(&zip[p + 10]);
        uint32_t compSize = rd32(&zip[p + 20]), rawSize = rd32(&zip[p + 24]);
        uint16_t nameLen = rd16(&zip[p + 28]), extraLen = rd16(&zip[p + 30]), commentLen = rd16(&zip[p + 32]);
        uint32_t localOff = rd32(&zip[p + 42]);
        std::string entry((const char*)&zip[p + 46], nameLen);
        if (entry == name) {
            if (localOff + 30 > zip.size() || rd32(&zip[localOff]) != 0x04034b50) return false;
            size_t dataOff = localOff + 30 + rd16(&zip[localOff + 26]) + rd16(&zip[localOff + 28]);
            if (dataOff + compSize > zip.size()) return false;
            if (method == 0) { out.assign(zip.begin() + dataOff, zip.begin() + dataOff + compSize); return true; }
            if (method == 8) {
                out.resize(rawSize);
                z_stream zs{}; zs.next_in = const_cast<Bytef*>(&zip[dataOff]); zs.avail_in = compSize;
                zs.next_out = out.data(); zs.avail_out = rawSize;
                if (inflateInit2(&zs, -15) != Z_OK) return false;
                int r = inflate(&zs, Z_FINISH); inflateEnd(&zs);
                return r == Z_STREAM_END || r == Z_OK;
            }
            return false;
        }
        p += 46 + nameLen + extraLen + commentLen;
    }
    return false;
}
// ---- WAV PCM 16/24/32 float ----
bool parseWav(const std::vector<uint8_t>& w, SampleZone& z) {
    if (w.size() < 44 || memcmp(w.data(), "RIFF", 4) || memcmp(w.data() + 8, "WAVE", 4)) return false;
    int fmt = 1, chans = 1, bits = 16; uint32_t rate = 44100;
    size_t p = 12; const uint8_t* data = nullptr; uint32_t dataSize = 0;
    while (p + 8 <= w.size()) {
        uint32_t sz = rd32(&w[p + 4]);
        if (!memcmp(&w[p], "fmt ", 4) && p + 8 + 16 <= w.size()) {
            fmt = rd16(&w[p + 8]); chans = rd16(&w[p + 10]); rate = rd32(&w[p + 12]); bits = rd16(&w[p + 22]);
        } else if (!memcmp(&w[p], "data", 4)) { data = &w[p + 8]; dataSize = std::min<uint32_t>(sz, (uint32_t)(w.size() - p - 8)); }
        p += 8 + sz + (sz & 1);
    }
    if (!data || chans < 1 || chans > 2) return false;
    int bytes = bits / 8; if (bytes < 2 || bytes > 4) return false;
    size_t frames = dataSize / (size_t)(bytes * chans);
    if (frames == 0 || frames > rate * 120) return false;
    z.left.resize(frames); if (chans > 1) z.right.resize(frames);
    for (size_t i = 0; i < frames; ++i) for (int c = 0; c < chans; ++c) {
        const uint8_t* s = data + (i * chans + c) * bytes; float v = 0;
        if (fmt == 3 && bits == 32) memcpy(&v, s, 4);
        else if (bits == 16) v = (int16_t)rd16(s) / 32768.f;
        else if (bits == 24) { int32_t x = s[0] | (s[1] << 8) | (s[2] << 16); if (x & 0x800000) x -= 0x1000000; v = x / 8388608.f; }
        else if (bits == 32) v = (int32_t)rd32(s) / 2147483648.f;
        (c == 0 ? z.left : z.right)[i] = v;
    }
    z.sampleRate = rate; return true;
}
// ---- JSON minimo: busca "clave": valor dentro de un objeto plano ----
double jsonNum(const std::string& s, const char* key, double def) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = s.find(pat); if (p == std::string::npos) return def;
    p = s.find(':', p + pat.size()); if (p == std::string::npos) return def;
    return strtod(s.c_str() + p + 1, nullptr);
}
std::string jsonStr(const std::string& s, const char* key, const std::string& def = "") {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = s.find(pat); if (p == std::string::npos) return def;
    p = s.find(':', p + pat.size()); if (p == std::string::npos) return def;
    p = s.find('"', p); if (p == std::string::npos) return def;
    std::string o; for (size_t i = p + 1; i < s.size() && s[i] != '"'; ++i) { if (s[i] == '\\' && i + 1 < s.size()) ++i; o += s[i]; }
    return o;
}
bool jsonBool(const std::string& s, const char* key, bool def) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = s.find(pat); if (p == std::string::npos) return def;
    p = s.find(':', p + pat.size()); if (p == std::string::npos) return def;
    while (p + 1 < s.size() && (s[p + 1] == ' ' || s[p + 1] == '\t')) ++p;
    return s.compare(p + 1, 4, "true") == 0;
}
// objetos de primer nivel dentro de "clave": [ {...}, {...} ]
std::vector<std::string> jsonObjects(const std::string& s, const char* key) {
    std::vector<std::string> out;
    std::string pat = std::string("\"") + key + "\"";
    size_t p = s.find(pat); if (p == std::string::npos) return out;
    p = s.find('[', p); if (p == std::string::npos) return out;
    int depth = 0; size_t start = 0; bool inStr = false;
    for (size_t i = p; i < s.size(); ++i) {
        char c = s[i];
        if (inStr) { if (c == '\\') ++i; else if (c == '"') inStr = false; continue; }
        if (c == '"') inStr = true;
        else if (c == '{') { if (depth == 0) start = i; ++depth; }
        else if (c == '}') { if (--depth == 0) out.push_back(s.substr(start, i - start + 1)); }
        else if (c == ']' && depth == 0) break;
    }
    return out;
}

aaudio_data_callback_result_t audioCallback(AAudioStream*, void*, void* audioData, int32_t numFrames) {
    std::vector<float> L((size_t)numFrames), R((size_t)numFrames);
    {
        std::lock_guard<std::mutex> lock(mutex);
        engine.render(L.data(), R.data(), numFrames);
        if (metroOn.load()) {
            double spb = 60.0 / metroBpm.load();
            for (int i = 0; i < numFrames; ++i) {
                metroPhase += 1.0 / sampleRate;
                if (metroPhase >= spb) { metroPhase -= spb; metroBeat = (metroBeat + 1) % std::max(1, metroBeats.load()); clickAge = 0; clickAccent = metroBeat == 0; beatIndex = metroBeat; }
                if (clickAge < 0.05) {
                    double f = clickAccent ? 1560 : 1040;
                    float c = (float)(std::sin(2 * M_PI * f * clickAge) * std::exp(-clickAge / 0.012) * 0.35);
                    L[(size_t)i] += c; R[(size_t)i] += c; clickAge += 1.0 / sampleRate;
                }
            }
        }
        if (playing.load()) {
            for (int i = 0; i < numFrames && playPos < recL.size(); ++i, ++playPos) {
                L[(size_t)i] += recL[playPos]; R[(size_t)i] += recR[playPos];
            }
            if (playPos >= recL.size()) playing = false;
        }
        if (recording.load() && recL.size() < (size_t)(sampleRate * 1800)) {
            recL.insert(recL.end(), L.begin(), L.end());
            recR.insert(recR.end(), R.begin(), R.end());
        }
    }
    float* out = (float*)audioData; float pk = 0;
    for (int i = 0; i < numFrames; ++i) {
        out[i * 2] = L[(size_t)i]; out[i * 2 + 1] = R[(size_t)i];
        pk = std::max(pk, std::max(std::abs(L[(size_t)i]), std::abs(R[(size_t)i])));
    }
    peak = std::max(pk, peak.load() * 0.9f);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
} // namespace

extern "C" {
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeInit(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex);
    engine.prepare(sampleRate);
    selectPatchLocked(0);
}
JNIEXPORT jboolean JNICALL Java_com_blacksky_piano_Native_nativeStartAudio(JNIEnv*, jobject) {
    if (stream) return JNI_TRUE;
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return JNI_FALSE;
    AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_EXCLUSIVE);
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setDataCallback(b, audioCallback, nullptr);
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &stream);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK || !stream) { stream = nullptr; return JNI_FALSE; }
    sampleRate = AAudioStream_getSampleRate(stream);
    int32_t burst = AAudioStream_getFramesPerBurst(stream);
    if (burst > 0) AAudioStream_setBufferSizeInFrames(stream, burst * 2);
    { std::lock_guard<std::mutex> lock(mutex); engine.prepare(sampleRate); selectPatchLocked(currentPatch); }
    LOGI("AAudio %d Hz burst %d buffer %d", (int)sampleRate, burst, AAudioStream_getBufferSizeInFrames(stream));
    return AAudioStream_requestStart(stream) == AAUDIO_OK ? JNI_TRUE : JNI_FALSE;
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeStopAudio(JNIEnv*, jobject) {
    if (stream) { AAudioStream_requestStop(stream); AAudioStream_close(stream); stream = nullptr; }
}
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativeSampleRate(JNIEnv*, jobject) { return (jint)sampleRate; }
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativeBufferFrames(JNIEnv*, jobject) {
    return stream ? AAudioStream_getBufferSizeInFrames(stream) : 0;
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeNoteOn(JNIEnv*, jobject, jint n, jfloat v) {
    std::lock_guard<std::mutex> lock(mutex); engine.noteOn(n, v);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeNoteOff(JNIEnv*, jobject, jint n) {
    std::lock_guard<std::mutex> lock(mutex); engine.noteOff(n);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativePedal(JNIEnv*, jobject, jboolean d) {
    pedalState = d; std::lock_guard<std::mutex> lock(mutex); engine.setPedal(d);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativePitchBend(JNIEnv*, jobject, jfloat s) {
    std::lock_guard<std::mutex> lock(mutex); engine.setPitchBend(s);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeModWheel(JNIEnv*, jobject, jfloat v) {
    std::lock_guard<std::mutex> lock(mutex); engine.setModWheel(v);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeAllNotesOff(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex); engine.allNotesOff();
}
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativePatchCount(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex); return (jint)patches.size();
}
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativeCurrentPatch(JNIEnv*, jobject) { return currentPatch; }
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativePatchName(JNIEnv* env, jobject, jint i) {
    std::lock_guard<std::mutex> lock(mutex);
    std::string n = (i >= 0 && i < (int)patches.size()) ? patches[(size_t)i].name : "";
    return env->NewStringUTF(n.c_str());
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeSelectPatch(JNIEnv*, jobject, jint i) {
    std::lock_guard<std::mutex> lock(mutex); selectPatchLocked(i);
}
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativeBankCount(JNIEnv*, jobject) { return (jint)bank().size(); }
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeBankName(JNIEnv* env, jobject, jint i) {
    auto b = bank(); return env->NewStringUTF(i >= 0 && i < (int)b.size() ? b[(size_t)i].patch.name.c_str() : "");
}
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeBankCategory(JNIEnv* env, jobject, jint i) {
    auto b = bank(); return env->NewStringUTF(i >= 0 && i < (int)b.size() ? b[(size_t)i].category : "");
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeLoadBank(JNIEnv*, jobject, jint i) {
    auto b = bank(); if (i < 0 || i >= (int)b.size()) return;
    std::lock_guard<std::mutex> lock(mutex);
    for (int j = 0; j < (int)patches.size(); ++j)
        if (patches[(size_t)j].name == b[(size_t)i].patch.name) { selectPatchLocked(j); return; }
    if ((int)patches.size() < 128) patches.push_back(b[(size_t)i].patch);
    selectPatchLocked((int)patches.size() - 1);
}
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeLayersJson(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(mutex);
    std::string o = "[";
    if (!patches.empty()) {
        auto& p = patches[(size_t)currentPatch];
        for (size_t i = 0; i < p.layers.size(); ++i) {
            auto& l = p.layers[i];
            char buf[512];
            snprintf(buf, sizeof(buf),
                "%s{\"instrument\":%d,\"name\":\"%s\",\"volumeDb\":%.2f,\"pan\":%.2f,\"transpose\":%d,"
                "\"keyLow\":%d,\"keyHigh\":%d,\"mute\":%s,\"solo\":%s,\"enabled\":%s}",
                i ? "," : "", (int)l.instrument, jsonEscape(instrumentName(l.instrument)).c_str(),
                l.volumeDb, l.pan, l.transpose, l.keyLow, l.keyHigh,
                l.mute ? "true" : "false", l.solo ? "true" : "false", l.enabled ? "true" : "false");
            o += buf;
        }
    }
    o += "]";
    return env->NewStringUTF(o.c_str());
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeSetLayer(JNIEnv*, jobject, jint i, jfloat volDb, jboolean mute, jboolean solo) {
    std::lock_guard<std::mutex> lock(mutex);
    if (patches.empty() || i < 0 || i >= (int)patches[(size_t)currentPatch].layers.size()) return;
    auto& l = patches[(size_t)currentPatch].layers[(size_t)i];
    l.volumeDb = volDb; l.mute = mute; l.solo = solo;
    engine.setPatch(patches[(size_t)currentPatch]);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeAddLayer(JNIEnv*, jobject, jint instrument) {
    std::lock_guard<std::mutex> lock(mutex);
    if (patches.empty() || patches[(size_t)currentPatch].layers.size() >= 8) return;
    patches[(size_t)currentPatch].layers.push_back(bl((Instrument)std::max(0, std::min(7, (int)instrument)), -6));
    engine.setPatch(patches[(size_t)currentPatch]);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeRemoveLayer(JNIEnv*, jobject, jint i) {
    std::lock_guard<std::mutex> lock(mutex);
    if (patches.empty()) return;
    auto& ls = patches[(size_t)currentPatch].layers;
    if (i < 0 || i >= (int)ls.size() || ls.size() <= 1) return;
    ls.erase(ls.begin() + i);
    engine.setPatch(patches[(size_t)currentPatch]);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeSplitAt(JNIEnv*, jobject, jint note) {
    std::lock_guard<std::mutex> lock(mutex);
    if (patches.empty()) return;
    auto& ls = patches[(size_t)currentPatch].layers;
    if (ls.size() >= 2) { ls[0].keyHigh = note - 1; ls[1].keyLow = note; }
    engine.setPatch(patches[(size_t)currentPatch]);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeSetFx(JNIEnv*, jobject, jfloat master, jfloat bright, jfloat rev, jfloat cho, jfloat del) {
    std::lock_guard<std::mutex> lock(mutex);
    knobMasterDb = master; knobBrightness = bright; knobReverb = rev; knobChorus = cho; knobDelay = del;
    if (!patches.empty()) {
        auto& p = patches[(size_t)currentPatch];
        p.reverb = rev; p.chorus = cho; p.delay = del; p.brightness = bright;
    }
    applyFxLocked();
}
JNIEXPORT jfloatArray JNICALL Java_com_blacksky_piano_Native_nativeFxValues(JNIEnv* env, jobject) {
    jfloatArray a = env->NewFloatArray(5);
    float v[5] = {knobMasterDb, knobBrightness, knobReverb, knobChorus, knobDelay};
    env->SetFloatArrayRegion(a, 0, 5, v); return a;
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeSetTranspose(JNIEnv*, jobject, jint s) {
    std::lock_guard<std::mutex> lock(mutex); transposeSemis = std::max(-24, std::min(24, (int)s)); applyFxLocked();
}
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativeTranspose(JNIEnv*, jobject) { return transposeSemis; }
JNIEXPORT jfloat JNICALL Java_com_blacksky_piano_Native_nativePeak(JNIEnv*, jobject) { return peak.load(); }
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativeVoices(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex); return engine.activeVoices();
}
JNIEXPORT jboolean JNICALL Java_com_blacksky_piano_Native_nativePedalState(JNIEnv*, jobject) { return pedalState.load(); }
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeSampleStatus(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(mutex); return env->NewStringUTF(sampleStatus.c_str());
}
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeLoadBspiano(JNIEnv* env, jobject, jstring pathJ) {
    const char* pathC = env->GetStringUTFChars(pathJ, nullptr);
    std::string path = pathC ? pathC : ""; env->ReleaseStringUTFChars(pathJ, pathC);
    std::ifstream in(path, std::ios::binary);
    if (!in) return env->NewStringUTF(u8"No se encontró el archivo .bspiano");
    std::vector<uint8_t> zip((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<uint8_t> manifestBytes;
    if (!zipRead(zip, "manifest.json", manifestBytes))
        return env->NewStringUTF(u8"Archivo .bspiano inválido: falta manifest.json");
    std::string manifest(manifestBytes.begin(), manifestBytes.end());
    if (jsonStr(manifest, "format") != "bspiano")
        return env->NewStringUTF(u8"Archivo .bspiano inválido: formato no reconocido");
    auto inst = std::make_shared<SampleInstrument>();
    inst->name = jsonStr(manifest, "name", "Sin nombre");
    inst->author = jsonStr(manifest, "author");
    inst->description = jsonStr(manifest, "description");
    inst->sourcePath = path;
    for (auto& zo : jsonObjects(manifest, "zones")) {
        SampleZone z;
        std::string file = jsonStr(zo, "file");
        std::vector<uint8_t> wav;
        if (!zipRead(zip, file, wav)) return env->NewStringUTF(("Falta dentro del paquete: " + file).c_str());
        if (!parseWav(wav, z)) return env->NewStringUTF(("Sample ilegible (se espera WAV): " + file).c_str());
        z.fileName = file;
        z.rootNote = (int)jsonNum(zo, "rootNote", 60);
        z.keyLow = (int)jsonNum(zo, "keyLow", 0); z.keyHigh = (int)jsonNum(zo, "keyHigh", 127);
        z.velLow = (int)jsonNum(zo, "velLow", 1); z.velHigh = (int)jsonNum(zo, "velHigh", 127);
        z.roundRobin = (int)jsonNum(zo, "roundRobin", 0);
        z.loopStart = (int)jsonNum(zo, "loopStart", -1); z.loopEnd = (int)jsonNum(zo, "loopEnd", -1);
        z.fineTuneCents = (float)jsonNum(zo, "fineTuneCents", 0);
        z.volumeDb = (float)jsonNum(zo, "volumeDb", 0); z.pan = (float)jsonNum(zo, "pan", 0);
        z.attack = (float)jsonNum(zo, "attack", .002); z.decay = (float)jsonNum(zo, "decay", 0);
        z.sustain = (float)jsonNum(zo, "sustain", 1); z.release = (float)jsonNum(zo, "release", .25);
        inst->zones.push_back(std::move(z));
    }
    if (inst->zones.empty()) return env->NewStringUTF("El instrumento no tiene zonas/samples.");
    std::string msg = inst->name + " (" + std::to_string(inst->zones.size()) + " zonas)";
    { std::lock_guard<std::mutex> lock(mutex); engine.setSampleInstrument(inst); sampleStatus = msg; }
    return env->NewStringUTF(msg.c_str());
}
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeSetlistJson(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(mutex);
    std::string o = "{\"format\":\"blacksky-setlist\",\"version\":1,\"currentPatch\":" + std::to_string(currentPatch) + ",\"patches\":[";
    for (size_t i = 0; i < patches.size(); ++i) {
        auto& p = patches[i]; char buf[512];
        snprintf(buf, sizeof(buf), "%s{\"name\":\"%s\",\"reverb\":%.3f,\"chorus\":%.3f,\"delay\":%.3f,\"brightness\":%.3f,\"layers\":[",
                 i ? "," : "", jsonEscape(p.name).c_str(), p.reverb, p.chorus, p.delay, p.brightness);
        o += buf;
        for (size_t j = 0; j < p.layers.size(); ++j) {
            auto& l = p.layers[j];
            snprintf(buf, sizeof(buf),
                "%s{\"enabled\":%s,\"instrument\":%d,\"volumeDb\":%.2f,\"pan\":%.2f,\"transpose\":%d,\"keyLow\":%d,\"keyHigh\":%d,"
                "\"velLow\":%d,\"velHigh\":%d,\"mute\":%s,\"solo\":%s,\"samplePath\":\"%s\"}",
                j ? "," : "", l.enabled ? "true" : "false", (int)l.instrument, l.volumeDb, l.pan, l.transpose,
                l.keyLow, l.keyHigh, l.velLow, l.velHigh, l.mute ? "true" : "false", l.solo ? "true" : "false",
                jsonEscape(l.samplePath).c_str());
            o += buf;
        }
        o += "]}";
    }
    o += "]}";
    return env->NewStringUTF(o.c_str());
}
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeLoadSetlistJson(JNIEnv* env, jobject, jstring jsonJ) {
    const char* c = env->GetStringUTFChars(jsonJ, nullptr);
    std::string json = c ? c : ""; env->ReleaseStringUTFChars(jsonJ, c);
    auto patchObjs = jsonObjects(json, "patches");
    if (patchObjs.empty()) return env->NewStringUTF(u8"Setlist inválido o vacío.");
    std::vector<Patch> np;
    for (auto& po : patchObjs) {
        Patch p; p.name = jsonStr(po, "name", "Patch");
        p.reverb = (float)jsonNum(po, "reverb", .25); p.chorus = (float)jsonNum(po, "chorus", 0);
        p.delay = (float)jsonNum(po, "delay", 0); p.brightness = (float)jsonNum(po, "brightness", 0);
        for (auto& lo : jsonObjects(po, "layers")) {
            LayerConfig l;
            l.enabled = jsonBool(lo, "enabled", true);
            l.instrument = (Instrument)std::max(0, std::min(7, (int)jsonNum(lo, "instrument", 0)));
            l.volumeDb = (float)jsonNum(lo, "volumeDb", 0); l.pan = (float)jsonNum(lo, "pan", 0);
            l.transpose = (int)jsonNum(lo, "transpose", 0);
            l.keyLow = (int)jsonNum(lo, "keyLow", 0); l.keyHigh = (int)jsonNum(lo, "keyHigh", 127);
            l.velLow = (int)jsonNum(lo, "velLow", 1); l.velHigh = (int)jsonNum(lo, "velHigh", 127);
            l.mute = jsonBool(lo, "mute", false); l.solo = jsonBool(lo, "solo", false);
            l.samplePath = jsonStr(lo, "samplePath");
            p.layers.push_back(l);
        }
        if (p.layers.empty()) p.layers.push_back(LayerConfig{});
        np.push_back(p);
    }
    { std::lock_guard<std::mutex> lock(mutex); patches = np; selectPatchLocked((int)jsonNum(json, "currentPatch", 0)); }
    return env->NewStringUTF("OK");
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeDuplicatePatch(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex);
    if (patches.empty() || patches.size() >= 128) return;
    Patch p = patches[(size_t)currentPatch]; p.name += " copia";
    patches.insert(patches.begin() + currentPatch + 1, p); selectPatchLocked(currentPatch + 1);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeDeletePatch(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex);
    if (patches.size() <= 1) return;
    patches.erase(patches.begin() + currentPatch); selectPatchLocked(currentPatch);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeMovePatch(JNIEnv*, jobject, jint dir) {
    std::lock_guard<std::mutex> lock(mutex);
    int t = currentPatch + dir;
    if (t < 0 || t >= (int)patches.size()) return;
    std::swap(patches[(size_t)currentPatch], patches[(size_t)t]); selectPatchLocked(t);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeRenamePatch(JNIEnv* env, jobject, jstring nameJ) {
    const char* c = env->GetStringUTFChars(nameJ, nullptr);
    std::lock_guard<std::mutex> lock(mutex);
    if (!patches.empty() && c && *c) patches[(size_t)currentPatch].name = c;
    env->ReleaseStringUTFChars(nameJ, c);
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeMetronome(JNIEnv*, jobject, jboolean on, jdouble bpm, jint beats) {
    metroBpm = std::max(30.0, std::min(240.0, (double)bpm));
    metroBeats = std::max(1, std::min(12, (int)beats));
    if (on && !metroOn.load()) { std::lock_guard<std::mutex> lock(mutex); metroPhase = 1e9; metroBeat = -1; }
    metroOn = on; if (!on) beatIndex = -1;
}
JNIEXPORT jint JNICALL Java_com_blacksky_piano_Native_nativeBeat(JNIEnv*, jobject) { return beatIndex.load(); }
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativeRecord(JNIEnv*, jobject, jboolean on) {
    if (on) { std::lock_guard<std::mutex> lock(mutex); recL.clear(); recR.clear(); playing = false; }
    recording = on;
}
JNIEXPORT jboolean JNICALL Java_com_blacksky_piano_Native_nativeIsRecording(JNIEnv*, jobject) { return recording.load(); }
JNIEXPORT jdouble JNICALL Java_com_blacksky_piano_Native_nativeRecordSeconds(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex); return sampleRate > 0 ? recL.size() / sampleRate : 0;
}
JNIEXPORT void JNICALL Java_com_blacksky_piano_Native_nativePlayRecording(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(mutex);
    if (recL.empty()) return; playPos = 0; recording = false; playing = true;
}
JNIEXPORT jstring JNICALL Java_com_blacksky_piano_Native_nativeExportWav(JNIEnv* env, jobject, jstring pathJ) {
    const char* c = env->GetStringUTFChars(pathJ, nullptr);
    std::string path = c ? c : ""; env->ReleaseStringUTFChars(pathJ, c);
    std::vector<float> L, R; double sr;
    { std::lock_guard<std::mutex> lock(mutex); L = recL; R = recR; sr = sampleRate; }
    if (L.empty()) return env->NewStringUTF(u8"No hay nada grabado todavía.");
    std::ofstream out(path, std::ios::binary);
    if (!out) return env->NewStringUTF("No se pudo crear el archivo WAV.");
    uint32_t dataSize = (uint32_t)L.size() * 2 * 3;
    auto w32 = [&](uint32_t v) { out.write((char*)&v, 4); };
    auto w16 = [&](uint16_t v) { out.write((char*)&v, 2); };
    out.write("RIFF", 4); w32(36 + dataSize); out.write("WAVEfmt ", 8);
    w32(16); w16(1); w16(2); w32((uint32_t)sr); w32((uint32_t)sr * 6); w16(6); w16(24);
    out.write("data", 4); w32(dataSize);
    for (size_t i = 0; i < L.size(); ++i) for (int ch = 0; ch < 2; ++ch) {
        float v = std::max(-1.f, std::min(1.f, ch ? R[i] : L[i]));
        int32_t x = (int32_t)(v * 8388607.f);
        uint8_t b[3] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16)};
        out.write((char*)b, 3);
    }
    return env->NewStringUTF(out ? "OK" : "Error escribiendo el WAV.");
}
} // extern C
