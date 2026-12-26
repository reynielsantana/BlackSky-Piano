#pragma once
// Formato .bspiano: ZIP con manifest.json + archivos WAV (ver docs/FORMATO_BSPIANO.md)
#include <JuceHeader.h>
#include "BlackSkyEngine.h"

namespace blacksky {

inline juce::AudioFormatManager& sharedFormatManager() {
    static juce::AudioFormatManager fm;
    static bool init = [] { fm.registerBasicFormats(); return true; }();
    (void)init;
    return fm;
}

// Lee un WAV/AIFF/FLAC a float. Devuelve false si no se puede.
inline bool readAudioFile(const juce::File& f, SampleZone& z, juce::String& error) {
    std::unique_ptr<juce::AudioFormatReader> reader(sharedFormatManager().createReaderFor(f));
    if (!reader) { error = "No se pudo leer: " + f.getFileName(); return false; }
    int64_t len = reader->lengthInSamples;
    if (len <= 0 || len > reader->sampleRate * 120) { error = "Duracion invalida: " + f.getFileName(); return false; }
    juce::AudioBuffer<float> buf((int)std::min<unsigned int>(reader->numChannels, 2), (int)len);
    reader->read(&buf, 0, (int)len, 0, true, reader->numChannels > 1);
    z.left.assign(buf.getReadPointer(0), buf.getReadPointer(0) + len);
    if (buf.getNumChannels() > 1) z.right.assign(buf.getReadPointer(1), buf.getReadPointer(1) + len);
    else z.right.clear();
    z.sampleRate = reader->sampleRate;
    z.fileName = f.getFileName().toStdString();
    return true;
}

inline bool writeWavFile(const juce::File& f, const SampleZone& z) {
    f.deleteFile();
    std::unique_ptr<juce::FileOutputStream> out(f.createOutputStream());
    if (!out) return false;
    juce::WavAudioFormat wav;
    int chans = z.right.empty() ? 1 : 2;
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wav.createWriterFor(out.get(), z.sampleRate, (unsigned int)chans, 24, {}, 0));
    if (!writer) return false;
    out.release();
    juce::AudioBuffer<float> buf(chans, (int)z.left.size());
    buf.copyFrom(0, 0, z.left.data(), (int)z.left.size());
    if (chans > 1) buf.copyFrom(1, 0, z.right.data(), (int)z.right.size());
    return writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
}

inline juce::var zoneToVar(const SampleZone& z, const juce::String& fileInZip) {
    auto* o = new juce::DynamicObject();
    o->setProperty("file", fileInZip);
    o->setProperty("rootNote", z.rootNote);
    o->setProperty("keyLow", z.keyLow); o->setProperty("keyHigh", z.keyHigh);
    o->setProperty("velLow", z.velLow); o->setProperty("velHigh", z.velHigh);
    o->setProperty("roundRobin", z.roundRobin);
    o->setProperty("loopStart", z.loopStart); o->setProperty("loopEnd", z.loopEnd);
    o->setProperty("fineTuneCents", (double)z.fineTuneCents);
    o->setProperty("volumeDb", (double)z.volumeDb); o->setProperty("pan", (double)z.pan);
    o->setProperty("attack", (double)z.attack); o->setProperty("decay", (double)z.decay);
    o->setProperty("sustain", (double)z.sustain); o->setProperty("release", (double)z.release);
    return juce::var(o);
}

