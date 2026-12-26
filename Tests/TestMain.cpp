// Prueba de ida y vuelta .bspiano + smoke test del motor.
// Uso: BlackSkyTests [--make-example ruta.bspiano]
#include <JuceHeader.h>
#include "BlackSkyEngine.h"
#include "BsPianoPackage.h"
#include <cmath>
#include <iostream>

using namespace blacksky;

static int failures = 0;
static void check(bool ok, const std::string& msg) {
    std::cout << (ok ? "[OK] " : "[FALLO] ") << msg << "\n";
    if (!ok) ++failures;
}
static double rms(const std::vector<float>& v) {
    double s = 0; for (float x : v) s += (double)x * x;
    return v.empty() ? 0 : std::sqrt(s / (double)v.size());
}

// Instrumento de ejemplo sintetizado (sin copyright): piano modelado muestreado
// cada 3 semitonos, 2 capas de velocidad, renderizado con el propio motor.
static SampleInstrument makeExampleInstrument() {
    SampleInstrument inst;
    inst.name = "BlackSky Ejemplo";
    inst.author = "BlackSky";
    inst.description = "Piano modelado de ejemplo generado por sintesis, sin samples de terceros.";
    Engine eng; eng.prepare(44100.0);
    for (int root = 36; root <= 96; root += 3) {
        for (int layer = 0; layer < 2; ++layer) {
            Patch p; LayerConfig l; l.instrument = Instrument::GrandPiano; p.layers = {l};
            p.reverb = 0.0f;
            eng.setPatch(p);
            FxParams fx; fx.reverb = 0; fx.chorus = 0; fx.delay = 0; eng.setFx(fx);
            eng.allNotesOff();
            float vel = layer == 0 ? 0.45f : 0.95f;
            eng.noteOn(root, vel);
            int seconds = root < 55 ? 3 : 2;
            int n = 44100 * seconds;
            std::vector<float> L((size_t)n), R((size_t)n);
            int done = 0;
            while (done < n) {
                int chunk = std::min(4096, n - done);
                eng.render(L.data() + done, R.data() + done, chunk);
                done += chunk;
            }
            eng.noteOff(root);
            SampleZone z;
            z.left = L; z.right = R; z.sampleRate = 44100.0;
            z.rootNote = root;
            z.keyLow = root == 36 ? 0 : root - 1;
            z.keyHigh = root == 96 ? 127 : root + 1;
            z.velLow = layer == 0 ? 1 : 80;
            z.velHigh = layer == 0 ? 79 : 127;
            z.roundRobin = 0;
            z.release = 0.25f;
            inst.zones.push_back(std::move(z));
        }
    }
    return inst;
}

int main(int argc, char* argv[]) {
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add(argv[i]);

    // 1) Motor modelado suena y decae
    {
        Engine eng; eng.prepare(44100.0);
        Patch p; p.layers = {LayerConfig{}}; eng.setPatch(p);
        eng.noteOn(60, 0.9f);
        std::vector<float> L(44100), R(44100);
        eng.render(L.data(), R.data(), 44100);
        double r = rms(L);
        check(r > 0.01 && r < 0.9, "piano modelado produce audio (RMS=" + std::to_string(r) + ")");
        std::vector<float> L2(44100), R2(44100);
        eng.render(L2.data(), R2.data(), 44100);
        check(rms(L2) < r, "el piano decae con el tiempo");
    }
    // 2) Split: bajo solo abajo, piano solo arriba
    {
        Engine eng; eng.prepare(44100.0);
        auto patches = factoryPatches();
        eng.setPatch(patches[3]); // Split Bajo + Piano
        eng.noteOn(36, 0.9f);
        check(eng.activeVoices() == 1, "split: nota grave activa 1 voz (bajo)");
        eng.noteOn(72, 0.9f);
        check(eng.activeVoices() == 2, "split: nota aguda anade piano");
        eng.allNotesOff();
    }
    // 3) Deteccion de nota por nombre
    check(detectNoteFromName("Piano_C4.wav") == 60, "detecta C4=60");
    check(detectNoteFromName("F#3.wav") == 54, "detecta F#3=54");
    check(detectNoteFromName("Db5.wav") == 73, "detecta Db5=73");
    check(detectNoteFromName("take_midi45.wav") == 45, "detecta midi45");

    // 4) Ida y vuelta .bspiano
    auto example = makeExampleInstrument();
    juce::File dest = juce::File::getSpecialLocation(juce::File::tempDirectory)
                          .getChildFile("blacksky-ejemplo-test.bspiano");
    juce::String err;
    check(exportBsPiano(example, dest, err), "exporta .bspiano " + err.toStdString());
    check(dest.getSize() > 10000, "el .bspiano tiene tamano (" + std::to_string(dest.getSize()) + " bytes)");
    SampleInstrument loaded;
    check(importBsPiano(dest, loaded, err), "importa .bspiano " + err.toStdString());
    check(loaded.zones.size() == example.zones.size(),
          "zonas conservadas (" + std::to_string(loaded.zones.size()) + ")");
    check(loaded.name == "BlackSky Ejemplo", "nombre conservado");
    bool rootsOk = true;
    for (size_t i = 0; i < loaded.zones.size() && i < example.zones.size(); ++i)
        rootsOk = rootsOk && loaded.zones[i].rootNote == example.zones[i].rootNote
               && loaded.zones[i].velLow == example.zones[i].velLow
               && !loaded.zones[i].left.empty();
    check(rootsOk, "notas raiz y capas de velocidad conservadas");

    // 5) El motor toca el instrumento importado (capas de velocidad)
    {
        Engine eng; eng.prepare(44100.0);
        Patch p; LayerConfig l; l.instrument = Instrument::Sampled; p.layers = {l};
        eng.setPatch(p);
        eng.setSampleInstrument(std::make_shared<SampleInstrument>(loaded));
        eng.noteOn(60, 0.4f); // capa suave
        std::vector<float> L(22050), R(22050);
        eng.render(L.data(), R.data(), 22050);
        check(rms(L) > 0.003, "sample importado suena en capa suave (RMS=" + std::to_string(rms(L)) + ")");
        eng.noteOff(60);
        eng.noteOn(61, 0.95f); // capa fuerte, nota entre raices (pitch shift)
        std::vector<float> L2(22050), R2(22050);
        eng.render(L2.data(), R2.data(), 22050);
        check(rms(L2) > 0.003, "sample importado suena en capa fuerte con transposicion");
    }
    // 6) Archivo ausente: aviso, no crash
    {
        SampleInstrument x; juce::String e2;
        bool ok = importBsPiano(juce::File("/no/existe/nada.bspiano"), x, e2);
        check(!ok && e2.isNotEmpty(), "archivo ausente da aviso claro: " + e2.toStdString());
    }

    if (args.contains("--make-example")) {
        int idx = args.indexOf("--make-example");
        if (idx + 1 < args.size()) {
            juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(args[idx + 1]);
            out.getParentDirectory().createDirectory();
            juce::String e3;
            if (exportBsPiano(example, out, e3))
                std::cout << "Ejemplo escrito en " << out.getFullPathName() << " (" << out.getSize() << " bytes)\n";
            else { std::cout << "No se pudo escribir ejemplo: " << e3 << "\n"; ++failures; }
        }
    }
    std::cout << (failures == 0 ? "TODAS LAS PRUEBAS PASARON\n" : "HUBO FALLOS\n");
    return failures == 0 ? 0 : 1;
}