inline juce::String noteName(int midi) {
    static const char* names[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return juce::String(names[((midi % 12) + 12) % 12]) + juce::String(midi / 12 - 1);
}

// Exporta un instrumento a .bspiano (ZIP: manifest.json + samples/*.wav)
inline bool exportBsPiano(const SampleInstrument& inst, const juce::File& dest, juce::String& error) {
    if (inst.zones.empty()) { error = "El instrumento no tiene samples."; return false; }
    juce::TemporaryFile tmp(dest);
    juce::ZipFile::Builder builder;
    juce::Array<juce::var> zoneVars;
    juce::File tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("blacksky-export-" + juce::String(juce::Random::getSystemRandom().nextInt()));
    tempDir.createDirectory();
    for (size_t i = 0; i < inst.zones.size(); ++i) {
        const auto& z = inst.zones[i];
        juce::String name = "samples/" + juce::String((int)i).paddedLeft('0', 3) + "_"
                          + noteName(z.rootNote).replaceCharacter('#', 's') + "_v"
                          + juce::String(z.velLow) + "-" + juce::String(z.velHigh)
                          + "_rr" + juce::String(z.roundRobin) + ".wav";
        juce::File wavFile = tempDir.getChildFile(name.fromLastOccurrenceOf("/", false, false));
        if (!writeWavFile(wavFile, z)) { error = "No se pudo escribir " + name; tempDir.deleteRecursively(); return false; }
        builder.addFile(wavFile, 6, name);
        zoneVars.add(zoneToVar(z, name));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "bspiano");
    root->setProperty("formatVersion", 1);
    root->setProperty("name", juce::String(inst.name));
    root->setProperty("author", juce::String(inst.author));
    root->setProperty("description", juce::String(inst.description));
    root->setProperty("createdWith", "BlackSky Sample 1.0");
    root->setProperty("zones", juce::var(zoneVars));
    juce::String manifest = juce::JSON::toString(juce::var(root), true);
    juce::File manifestFile = tempDir.getChildFile("manifest.json");
    manifestFile.replaceWithText(manifest);
    builder.addFile(manifestFile, 6, "manifest.json");
    bool ok = false;
    {
        std::unique_ptr<juce::FileOutputStream> out(tmp.getFile().createOutputStream());
        if (out) ok = builder.writeToStream(*out, nullptr);
    }
    tempDir.deleteRecursively();
    if (!ok) { error = "No se pudo crear el archivo .bspiano"; return false; }
    return tmp.overwriteTargetFileWithTemporary();
}

// Importa un .bspiano a RAM. Aviso claro si falta o esta danado, sin crashear.
inline bool importBsPiano(const juce::File& f, SampleInstrument& inst, juce::String& error) {
    if (!f.existsAsFile()) { error = "No se encontro el archivo: " + f.getFullPathName(); return false; }
    juce::ZipFile zip(f);
    int manifestIdx = zip.getIndexOfFileName("manifest.json");
    if (manifestIdx < 0) { error = "Archivo .bspiano invalido: falta manifest.json"; return false; }
    std::unique_ptr<juce::InputStream> ms(zip.createStreamForEntry(manifestIdx));
    if (!ms) { error = "No se pudo leer manifest.json"; return false; }
    juce::var root = juce::JSON::parse(ms->readEntireStreamAsString());
    if (!root.isObject() || root.getProperty("format", "").toString() != "bspiano") {
        error = "Archivo .bspiano invalido: formato no reconocido"; return false;
    }
    inst = SampleInstrument{};
    inst.name = root.getProperty("name", "Sin nombre").toString().toStdString();
    inst.author = root.getProperty("author", "").toString().toStdString();
    inst.description = root.getProperty("description", "").toString().toStdString();
    inst.sourcePath = f.getFullPathName().toStdString();
    auto* zones = root.getProperty("zones", juce::var()).getArray();
    if (!zones || zones->isEmpty()) { error = "El instrumento no tiene zonas/samples."; return false; }
    for (auto& zv : *zones) {
        SampleZone z;
        juce::String fileInZip = zv.getProperty("file", "").toString();
        int idx = zip.getIndexOfFileName(fileInZip);
        if (idx < 0) { error = "Falta dentro del paquete: " + fileInZip; return false; }
        std::unique_ptr<juce::InputStream> stream(zip.createStreamForEntry(idx));
        if (!stream) { error = "No se pudo leer " + fileInZip; return false; }
        juce::MemoryBlock block;
        stream->readIntoMemoryBlock(block);
        auto memStream = std::make_unique<juce::MemoryInputStream>(block, false);
        std::unique_ptr<juce::AudioFormatReader> reader(
            sharedFormatManager().createReaderFor(std::move(memStream)));
        if (!reader) { error = "Sample ilegible: " + fileInZip; return false; }
        int64_t len = reader->lengthInSamples;
        juce::AudioBuffer<float> buf((int)std::min<unsigned int>(reader->numChannels, 2), (int)len);
        reader->read(&buf, 0, (int)len, 0, true, reader->numChannels > 1);
        z.left.assign(buf.getReadPointer(0), buf.getReadPointer(0) + len);
        if (buf.getNumChannels() > 1) z.right.assign(buf.getReadPointer(1), buf.getReadPointer(1) + len);
        z.sampleRate = reader->sampleRate;
        z.fileName = fileInZip.toStdString();
        z.rootNote = (int)zv.getProperty("rootNote", 60);
        z.keyLow = (int)zv.getProperty("keyLow", 0); z.keyHigh = (int)zv.getProperty("keyHigh", 127);
        z.velLow = (int)zv.getProperty("velLow", 1); z.velHigh = (int)zv.getProperty("velHigh", 127);
        z.roundRobin = (int)zv.getProperty("roundRobin", 0);
        z.loopStart = (int)zv.getProperty("loopStart", -1); z.loopEnd = (int)zv.getProperty("loopEnd", -1);
        z.fineTuneCents = (float)(double)zv.getProperty("fineTuneCents", 0.0);
        z.volumeDb = (float)(double)zv.getProperty("volumeDb", 0.0);
        z.pan = (float)(double)zv.getProperty("pan", 0.0);
        z.attack = (float)(double)zv.getProperty("attack", 0.002);
        z.decay = (float)(double)zv.getProperty("decay", 0.0);
        z.sustain = (float)(double)zv.getProperty("sustain", 1.0);
        z.release = (float)(double)zv.getProperty("release", 0.25);
        inst.zones.push_back(std::move(z));
    }
    return true;
}

// Detecta nota en nombre de archivo: C4, F#3, Db5, "midi60", "60" al final...
inline int detectNoteFromName(const juce::String& fileName) {
    juce::String s = fileName.upToLastOccurrenceOf(".", false, false);
    auto lower = s.toLowerCase();
    int midiPos = lower.indexOf("midi");
    if (midiPos >= 0) {
        int n = lower.substring(midiPos + 4).getIntValue();
        if (n >= 0 && n <= 127) return n;
    }
    static const std::pair<const char*, int> notes[] = {
        {"c#",1},{"db",1},{"d#",3},{"eb",3},{"f#",6},{"gb",6},{"g#",8},{"ab",8},{"a#",10},{"bb",10},
        {"c",0},{"d",2},{"e",4},{"f",5},{"g",7},{"a",9},{"b",11}};
    // busca el primer patron Nota+octava precedido por no-letra (evita que
    // "Db5" se lea como B5 y que "Piano" confunda)
    for (int i = 0; i < s.length(); ++i) {
        if (i > 0 && juce::CharacterFunctions::isLetter(s[i - 1])) continue;
        for (auto& [name, semi] : notes) {
            juce::String nm(name);
            if (s.substring(i, i + nm.length()).toLowerCase() == nm) {
                juce::String rest = s.substring(i + nm.length());
                if (rest.isNotEmpty() && (juce::CharacterFunctions::isDigit(rest[0]) ||
                    (rest[0] == '-' && rest.length() > 1 && juce::CharacterFunctions::isDigit(rest[1])))) {
                    int octave = rest.getIntValue();
                    int midi = (octave + 1) * 12 + semi;
                    if (midi >= 0 && midi <= 127) return midi;
                }
            }
        }
    }
    return -1;
}

} // namespace blacksky
