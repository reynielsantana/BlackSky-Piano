#pragma once
#include "PluginProcessor.h"
#include <set>

// ============================================================================
// BlackSky Piano OS 0.3.0 — panel workstation táctil de identidad BlackSky.
// Standalone: arranque -> escritorio -> modos con barra inferior tipo workstation.
// VST3/AU: entra directo a la vista Interpretar. Pensado para touch 7" (1024x600)
// y pantalla completa de escritorio, sin copiar el diseño de ningún fabricante.
// ============================================================================

namespace bsui {
inline const juce::Colour bg{0xff070a10}, bg2{0xff0b1019}, panel{0xff121a28},
    panel2{0xff1a2436}, panel3{0xff222f47}, accent{0xff38bdf8}, accent2{0xff22d3ee},
    amber{0xfff59e0b}, green{0xff34d399}, red{0xfff87171}, text{0xffeef4fc},
    dim{0xff93a5bd}, line{0xff2a3a56};
inline juce::Font font(float h, bool bold = false) {
    return juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain);
}
} // namespace bsui

struct BsLnf : juce::LookAndFeel_V4 {
    BsLnf() {
        setColour(juce::ResizableWindow::backgroundColourId, bsui::bg);
        setColour(juce::TextButton::buttonColourId, bsui::panel2);
        setColour(juce::TextButton::buttonOnColourId, bsui::accent.withAlpha(0.35f));
        setColour(juce::TextButton::textColourOffId, bsui::text);
        setColour(juce::TextButton::textColourOnId, bsui::text);
        setColour(juce::ComboBox::backgroundColourId, bsui::panel2);
        setColour(juce::ComboBox::textColourId, bsui::text);
        setColour(juce::ComboBox::outlineColourId, bsui::line);
        setColour(juce::Slider::thumbColourId, bsui::accent);
        setColour(juce::Slider::trackColourId, bsui::accent.withAlpha(0.55f));
        setColour(juce::Slider::backgroundColourId, bsui::panel3);
        setColour(juce::Slider::textBoxTextColourId, bsui::text);
        setColour(juce::Slider::textBoxBackgroundColourId, bsui::panel);
        setColour(juce::Slider::textBoxOutlineColourId, bsui::line);
        setColour(juce::ToggleButton::textColourId, bsui::text);
        setColour(juce::ToggleButton::tickColourId, bsui::accent);
        setColour(juce::ToggleButton::tickDisabledColourId, bsui::dim);
        setColour(juce::ListBox::backgroundColourId, bsui::panel);
        setColour(juce::ListBox::outlineColourId, bsui::line);
        setColour(juce::Label::textColourId, bsui::text);
        setColour(juce::TextEditor::backgroundColourId, bsui::panel);
        setColour(juce::TextEditor::textColourId, bsui::text);
        setColour(juce::TextEditor::outlineColourId, bsui::line);
    }
    juce::Font getTextButtonFont(juce::TextButton&, int h) override {
        return bsui::font(juce::jlimit(14.0f, 22.0f, h * 0.34f), true);
    }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return bsui::font(17.0f, true); }
    juce::Font getPopupMenuFont() override { return bsui::font(16.0f); }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                          float startAngle, float endAngle, juce::Slider&) override {
        auto r = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h).reduced(4.0f);
        float radius = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
        auto centre = r.getCentre();
        auto body = juce::Rectangle<float>(radius * 1.55f, radius * 1.55f).withCentre(centre);
        g.setColour(bsui::panel3);
        g.fillEllipse(body);
        g.setColour(bsui::line);
        g.drawEllipse(body, 1.4f);
        juce::Path arc;
        arc.addCentredArc(centre.x, centre.y, radius * 0.92f, radius * 0.92f, 0.0f,
                          startAngle, startAngle + pos * (endAngle - startAngle), true);
        g.setColour(bsui::accent);
        g.strokePath(arc, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
        float angle = startAngle + pos * (endAngle - startAngle);
        juce::Point<float> tip(centre.x + std::sin(angle) * radius * 0.62f,
                               centre.y - std::cos(angle) * radius * 0.62f);
        g.setColour(bsui::text);
        g.drawLine(centre.x, centre.y, tip.x, tip.y, 3.2f);
        g.fillEllipse(juce::Rectangle<float>(7, 7).withCentre(centre));
    }
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
                              bool over, bool down) override {
        auto r = b.getLocalBounds().toFloat().reduced(1.0f);
        auto base = b.getToggleState() ? bsui::accent.withAlpha(0.32f) : bsui::panel2;
        if (down) base = base.brighter(0.25f); else if (over) base = base.brighter(0.12f);
        g.setColour(base);
        g.fillRoundedRectangle(r, 12.0f);
        g.setColour(b.getToggleState() ? bsui::accent : bsui::line);
        g.drawRoundedRectangle(r, 12.0f, b.getToggleState() ? 2.0f : 1.0f);
    }
};

// Botón-app grande del escritorio.
class AppTile : public juce::Component {
public:
    AppTile(juce::String glyph_, juce::String title_, juce::String sub_, juce::Colour col)
        : glyph(std::move(glyph_)), title(std::move(title_)), sub(std::move(sub_)), colour(col) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    std::function<void()> onClick;
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        g.setColour(over ? bsui::panel3 : bsui::panel);
        g.fillRoundedRectangle(r, 20.0f);
        g.setColour(colour.withAlpha(0.65f));
        g.drawRoundedRectangle(r, 20.0f, 1.6f);
        auto icon = r.withSizeKeepingCentre(74, 74).translated(0, -34);
        g.setColour(colour.withAlpha(0.18f));
        g.fillEllipse(icon);
        g.setColour(colour);
        g.drawEllipse(icon, 2.0f);
        g.setFont(bsui::font(36.0f, true));
        g.drawText(glyph, icon, juce::Justification::centred);
        g.setColour(bsui::text);
        g.setFont(bsui::font(24.0f, true));
        g.drawText(title, r.withTrimmedTop(r.getHeight() * 0.58f).withHeight(32),
                   juce::Justification::centred);
        g.setColour(bsui::dim);
        g.setFont(bsui::font(14.5f));
        g.drawText(sub, r.withTrimmedTop(r.getHeight() * 0.58f + 34).withHeight(22),
                   juce::Justification::centred);
    }
    void mouseEnter(const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown(const juce::MouseEvent&) override { if (onClick) onClick(); }
private:
    juce::String glyph, title, sub;
    juce::Colour colour;
    bool over = false;
};

// Teclado completo 88 teclas que llena el ancho disponible, sin truncar.
class BigKeyboard : public juce::Component, private juce::Timer {
public:
    explicit BigKeyboard(juce::MidiKeyboardState& s) : state(s) { startTimerHz(24); }
    static bool isBlack(int note) {
        int pc = note % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff05070b));
        g.fillRoundedRectangle(r, 10.0f);
        int whites = 0;
        for (int n = 21; n <= 108; ++n) if (!isBlack(n)) ++whites;
        float ww = r.getWidth() / (float)whites;
        int wi = 0;
        for (int n = 21; n <= 108; ++n) {
            if (isBlack(n)) continue;
            float x = r.getX() + wi * ww;
            bool on = state.isNoteOnForChannels(0xffff, n);
            g.setColour(on ? bsui::accent : juce::Colour(0xfff4f6fa));
            g.fillRect(x + 0.5f, r.getY() + 2, ww - 1.0f, r.getHeight() - 4);
            if (n % 12 == 0) {
                g.setColour(juce::Colour(0xff5b6b82));
                g.setFont(bsui::font(10.0f, true));
                g.drawText("C" + juce::String(n / 12 - 1), (int)x, (int)(r.getBottom() - 16),
                           (int)ww, 13, juce::Justification::centred);
            }
            ++wi;
        }
        wi = 0;
        for (int n = 21; n <= 108; ++n) {
            if (!isBlack(n)) { ++wi; continue; }
            float x = r.getX() + wi * ww - ww * 0.31f;
            bool on = state.isNoteOnForChannels(0xffff, n);
            g.setColour(on ? bsui::amber : juce::Colour(0xff10141d));
            g.fillRoundedRectangle(x, r.getY() + 2, ww * 0.62f, r.getHeight() * 0.62f, 3.0f);
            g.setColour(juce::Colour(0xff2c3648));
            g.drawRoundedRectangle(x, r.getY() + 2, ww * 0.62f, r.getHeight() * 0.62f, 3.0f, 1.0f);
        }
        // marcador del Do central
        int whitesBefore60 = 0;
        for (int n = 21; n < 60; ++n) if (!isBlack(n)) ++whitesBefore60;
        float cx = r.getX() + whitesBefore60 * ww + ww * 0.5f;
        g.setColour(bsui::red);
        g.fillEllipse(cx - 3.5f, r.getBottom() - 24, 7, 7);
    }
    void mouseDown(const juce::MouseEvent& e) override { playAt(e); }
    void mouseDrag(const juce::MouseEvent& e) override { playAt(e); }
    void mouseUp(const juce::MouseEvent&) override { release(); }
private:
    int noteAt(juce::Point<float> p) const {
        auto r = getLocalBounds().toFloat();
        int whites = 0;
        for (int n = 21; n <= 108; ++n) if (!isBlack(n)) ++whites;
        float ww = r.getWidth() / (float)whites;
        if (p.y < r.getHeight() * 0.62f) {
            int wi = 0;
            for (int n = 21; n <= 108; ++n) {
                if (!isBlack(n)) { ++wi; continue; }
                float x = wi * ww - ww * 0.31f;
                if (p.x >= x && p.x <= x + ww * 0.62f) return n;
            }
        }
        int wi = juce::jlimit(0, whites - 1, (int)(p.x / ww));
        int count = -1;
        for (int n = 21; n <= 108; ++n) if (!isBlack(n) && ++count == wi) return n;
        return 60;
    }
    void playAt(const juce::MouseEvent& e) {
        int n = noteAt(e.position);
        if (n == heldNote) return;
        release();
        heldNote = n;
        float vel = juce::jlimit(0.35f, 1.0f, 0.45f + 0.55f * e.position.y / (float)getHeight());
        state.noteOn(1, n, vel);
        repaint();
    }
    void release() {
        if (heldNote >= 0) state.noteOff(1, heldNote, 0.0f);
        heldNote = -1;
        repaint();
    }
    void timerCallback() override { repaint(); }
    juce::MidiKeyboardState& state;
    int heldNote = -1;
};

// Barras de rango (split) de cada capa sobre la escala del teclado.
class RangeBars : public juce::Component {
public:
    explicit RangeBars(BlackSkyProcessor& p) : proc(p) {}
    int selected = 0;
    std::function<void(int)> onSelect;
    std::function<void(int)> onActivate;
    std::function<void()> onChanged;
    void paint(juce::Graphics& g) override {
        auto& layers = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
        auto r = getLocalBounds().toFloat();
        g.setColour(bsui::panel);
        g.fillRoundedRectangle(r, 14.0f);
        float labelW = juce::jlimit(118.0f, 210.0f, r.getWidth() * 0.19f);
        float x0 = r.getX() + labelW, x1 = r.getRight() - 158;
        auto noteX = [&](int n) { return x0 + (x1 - x0) * juce::jlimit(0.0f, 1.0f, (n - 21) / 87.0f); };
        g.setColour(bsui::dim); g.setFont(bsui::font(12.0f, true));
        for (int c = 24; c <= 108; c += 12) {
            g.drawVerticalLine((int)noteX(c), r.getY() + 24, r.getBottom() - 8);
            g.drawText("C" + juce::String(c / 12 - 1), (int)noteX(c) - 14, (int)r.getY() + 4, 28, 15,
                       juce::Justification::centred);
        }
        float rowH = layers.empty() ? 30.0f : juce::jmin(56.0f, (r.getHeight() - 34) / (float)layers.size());
        const juce::Colour cols[] = {bsui::accent, bsui::amber, bsui::green, juce::Colour(0xffa78bfa),
                                     juce::Colour(0xfff472b6), bsui::accent2, juce::Colour(0xfffacc15), bsui::red};
        for (int i = 0; i < (int)layers.size(); ++i) {
            const auto& l = layers[(size_t)i];
            float y = r.getY() + 28 + i * rowH;
            g.setColour(i == selected ? bsui::text : bsui::dim);
            g.setFont(bsui::font(14.5f, i == selected));
            g.drawText(juce::String(i + 1) + "  " + juce::String::fromUTF8(blacksky::instrumentName(l.instrument)),
                       (int)r.getX() + 14, (int)y, (int)labelW - 20, (int)rowH,
                       juce::Justification::centredLeft);
            float bx0 = noteX(juce::jmax(21, l.keyLow)), bx1 = noteX(juce::jmin(108, l.keyHigh));
            auto bar = juce::Rectangle<float>(bx0, y + 5, juce::jmax(8.0f, bx1 - bx0), rowH - 10);
            g.setColour(cols[i % 8].withAlpha(l.enabled && !l.mute ? 0.85f : 0.22f));
            g.fillRoundedRectangle(bar, 7.0f);
            if (i == selected) {
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(bar, 7.0f, 1.8f);
            }
            g.setColour(bsui::dim); g.setFont(bsui::font(12.0f, true));
            g.drawText(juce::String(l.volumeDb, 0) + " dB",
                       (int)r.getRight() - 150, (int)y, 58, (int)rowH, juce::Justification::centredRight);
            auto muteBox = juce::Rectangle<float>(r.getRight() - 86, y + 3, 38, rowH - 6);
            auto soloBox = juce::Rectangle<float>(r.getRight() - 44, y + 3, 38, rowH - 6);
            g.setColour(l.mute ? bsui::amber : bsui::panel3);
            g.fillRoundedRectangle(muteBox, 7.0f);
            g.setColour(l.solo ? bsui::green : bsui::panel3);
            g.fillRoundedRectangle(soloBox, 7.0f);
            g.setColour(l.mute || l.solo ? juce::Colour(0xff10141d) : bsui::dim);
            g.setFont(bsui::font(14.0f, true));
            g.drawText("M", muteBox, juce::Justification::centred);
            g.drawText("S", soloBox, juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        auto& layers = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
        if (layers.empty()) return;
        float rowH = juce::jmin(56.0f, (getHeight() - 34) / (float)layers.size());
        int i = (int)((e.position.y - 28) / rowH);
        if (i < 0 || i >= (int)layers.size()) return;
        if (e.position.x >= getWidth() - 86 && e.position.x < getWidth() - 48) {
            layers[(size_t)i].mute = !layers[(size_t)i].mute;
            proc.applyCurrentPatchToEngine();
            if (onChanged) onChanged();
            repaint();
            return;
        }
        if (e.position.x >= getWidth() - 44) {
            layers[(size_t)i].solo = !layers[(size_t)i].solo;
            proc.applyCurrentPatchToEngine();
            if (onChanged) onChanged();
            repaint();
            return;
        }
        if (onSelect) onSelect(i);
        if (onActivate) onActivate(i);
    }
private:
    BlackSkyProcessor& proc;
};

class BlackSkyEditor : public juce::AudioProcessorEditor, private juce::ListBoxModel,
                       private juce::Timer {
public:
    enum class View { Boot, Desktop, Play, Sounds, Layers, Setlist, Library, Sample, Recorder, Metronome, Settings, Help };

    explicit BlackSkyEditor(BlackSkyProcessor& p)
        : AudioProcessorEditor(&p), proc(p), keyboard(p.keyboardState), rangeBars(p) {
        setLookAndFeel(&lnf);
        standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
        juce::String envView = juce::SystemStats::getEnvironmentVariable("BLACKSKY_OS_VIEW", "");
        windowMode = juce::SystemStats::getEnvironmentVariable("BLACKSKY_OS_WINDOW", "") == "1";

        auto btn = [this](juce::TextButton& b, const juce::String& t, std::function<void()> fn) {
            b.setButtonText(t); b.onClick = std::move(fn); addChildComponent(b);
        };
        auto label = [this](juce::Label& l, float h, bool bold, juce::Colour c,
                            juce::Justification j = juce::Justification::centredLeft) {
            l.setFont(bsui::font(h, bold)); l.setColour(juce::Label::textColourId, c);
            l.setJustificationType(j); addChildComponent(l);
        };

        // Barra superior OS
        btn(homeBtn, juce::String::fromUTF8("⌂ Inicio"), [this] { setView(View::Desktop); });
        btn(fullBtn, juce::String::fromUTF8("⛶ Pantalla"), [this] { toggleFullscreen(); });
        label(clockLabel, 20, true, bsui::text, juce::Justification::centredRight);
        label(topInfo, 15, false, bsui::dim, juce::Justification::centred);
        addChildComponent(masterSlider);
        masterSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        masterSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        masterSlider.setTooltip("Volumen master");
        attachments.push_back(std::make_unique<Attachment>(proc.apvts, "master", masterSlider));

        // Escritorio: apps
        struct AppDef { const char* glyph; const char* title; const char* sub; juce::Colour col; View v; };
        const AppDef apps[] = {
            {"♪", "Tocar", "Patch en vivo", bsui::accent, View::Play},
            {"▦", "Capas y Splits", "Hasta 8 capas", bsui::amber, View::Layers},
            {"☰", "Setlist", "Canciones y orden", bsui::green, View::Setlist},
            {"▤", "Biblioteca", "Instrumentos .bspiano", juce::Colour(0xffa78bfa), View::Library},
            {"✂", "BlackSky Sample", "Crear tus samples", juce::Colour(0xfff472b6), View::Sample},
            {"●", "Grabadora", "Grabar a WAV", bsui::red, View::Recorder},
            {"◷", "Metrónomo", "BPM y compás", bsui::accent2, View::Metronome},
            {"⚙", "Ajustes", "Audio, MIDI y curva", juce::Colour(0xfffacc15), View::Settings},
            {"?", "Ayuda", "Cómo se usa", bsui::dim, View::Help},
        };
        for (auto& a : apps) {
            auto tile = std::make_unique<AppTile>(juce::String::fromUTF8(a.glyph), juce::String::fromUTF8(a.title), juce::String::fromUTF8(a.sub), a.col);
            View v = a.v;
            tile->onClick = [this, v] { setView(v); };
            addChildComponent(tile.get());
            tiles.push_back(std::move(tile));
        }
        label(desktopPatch, 30, true, bsui::text, juce::Justification::centred);
        label(desktopSub, 16, false, bsui::dim, juce::Justification::centred);

        // Vista Tocar
        label(patchTitle, 62, true, bsui::text, juce::Justification::centred);
        patchTitle.setMinimumHorizontalScale(0.55f);
        label(patchSub, 18, false, bsui::dim, juce::Justification::centred);
        label(layerSummary, 17, false, bsui::accent2, juce::Justification::centred);
        btn(prevBtn, juce::String::fromUTF8("◀  Anterior"), [this] { proc.prevPatch(); refreshAll(); });
        btn(nextBtn, juce::String::fromUTF8("Siguiente  ▶"), [this] { proc.nextPatch(); refreshAll(); });
        btn(favBtn, juce::String::fromUTF8("☆ Favorito"), [this] { toggleFavorite(); });
        btn(octMinusBtn, juce::String::fromUTF8("Oct −"), [this] { shiftOctave(-1); });
        btn(octPlusBtn, "Oct +", [this] { shiftOctave(1); });
        btn(recQuickBtn, juce::String::fromUTF8("● Grabar"), [this] {
            if (proc.isRecording()) proc.stopRecording(); else proc.startRecording();
            refreshAll();
        });
        btn(metroQuickBtn, juce::String::fromUTF8("◷ Metrónomo"), [this] {
            setMetronomeOn(!proc.metronomeOn());
        });
        struct FxDef { juce::Slider* s; const char* id; const char* name; };
        for (auto def : {FxDef{&fxMaster, "master", "Volumen"}, FxDef{&fxBright, "brightness", "Brillo"},
                         FxDef{&fxReverb, "reverb", "Reverb"}, FxDef{&fxChorus, "chorus", "Chorus"},
                         FxDef{&fxDelay, "delay", "Delay"}}) {
            def.s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            def.s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 20);
            addChildComponent(def.s);
            fxLabels.push_back(std::make_unique<juce::Label>("", def.name));
            fxLabels.back()->setFont(bsui::font(15, true));
            fxLabels.back()->setColour(juce::Label::textColourId, bsui::dim);
            fxLabels.back()->setJustificationType(juce::Justification::centred);
            addChildComponent(fxLabels.back().get());
            attachments.push_back(std::make_unique<Attachment>(proc.apvts, def.id, *def.s));
        }
        addChildComponent(keyboard);

        // Categorías táctiles y barra inferior de modos (workstation)
        for (auto& cat : categoryNames()) {
            auto b = std::make_unique<juce::TextButton>(cat);
            b->setClickingTogglesState(true);
            juce::String c = cat;
            b->onClick = [this, c] { selectedCategory = c; rebuildSoundCards(); setView(View::Sounds); };
            addChildComponent(b.get());
            categoryBtns.push_back(std::move(b));
        }
        label(soundsTitle, 34, true, bsui::text);
        struct ModeDef { const char* name; View v; };
        for (auto def : {ModeDef{"Interpretar", View::Play}, ModeDef{"Capas", View::Layers},
                         ModeDef{"Setlist", View::Setlist}, ModeDef{"Biblioteca", View::Library},
                         ModeDef{"Sample", View::Sample}, ModeDef{"Grabadora", View::Recorder},
                         ModeDef{"Metrónomo", View::Metronome}, ModeDef{"Ajustes", View::Settings}}) {
            auto b = std::make_unique<juce::TextButton>(juce::String::fromUTF8(def.name));
            b->setClickingTogglesState(true);
            View v = def.v;
            b->onClick = [this, v] { setView(v); };
            addChildComponent(b.get());
            modeBtns.push_back(std::move(b));
            modeViews.push_back(v);
        }
        loadFavorites();

        // Capas
        addChildComponent(rangeBars);
        rangeBars.onSelect = [this](int i) { selectedLayer = i; pullLayer(); refreshVisibility(); repaint(); };
        rangeBars.onActivate = [this](int i) { selectedLayer = i; if (view == View::Play) setView(View::Layers); };
        rangeBars.onChanged = [this] { pullLayer(); refreshAll(); };
        for (int i = 0; i < 8; ++i) {
            auto chip = std::make_unique<juce::TextButton>(juce::String(i + 1));
            chip->setClickingTogglesState(true);
            chip->onClick = [this, i] { selectedLayer = i; pullLayer(); refreshVisibility(); repaint(); };
            addChildComponent(chip.get());
            layerChips.push_back(std::move(chip));
        }
        addChildComponent(instrumentBox);
        for (int i = 0; i <= 7; ++i)
            instrumentBox.addItem(juce::String::fromUTF8(blacksky::instrumentName((blacksky::Instrument)i)), i + 1);
        instrumentBox.onChange = [this] { pushLayer(); };
        for (auto* t : {&layerOn, &layerMute, &layerSolo}) {
            addChildComponent(t); t->setClickingTogglesState(true);
            t->onClick = [this] { pushLayer(); };
        }
        layerOn.setButtonText("Capa activa"); layerMute.setButtonText("Mute"); layerSolo.setButtonText("Solo");
        struct LDef { juce::Slider* s; const char* name; double lo, hi, step; };
        for (auto def : {LDef{&lVol, "Volumen dB", -30, 6, 0.5}, LDef{&lPan, "Pan", -1, 1, 0.05},
                         LDef{&lTranspose, "Transposición", -24, 24, 1},
                         LDef{&lKeyLow, "Tecla desde (split)", 0, 127, 1},
                         LDef{&lKeyHigh, "Tecla hasta (split)", 0, 127, 1},
                         LDef{&lVelLow, "Velocidad desde", 1, 127, 1},
                         LDef{&lVelHigh, "Velocidad hasta", 1, 127, 1}}) {
            def.s->setSliderStyle(juce::Slider::LinearHorizontal);
            def.s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 24);
            def.s->setRange(def.lo, def.hi, def.step);
            def.s->onValueChange = [this] { pushLayer(); };
            addChildComponent(def.s);
            layerLabels.push_back(std::make_unique<juce::Label>("", juce::String::fromUTF8(def.name)));
            layerLabels.back()->setFont(bsui::font(15, true));
            layerLabels.back()->setColour(juce::Label::textColourId, bsui::dim);
            addChildComponent(layerLabels.back().get());
        }
        btn(addLayerBtn, u8"+ Añadir capa", [this] {
            auto& layers = currentLayers();
            if (layers.size() < 8) {
                blacksky::LayerConfig l; l.instrument = blacksky::Instrument::WarmPad; l.volumeDb = -10;
                layers.push_back(l); selectedLayer = (int)layers.size() - 1;
                proc.applyCurrentPatchToEngine(); refreshAll();
            }
        });
        btn(removeLayerBtn, "Quitar capa", [this] {
            auto& layers = currentLayers();
            if (layers.size() > 1 && selectedLayer < (int)layers.size()) {
                layers.erase(layers.begin() + selectedLayer);
                selectedLayer = juce::jmax(0, selectedLayer - 1);
                proc.applyCurrentPatchToEngine(); refreshAll();
            }
        });
        btn(splitBtn, "Split en Do central", [this] {
            auto& layers = currentLayers();
            if (layers.size() >= 2) {
                layers[0].keyLow = 0; layers[0].keyHigh = 59;
                for (size_t i = 1; i < layers.size(); ++i) { layers[i].keyLow = 60; layers[i].keyHigh = 127; }
                proc.applyCurrentPatchToEngine(); refreshAll();
            }
        });

        // Setlist
        addChildComponent(setlistBox);
        setlistBox.setModel(this); setlistBox.setRowHeight(52);
        btn(addPatchBtn, "+ Patch nuevo", [this] {
            blacksky::Patch np;
            np.name = "Nuevo patch " + std::to_string(proc.getPatches().size() + 1);
            np.layers = {blacksky::LayerConfig{}};
            proc.getPatches().push_back(np);
            proc.selectPatch((int)proc.getPatches().size() - 1); refreshAll();
        });
        btn(dupPatchBtn, "Duplicar", [this] {
            auto copy = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()];
            copy.name += " (copia)";
            proc.getPatches().insert(proc.getPatches().begin() + proc.getCurrentPatchIndex() + 1, copy);
            proc.selectPatch(proc.getCurrentPatchIndex() + 1); refreshAll();
        });
        btn(renameBtn, "Renombrar", [this] { renamePatch(); });
        btn(delPatchBtn, "Borrar", [this] {
            if (proc.getPatches().size() > 1) {
                proc.getPatches().erase(proc.getPatches().begin() + proc.getCurrentPatchIndex());
                proc.selectPatch(proc.getCurrentPatchIndex()); refreshAll();
            }
        });
        btn(upBtn, juce::String::fromUTF8("▲ Subir"), [this] { movePatch(-1); });
        btn(downBtn, juce::String::fromUTF8("▼ Bajar"), [this] { movePatch(1); });
        btn(saveBtn, "Guardar setlist", [this] { saveSetlist(); });
        btn(loadBtn, "Cargar setlist", [this] { loadSetlist(); });

        // Biblioteca
        addChildComponent(libraryBox);
        libraryBox.setModel(&libraryModel); libraryBox.setRowHeight(48);
        libraryModel.owner = this;
        label(libraryInfo, 16, false, bsui::dim);
        btn(importBtn, "Importar .bspiano", [this] { importSample(true); });
        btn(assignBtn, "Asignar a una capa", [this] { assignSelectedSample(); });
        btn(exampleBtn, "Cargar instrumento de ejemplo", [this] { loadExample(); });
        btn(openLibBtn, "Abrir carpeta", [this] { libraryFolder().revealToUser(); });

        // Sample
        label(sampleInfo, 19, false, bsui::text);
        sampleInfo.setText("BlackSky Sample es la herramienta para crear tus instrumentos: importa WAV/AIFF/FLAC, "
                           u8"mapea notas y capas de velocidad, y exporta tu formato .bspiano para tocarlo aquí.",
                           juce::dontSendNotification);
        btn(launchSampleBtn, "Abrir BlackSky Sample", [this] { launchSampleTool(); });
        btn(sampleImportBtn, "Importar un .bspiano", [this] { importSample(true); });

        // Grabadora
        label(recTime, 64, true, bsui::text, juce::Justification::centred);
        label(recInfo, 17, false, bsui::dim, juce::Justification::centred);
        btn(recBtn, juce::String::fromUTF8("● Grabar"), [this] {
            if (proc.isRecording()) proc.stopRecording(); else proc.startRecording();
            refreshAll();
        });
        btn(playRecBtn, juce::String::fromUTF8("▶ Escuchar"), [this] {
            if (proc.isPlayingRecording()) proc.stopPlayback(); else proc.playRecording();
            refreshAll();
        });
        btn(exportRecBtn, "Exportar WAV", [this] { exportRecording(); });

        // Metrónomo
        label(bpmLabel, 76, true, bsui::text, juce::Justification::centred);
        addChildComponent(bpmSlider);
        bpmSlider.setRange(30, 240, 1); bpmSlider.setValue(proc.metronomeBpm(), juce::dontSendNotification);
        bpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        bpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 76, 30);
        bpmSlider.onValueChange = [this] { applyMetronome(); };
        btn(bpmMinus, u8"−", [this] { bpmSlider.setValue(bpmSlider.getValue() - 1); });
        btn(bpmPlus, "+", [this] { bpmSlider.setValue(bpmSlider.getValue() + 1); });
        btn(tapBtn, "Tap tempo", [this] { tapTempo(); });
        btn(metroBtn, juce::String::fromUTF8("▶ Iniciar"), [this] {
            setMetronomeOn(!proc.metronomeOn());
        });
        addChildComponent(beatsBox);
        for (int b = 2; b <= 8; ++b) beatsBox.addItem(juce::String(b) + " / 4", b);
        beatsBox.setSelectedId(proc.metronomeBeats(), juce::dontSendNotification);
        beatsBox.onChange = [this] { applyMetronome(); };
        addChildComponent(accentToggle);
        accentToggle.setButtonText("Acento en el 1");
        accentToggle.setToggleState(proc.metronomeAccent(), juce::dontSendNotification);
        accentToggle.onClick = [this] { applyMetronome(); };

        // Ajustes
        btn(audioBtn, "Ajustes de audio y MIDI", [this] { openAudioSettings(); });
        label(settingsInfo, 16, false, bsui::dim);
        struct SDef { juce::Slider* s; const char* id; const char* name; };
        for (auto def : {SDef{&setTranspose, "transpose", "Transposición global (semitonos)"},
                         SDef{&setFine, "finetune", "Afinación fina (centésimas)"},
                         SDef{&setCurve, "velcurve", "Curva de velocidad (1 = lineal)"}}) {
            def.s->setSliderStyle(juce::Slider::LinearHorizontal);
            def.s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 76, 28);
            addChildComponent(def.s);
            settingsLabels.push_back(std::make_unique<juce::Label>("", juce::String::fromUTF8(def.name)));
            settingsLabels.back()->setFont(bsui::font(17, true));
            settingsLabels.back()->setColour(juce::Label::textColourId, bsui::dim);
            addChildComponent(settingsLabels.back().get());
            attachments.push_back(std::make_unique<Attachment>(proc.apvts, def.id, *def.s));
        }

        // Ayuda
        label(helpText, 18, false, bsui::text);
        helpText.setText(
            "BlackSky Piano OS 0.3.0\n\n"
            u8"• Interpretar: patch gigante, categorías de sonidos, capas y perillas. Flechas ← → cambian de patch.\n"
            u8"• Categorías: toca Piano, Órgano, Pad… y elige el sonido con un toque. ★ marca favoritos.\n"
            u8"• Capas y Splits: hasta 8 capas, rangos de teclas y velocidad sobre el teclado.\n"
            u8"• Setlist: orden de canciones; también cambia con MIDI Program Change.\n"
            u8"• Biblioteca: tus instrumentos .bspiano en Documentos/BlackSky Piano/Instruments.\n"
            u8"• BlackSky Sample: crea y mapea tus samples y expórtalos en .bspiano.\n"
            u8"• Grabadora: graba tu salida a WAV. Metrónomo: BPM, compás, acento y tap.\n"
            u8"• Pantalla completa: botón ⛶ o tecla F11. Salir: Esc o el mismo botón.\n"
            u8"• Volver al escritorio: botón ⌂ Inicio o tecla Inicio (Home).\n"
            u8"• Pedal de sustain: CC64 de tu controlador. Rueda de modulación y pitch bend activos.",
            juce::dontSendNotification);
        helpText.setJustificationType(juce::Justification::topLeft);

        proc.onPatchChanged = [this] { refreshAll(); };
        setWantsKeyboardFocus(true);
        setResizable(true, true);
        setResizeLimits(900, 540, 10000, 10000);
        int initW = 1280, initH = 800;
        auto envSize = juce::SystemStats::getEnvironmentVariable("BLACKSKY_OS_SIZE", "");
        if (envSize.contains("x")) {
            initW = juce::jlimit(900, 3840, envSize.upToFirstOccurrenceOf("x", false, false).getIntValue());
            initH = juce::jlimit(540, 2160, envSize.fromFirstOccurrenceOf("x", false, false).getIntValue());
        }
        setSize(initW, initH);
        auto envCat = juce::SystemStats::getEnvironmentVariable("BLACKSKY_OS_CATEGORY", "");
        if (envCat.isNotEmpty()) selectedCategory = envCat;

        if (!standalone) view = View::Play;
        else if (envView == "desktop") view = View::Desktop;
        else if (envView == "play") view = View::Play;
        else if (envView == "sounds" || envView == "categories") view = View::Sounds;
        else if (envView == "layers") view = View::Layers;
        else if (envView == "setlist") view = View::Setlist;
        else if (envView == "library") view = View::Library;
        else if (envView == "metronome") view = View::Metronome;
        else if (envView == "recorder") view = View::Recorder;
        else view = View::Boot;
        refreshLibrary();
        rebuildSoundCards();
        refreshAll();
        startTimerHz(20);
    }
    ~BlackSkyEditor() override {
        proc.onPatchChanged = nullptr;
        setLookAndFeel(nullptr);
    }

    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress::escapeKey) {
            if (auto* peer = getPeer(); peer && peer->isFullScreen()) { peer->setFullScreen(false); return true; }
            if (standalone) { setView(View::Desktop); return true; }
        }
        if (key == juce::KeyPress::F11Key) { toggleFullscreen(); return true; }
        if (key == juce::KeyPress::homeKey && standalone) { setView(View::Desktop); return true; }
        if (key == juce::KeyPress::rightKey) { proc.nextPatch(); refreshAll(); return true; }
        if (key == juce::KeyPress::leftKey) { proc.prevPatch(); refreshAll(); return true; }
        return false;
    }

    void paint(juce::Graphics& g) override {
        // fondo con degradado sutil
        g.setGradientFill(juce::ColourGradient(bsui::bg2, 0, 0, bsui::bg, 0, (float)getHeight(), false));
        g.fillAll();
        if (view == View::Boot) { paintBoot(g); return; }
        paintTopBar(g);
        g.setColour(bsui::panel.withAlpha(0.95f));
        g.fillRect(0, getHeight() - 58, getWidth(), 58);
        g.setColour(bsui::line);
        g.drawHorizontalLine(getHeight() - 58, 0, (float)getWidth());
        if (view == View::Desktop) paintDesktop(g);
        else if (view == View::Play) paintPlay(g);
        else if (view == View::Metronome) paintMetronome(g);
        else if (view == View::Recorder && proc.isRecording()) {
            g.setColour(bsui::red);
            g.fillEllipse(getWidth() * 0.5f - 190, 150, 18, 18);
        }
    }

    void resized() override {
        auto r = getLocalBounds();
        if (view == View::Boot) return;
        auto top = r.removeFromTop(62);
        homeBtn.setBounds(top.removeFromLeft(118).reduced(7, 8));
        fullBtn.setBounds(top.removeFromRight(132).reduced(7, 8));
        clockLabel.setBounds(top.removeFromRight(82).reduced(2, 10));
        top.removeFromRight(196); // medidor pintado
        top.removeFromLeft(196);  // indicadores MIDI/PEDAL/REC pintados
        topInfo.setBounds(top.reduced(6, 8));

        auto modeBar = r.removeFromBottom(58);
        {
            int mw = modeBar.getWidth() / (int)modeBtns.size();
            for (int i = 0; i < (int)modeBtns.size(); ++i)
                modeBtns[(size_t)i]->setBounds(modeBar.getX() + i * mw, modeBar.getY(), mw, 58);
        }
        auto content = r.reduced(getWidth() < 1150 ? 12 : 22, 10);
        switch (view) {
            case View::Desktop: {
                desktopPatch.setBounds(content.removeFromTop(44));
                desktopSub.setBounds(content.removeFromTop(26));
                content.removeFromTop(14);
                int cols = getWidth() >= 1500 ? 3 : 3;
                int rows = 3;
                int tw = content.getWidth() / cols, th = content.getHeight() / rows;
                for (int i = 0; i < (int)tiles.size(); ++i) {
                    int cx = i % cols, cy = i / cols;
                    tiles[(size_t)i]->setBounds(content.getX() + cx * tw, content.getY() + cy * th, tw, th);
                }
                break;
            }
            case View::Play: {
                bool compact = getHeight() < 720;
                auto kb = content.removeFromBottom(compact ? 104 : juce::jlimit(130, 190, getHeight() / 5));
                keyboard.setBounds(kb);
                content.removeFromBottom(6);
                // Perillas grandes + acciones rápidas
                auto fx = content.removeFromBottom(compact ? 104 : 128);
                auto quick = fx.removeFromRight(compact ? 150 : 180);
                recQuickBtn.setBounds(quick.removeFromTop(quick.getHeight() / 2).reduced(5));
                metroQuickBtn.setBounds(quick.reduced(5));
                juce::Slider* sliders[] = {&fxMaster, &fxBright, &fxReverb, &fxChorus, &fxDelay};
                int cellW = fx.getWidth() / 5;
                for (int i = 0; i < 5; ++i) {
                    auto cell = fx.removeFromLeft(cellW);
                    fxLabels[(size_t)i]->setBounds(cell.removeFromTop(20));
                    sliders[i]->setBounds(cell);
                }
                content.removeFromBottom(4);
                // Barras de capas/splits
                auto bars = content.removeFromBottom(compact ? 108 : 150);
                rangeBars.setBounds(bars);
                content.removeFromBottom(6);
                // Categorías táctiles
                auto cats = content.removeFromBottom(50);
                int cw = cats.getWidth() / (int)categoryBtns.size();
                for (int i = 0; i < (int)categoryBtns.size(); ++i)
                    categoryBtns[(size_t)i]->setBounds(cats.getX() + i * cw, cats.getY(), cw, 50);
                content.removeFromBottom(6);
                // Cabecera workstation: Anterior | patch gigante | Siguiente
                auto head = content.removeFromTop(compact ? 112 : 150);
                prevBtn.setBounds(head.removeFromLeft(compact ? 118 : 150).reduced(4));
                nextBtn.setBounds(head.removeFromRight(compact ? 118 : 150).reduced(4));
                auto headSide = head.removeFromRight(compact ? 104 : 126);
                favBtn.setBounds(headSide.removeFromTop(46).reduced(4));
                auto octRow = headSide.removeFromTop(46);
                octMinusBtn.setBounds(octRow.removeFromLeft(octRow.getWidth() / 2).reduced(3));
                octPlusBtn.setBounds(octRow.reduced(3));
                patchTitle.setBounds(head.removeFromTop(compact ? 54 : 76));
                patchSub.setBounds(head.removeFromTop(26));
                layerSummary.setBounds(head);
                break;
            }
            case View::Sounds: {
                auto kbSounds = content.removeFromBottom(getHeight() < 720 ? 92 : 124);
                keyboard.setBounds(kbSounds);
                content.removeFromBottom(6);
                soundsTitle.setBounds(content.removeFromTop(44));
                auto cats = content.removeFromTop(52);
                int cw = cats.getWidth() / (int)categoryBtns.size();
                for (int i = 0; i < (int)categoryBtns.size(); ++i)
                    categoryBtns[(size_t)i]->setBounds(cats.getX() + i * cw, cats.getY(), cw, 52);
                content.removeFromTop(10);
                int cols = getWidth() >= 1500 ? 4 : 3;
                int rows = juce::jmax(1, ((int)soundCards.size() + cols - 1) / cols);
                int cardW = content.getWidth() / cols;
                int cardH = juce::jmin(150, content.getHeight() / rows);
                for (int i = 0; i < (int)soundCards.size(); ++i)
                    soundCards[(size_t)i]->setBounds(content.getX() + (i % cols) * cardW,
                                                     content.getY() + (i / cols) * cardH, cardW, cardH);
                break;
            }
            case View::Layers: {
                auto kb = content.removeFromBottom(getHeight() < 720 ? 88 : 112);
                keyboard.setBounds(kb);
                content.removeFromBottom(8);
                auto chips = content.removeFromTop(46);
                for (auto& chip : layerChips) chip->setBounds(chips.removeFromLeft(58).reduced(4));
                addLayerBtn.setBounds(chips.removeFromLeft(170).reduced(4));
                removeLayerBtn.setBounds(chips.removeFromLeft(160).reduced(4));
                splitBtn.setBounds(chips.removeFromLeft(230).reduced(4));
                auto bars = content.removeFromTop(getHeight() < 720 ? 118 : juce::jlimit(150, 260, content.getHeight() / 2));
                rangeBars.setBounds(bars);
                content.removeFromTop(10);
                auto left = content.removeFromLeft(juce::jmin(430, content.getWidth() / 2));
                instrumentBox.setBounds(left.removeFromTop(48).reduced(4));
                auto toggles = left.removeFromTop(48);
                layerOn.setBounds(toggles.removeFromLeft(150));
                layerMute.setBounds(toggles.removeFromLeft(110));
                layerSolo.setBounds(toggles.removeFromLeft(110));
                juce::Slider* sliders[] = {&lVol, &lPan, &lTranspose, &lKeyLow, &lKeyHigh, &lVelLow, &lVelHigh};
                int rows = 4, cols = 2;
                int cellW = content.getWidth() / cols;
                int cellH = content.getHeight() / rows;
                for (int i = 0; i < 7; ++i) {
                    auto cell = juce::Rectangle<int>(content.getX() + (i % cols) * cellW,
                                                     content.getY() + (i / cols) * cellH, cellW, cellH).reduced(6, 2);
                    layerLabels[(size_t)i]->setBounds(cell.removeFromTop(18));
                    sliders[i]->setBounds(cell);
                }
                break;
            }
            case View::Setlist: {
                auto side = content.removeFromRight(300);
                setlistBox.setBounds(content.reduced(4));
                int bh = side.getHeight() / 8;
                for (auto* b : {&addPatchBtn, &dupPatchBtn, &renameBtn, &upBtn, &downBtn, &delPatchBtn,
                                &saveBtn, &loadBtn})
                    b->setBounds(side.removeFromTop(bh).reduced(5));
                break;
            }
            case View::Library: {
                libraryInfo.setBounds(content.removeFromTop(30));
                auto side = content.removeFromRight(320);
                libraryBox.setBounds(content.reduced(4));
                int bh = juce::jmin(64, side.getHeight() / 4);
                for (auto* b : {&importBtn, &assignBtn, &exampleBtn, &openLibBtn})
                    b->setBounds(side.removeFromTop(bh).reduced(5));
                break;
            }
            case View::Sample: {
                auto box = content.withSizeKeepingCentre(juce::jmin(820, content.getWidth()), 380);
                sampleInfo.setBounds(box.removeFromTop(110));
                launchSampleBtn.setBounds(box.removeFromTop(84).reduced(6));
                sampleImportBtn.setBounds(box.removeFromTop(84).reduced(6));
                break;
            }
            case View::Recorder: {
                auto box = content.withSizeKeepingCentre(juce::jmin(860, content.getWidth()), 420);
                recTime.setBounds(box.removeFromTop(100));
                recInfo.setBounds(box.removeFromTop(34));
                auto row = box.removeFromTop(96);
                recBtn.setBounds(row.removeFromLeft(row.getWidth() / 3).reduced(8));
                playRecBtn.setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(8));
                exportRecBtn.setBounds(row.reduced(8));
                break;
            }
            case View::Metronome: {
                auto box = content.withSizeKeepingCentre(juce::jmin(900, content.getWidth()),
                                                         juce::jmin(520, content.getHeight()));
                bpmLabel.setBounds(box.removeFromTop(104));
                auto sliderRow = box.removeFromTop(64);
                bpmMinus.setBounds(sliderRow.removeFromLeft(72).reduced(6));
                bpmPlus.setBounds(sliderRow.removeFromRight(72).reduced(6));
                bpmSlider.setBounds(sliderRow.reduced(6));
                auto row = box.removeFromTop(84);
                metroBtn.setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(8));
                tapBtn.setBounds(row.reduced(8));
                auto row2 = box.removeFromTop(64);
                beatsBox.setBounds(row2.removeFromLeft(220).reduced(6));
                accentToggle.setBounds(row2.reduced(16, 6));
                break;
            }
            case View::Settings: {
                auto box = content.withSizeKeepingCentre(juce::jmin(860, content.getWidth()), 520);
                audioBtn.setBounds(box.removeFromTop(76).reduced(6));
                settingsInfo.setBounds(box.removeFromTop(56));
                juce::Slider* sliders[] = {&setTranspose, &setFine, &setCurve};
                for (int i = 0; i < 3; ++i) {
                    settingsLabels[(size_t)i]->setBounds(box.removeFromTop(28));
                    sliders[i]->setBounds(box.removeFromTop(52).reduced(4));
                }
                break;
            }
            case View::Help: {
                helpText.setBounds(content.withSizeKeepingCentre(juce::jmin(900, content.getWidth()),
                                                                 juce::jmin(560, content.getHeight())));
                break;
            }
            default: break;
        }
    }

private:
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::vector<blacksky::LayerConfig>& currentLayers() {
        return proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].layers;
    }
    void setView(View v) {
        view = v;
        if (v == View::Library) refreshLibrary();
        refreshAll();
        grabKeyboardFocus();
    }
    void toggleFullscreen() {
        if (auto* peer = getPeer()) peer->setFullScreen(!peer->isFullScreen());
    }
    void refreshVisibility() {
        bool boot = view == View::Boot;
        homeBtn.setVisible(!boot && standalone);
        fullBtn.setVisible(!boot);
        clockLabel.setVisible(!boot);
        topInfo.setVisible(!boot);
        masterSlider.setVisible(false);
        for (int i = 0; i < (int)modeBtns.size(); ++i) {
            modeBtns[(size_t)i]->setVisible(!boot);
            modeBtns[(size_t)i]->setToggleState(modeViews[(size_t)i] == view ||
                (view == View::Sounds && modeViews[(size_t)i] == View::Play), juce::dontSendNotification);
        }
        for (int i = 0; i < (int)categoryBtns.size(); ++i) {
            categoryBtns[(size_t)i]->setVisible(view == View::Play || view == View::Sounds);
            categoryBtns[(size_t)i]->setToggleState(categoryNames()[(size_t)i] == selectedCategory,
                                                    juce::dontSendNotification);
        }
        soundsTitle.setVisible(view == View::Sounds);
        for (auto& c : soundCards) c->setVisible(view == View::Sounds);
        for (auto& t : tiles) t->setVisible(view == View::Desktop);
        desktopPatch.setVisible(view == View::Desktop);
        desktopSub.setVisible(view == View::Desktop);
        bool play = view == View::Play;
        patchTitle.setVisible(play); patchSub.setVisible(play); layerSummary.setVisible(play);
        prevBtn.setVisible(play); nextBtn.setVisible(play);
        favBtn.setVisible(play); octMinusBtn.setVisible(play); octPlusBtn.setVisible(play);
        recQuickBtn.setVisible(play); metroQuickBtn.setVisible(play);
        for (auto* s : {&fxMaster, &fxReverb, &fxChorus, &fxDelay, &fxBright}) s->setVisible(play);
        for (auto& l : fxLabels) l->setVisible(play);
        keyboard.setVisible(play || view == View::Layers || view == View::Sounds);
        bool layers = view == View::Layers;
        rangeBars.setVisible(layers || play);
        int n = (int)currentLayers().size();
        for (int i = 0; i < 8; ++i) {
            layerChips[(size_t)i]->setVisible(layers && i < n);
            layerChips[(size_t)i]->setToggleState(i == selectedLayer, juce::dontSendNotification);
        }
        instrumentBox.setVisible(layers);
        layerOn.setVisible(layers); layerMute.setVisible(layers); layerSolo.setVisible(layers);
        for (auto* s : {&lVol, &lPan, &lTranspose, &lKeyLow, &lKeyHigh, &lVelLow, &lVelHigh})
            s->setVisible(layers);
        for (auto& l : layerLabels) l->setVisible(layers);
        addLayerBtn.setVisible(layers); removeLayerBtn.setVisible(layers); splitBtn.setVisible(layers);
        bool setlist = view == View::Setlist;
        setlistBox.setVisible(setlist);
        for (auto* b : {&addPatchBtn, &dupPatchBtn, &renameBtn, &delPatchBtn, &upBtn, &downBtn, &saveBtn, &loadBtn})
            b->setVisible(setlist);
        bool lib = view == View::Library;
        libraryBox.setVisible(lib); libraryInfo.setVisible(lib);
        for (auto* b : {&importBtn, &assignBtn, &exampleBtn, &openLibBtn}) b->setVisible(lib);
        bool sample = view == View::Sample;
        sampleInfo.setVisible(sample); launchSampleBtn.setVisible(sample); sampleImportBtn.setVisible(sample);
        bool rec = view == View::Recorder;
        recTime.setVisible(rec); recInfo.setVisible(rec);
        recBtn.setVisible(rec); playRecBtn.setVisible(rec); exportRecBtn.setVisible(rec);
        bool metro = view == View::Metronome;
        bpmLabel.setVisible(metro); bpmSlider.setVisible(metro);
        bpmMinus.setVisible(metro); bpmPlus.setVisible(metro); tapBtn.setVisible(metro);
        metroBtn.setVisible(metro); beatsBox.setVisible(metro); accentToggle.setVisible(metro);
        bool settings = view == View::Settings;
        audioBtn.setVisible(settings); settingsInfo.setVisible(settings);
        for (auto* s : {&setTranspose, &setFine, &setCurve}) s->setVisible(settings);
        for (auto& l : settingsLabels) l->setVisible(settings);
        helpText.setVisible(view == View::Help);
    }
    void refreshAll() {
        if (proc.getPatches().empty()) return;
        auto& patch = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()];
        selectedLayer = juce::jlimit(0, juce::jmax(0, (int)patch.layers.size() - 1), selectedLayer);
        rangeBars.selected = selectedLayer;
        juce::String title = juce::String::formatted("%03d  ", proc.getCurrentPatchIndex() + 1) + juce::String(patch.name);
        patchTitle.setText(title, juce::dontSendNotification);
        desktopPatch.setText(title, juce::dontSendNotification);
        desktopSub.setText(u8"BlackSky Piano OS 0.3.0 · workstation táctil", juce::dontSendNotification);
        int transposeNow = (int)proc.apvts.getRawParameterValue("transpose")->load();
        juce::String sub = categoryOfPatch(patch) + juce::String(u8"   ·   ") +
                           juce::String((int)std::round(proc.metronomeBpm())) + " BPM" +
                           juce::String(u8"   ·   Transp. ") + (transposeNow > 0 ? "+" : "") +
                           juce::String(transposeNow) + juce::String(u8"   ·   Octava ") +
                           (transposeNow >= 0 ? "+" : "") + juce::String(transposeNow / 12);
        favBtn.setButtonText(isFavorite(patch.name) ? juce::String::fromUTF8("★ Favorito")
                                                    : juce::String::fromUTF8("☆ Favorito"));
        recQuickBtn.setButtonText(proc.isRecording() ? juce::String::fromUTF8("■ Grabando")
                                                     : juce::String::fromUTF8("● Grabar"));
        metroQuickBtn.setButtonText(proc.metronomeOn()
            ? juce::String::fromUTF8("■ Metrónomo ") + juce::String((int)std::round(proc.metronomeBpm()))
            : juce::String::fromUTF8("◷ Metrónomo"));
        patchSub.setText(sub, juce::dontSendNotification);
        juce::String summary;
        for (auto& l : patch.layers) {
            if (!summary.isEmpty()) summary += "   +   ";
            summary += juce::String::fromUTF8(blacksky::instrumentName(l.instrument));
            if (!l.enabled || l.mute) summary += " (silencio)";
        }
        layerSummary.setText(summary, juce::dontSendNotification);
        recBtn.setButtonText(proc.isRecording() ? juce::String::fromUTF8("■ Detener")
                                                : juce::String::fromUTF8("● Grabar"));
        playRecBtn.setButtonText(proc.isPlayingRecording() ? juce::String::fromUTF8("■ Detener")
                                                           : juce::String::fromUTF8("▶ Escuchar"));
        metroBtn.setButtonText(proc.metronomeOn() ? juce::String::fromUTF8("■ Detener")
                                                  : juce::String::fromUTF8("▶ Iniciar"));
        bpmLabel.setText(juce::String((int)std::round(bpmSlider.getValue())) + " BPM",
                         juce::dontSendNotification);
        settingsInfo.setText(standalone
            ? u8"Audio y MIDI se configuran en el diálogo del programa. La curva de velocidad, "
              u8"la transposición y la afinación se guardan con tu sesión."
            : u8"En el DAW, el audio y el MIDI los maneja tu programa anfitrión. "
              u8"La curva, la transposición y la afinación quedan aquí.",
            juce::dontSendNotification);
        setlistBox.updateContent();
        setlistBox.selectRow(proc.getCurrentPatchIndex());
        libraryBox.updateContent();
        pullLayer();
        refreshVisibility();
        resized();
        repaint();
    }
    void pullLayer() {
        auto& layers = currentLayers();
        if (selectedLayer >= (int)layers.size()) return;
        const auto& l = layers[(size_t)selectedLayer];
        instrumentBox.setSelectedId((int)l.instrument + 1, juce::dontSendNotification);
        layerOn.setToggleState(l.enabled, juce::dontSendNotification);
        layerMute.setToggleState(l.mute, juce::dontSendNotification);
        layerSolo.setToggleState(l.solo, juce::dontSendNotification);
        lVol.setValue(l.volumeDb, juce::dontSendNotification);
        lPan.setValue(l.pan, juce::dontSendNotification);
        lTranspose.setValue(l.transpose, juce::dontSendNotification);
        lKeyLow.setValue(l.keyLow, juce::dontSendNotification);
        lKeyHigh.setValue(l.keyHigh, juce::dontSendNotification);
        lVelLow.setValue(l.velLow, juce::dontSendNotification);
        lVelHigh.setValue(l.velHigh, juce::dontSendNotification);
        rangeBars.selected = selectedLayer;
    }
    void pushLayer() {
        auto& layers = currentLayers();
        if (selectedLayer >= (int)layers.size()) return;
        auto& l = layers[(size_t)selectedLayer];
        l.instrument = (blacksky::Instrument)juce::jlimit(0, 7, instrumentBox.getSelectedId() - 1);
        l.enabled = layerOn.getToggleState();
        l.mute = layerMute.getToggleState();
        l.solo = layerSolo.getToggleState();
        l.volumeDb = (float)lVol.getValue();
        l.pan = (float)lPan.getValue();
        l.transpose = (int)lTranspose.getValue();
        l.keyLow = (int)lKeyLow.getValue(); l.keyHigh = (int)lKeyHigh.getValue();
        if (l.keyHigh < l.keyLow) std::swap(l.keyLow, l.keyHigh);
        l.velLow = (int)lVelLow.getValue(); l.velHigh = (int)lVelHigh.getValue();
        if (l.velHigh < l.velLow) std::swap(l.velLow, l.velHigh);
        proc.applyCurrentPatchToEngine();
        refreshVisibility();
        repaint();
    }

    void paintBoot(juce::Graphics& g) {
        auto r = getLocalBounds().toFloat();
        auto centre = r.withSizeKeepingCentre(560, 360);
        // logo: círculo con teclas
        auto logo = centre.withSizeKeepingCentre(150, 150).translated(0, -70);
        g.setColour(bsui::accent.withAlpha(0.16f));
        g.fillEllipse(logo);
        g.setColour(bsui::accent);
        g.drawEllipse(logo, 3.0f);
        float kw = logo.getWidth() * 0.62f, kh = logo.getHeight() * 0.42f;
        float kx = logo.getCentreX() - kw / 2, ky = logo.getCentreY() - kh / 2;
        int whites = 7;
        for (int i = 0; i < whites; ++i) {
            g.setColour(juce::Colour(0xfff4f6fa));
            g.fillRect(kx + i * kw / whites + 1, ky, kw / whites - 2, kh);
        }
        for (int i = 0; i < whites - 1; ++i) {
            if (i == 2) continue;
            g.setColour(juce::Colour(0xff0b0e14));
            g.fillRect(kx + (i + 1) * kw / whites - kw / whites * 0.3f, ky, kw / whites * 0.6f, kh * 0.62f);
        }
        g.setColour(bsui::text);
        g.setFont(bsui::font(46.0f, true));
        g.drawText("BlackSky Piano", centre.withTrimmedTop(190).withHeight(56), juce::Justification::centred);
        g.setColour(bsui::accent);
        g.setFont(bsui::font(22.0f, true));
        g.drawText("O S", centre.withTrimmedTop(248).withHeight(30), juce::Justification::centred);
        // barra de carga
        auto bar = centre.withTrimmedTop(300).withHeight(8).reduced(90, 0);
        g.setColour(bsui::panel3);
        g.fillRoundedRectangle(bar, 4.0f);
        g.setColour(bsui::accent);
        g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * juce::jlimit(0.0f, 1.0f, bootProgress)), 4.0f);
        g.setColour(bsui::dim);
        g.setFont(bsui::font(14.0f));
        g.drawText(u8"Cargando tu estación en vivo…  v0.3.0",
                   centre.withTrimmedTop(322).withHeight(22), juce::Justification::centred);
    }
    void paintTopBar(juce::Graphics& g) {
        g.setColour(bsui::panel.withAlpha(0.92f));
        g.fillRect(0, 0, getWidth(), 62);
        g.setColour(bsui::line);
        g.drawHorizontalLine(62, 0, (float)getWidth());
        // indicadores
        float peak = proc.peakLevel();
        int x = getWidth() - 408;
        g.setColour(bsui::dim); g.setFont(bsui::font(11.0f, true));
        g.drawText("MASTER", x, 6, 70, 14, juce::Justification::left);
        g.setColour(bsui::panel3);
        g.fillRoundedRectangle((float)x, 44, 176, 7, 3.5f);
        g.setColour(peak > 0.92f ? bsui::red : bsui::green);
        g.fillRoundedRectangle((float)x, 44, 176 * juce::jlimit(0.0f, 1.0f, peak), 7, 3.5f);
        g.setFont(bsui::font(13.0f, true));
        g.setColour(midiFlash > 0 ? bsui::accent : bsui::dim);
        g.drawText("MIDI", 128, 22, 48, 20, juce::Justification::left);
        g.setColour(proc.pedalDown() ? bsui::amber : bsui::dim);
        g.drawText("PEDAL", 178, 22, 58, 20, juce::Justification::left);
        if (proc.isRecording()) {
            g.setColour(bsui::red);
            g.fillEllipse(240, 27, 11, 11);
            g.drawText("REC", 256, 22, 44, 20, juce::Justification::left);
        }
    }
    void paintDesktop(juce::Graphics& g) {
        g.setColour(bsui::accent);
        g.setFont(bsui::font(15.0f, true));
        g.drawText("BLACKSKY PIANO OS", 22, 70, 260, 20, juce::Justification::left);
    }
    void paintPlay(juce::Graphics& g) {
        auto r = getLocalBounds();
        r.removeFromTop(62);
        r.removeFromBottom(58);
        r = r.reduced(getWidth() < 1150 ? 12 : 22, 10);
        auto card = r.removeFromTop(getHeight() < 720 ? 112 : 150);
        g.setColour(bsui::panel.withAlpha(0.75f));
        g.fillRoundedRectangle(card.toFloat(), 22.0f);
        g.setColour(bsui::accent.withAlpha(0.5f));
        g.drawRoundedRectangle(card.toFloat(), 22.0f, 1.4f);
    }
    void paintMetronome(juce::Graphics& g) {
        int beats = juce::jmax(1, proc.metronomeBeats());
        int current = proc.currentBeat();
        float cy = 62 + 16 + 120;
        float spacing = 54.0f;
        float startX = getWidth() * 0.5f - spacing * (beats - 1) * 0.5f;
        for (int i = 0; i < beats; ++i) {
            bool on = proc.metronomeOn() && i == current;
            g.setColour(on ? (i == 0 && proc.metronomeAccent() ? bsui::amber : bsui::accent)
                           : bsui::panel3);
            float rad = on ? 17.0f : 12.0f;
            g.fillEllipse(startX + i * spacing - rad, cy - rad, rad * 2, rad * 2);
        }
    }
    void timerCallback() override {
        ++ticks;
        if (view == View::Boot) {
            bootProgress = juce::jmin(1.0f, bootProgress + 0.035f);
            repaint();
            if (bootProgress >= 1.0f) setView(View::Desktop);
            return;
        }
        if (standalone && !windowMode && !triedFullscreen && ticks > 8) {
            triedFullscreen = true;
            if (auto* peer = getPeer()) peer->setFullScreen(true);
        }
        if (proc.midiActivity()) midiFlash = 8;
        if (midiFlash > 0) --midiFlash;
        auto now = juce::Time::getCurrentTime();
        clockLabel.setText(now.formatted("%H:%M"), juce::dontSendNotification);
        int transpose = (int)proc.apvts.getRawParameterValue("transpose")->load();
        topInfo.setText("Patch " + juce::String(proc.getCurrentPatchIndex() + 1) + juce::String(u8" · ") +
                        juce::String(proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].name) +
                        juce::String(u8"   ·   ") + juce::String((int)std::round(proc.metronomeBpm())) + " BPM" +
                        juce::String(u8"   ·   Transp. ") + (transpose > 0 ? "+" : "") + juce::String(transpose),
                        juce::dontSendNotification);
        if (view == View::Recorder) {
            double secs = proc.recordedSeconds();
            int m = (int)secs / 60, s = (int)secs % 60;
            recTime.setText(juce::String::formatted("%02d:%02d", m, s), juce::dontSendNotification);
            recInfo.setText(proc.isRecording() ? u8"Grabando tu salida…"
                            : proc.hasRecording() ? u8"Grabación lista: escúchala o expórtala a WAV."
                                                  : u8"Pulsa Grabar y toca. Se graba la salida completa.",
                            juce::dontSendNotification);
            recBtn.setButtonText(proc.isRecording() ? juce::String::fromUTF8("■ Detener")
                                                    : juce::String::fromUTF8("● Grabar"));
            playRecBtn.setButtonText(proc.isPlayingRecording() ? juce::String::fromUTF8("■ Detener")
                                                               : juce::String::fromUTF8("▶ Escuchar"));
        }
        repaint(0, 0, getWidth(), 63);
        if (view == View::Play && ticks % 10 == 0) updateHeader();
        if (view == View::Metronome) repaint();
    }
    int getNumRows() override { return (int)proc.getPatches().size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        if (row < 0 || row >= (int)proc.getPatches().size()) return;
        if (selected) {
            g.setColour(bsui::accent.withAlpha(0.28f));
            g.fillRoundedRectangle(3, 3, w - 6, h - 6, 10);
        }
        g.setColour(bsui::accent);
        g.setFont(bsui::font(20.0f, true));
        g.drawText(juce::String(row + 1), 14, 0, 48, h, juce::Justification::centredLeft);
        g.setColour(selected ? bsui::text : bsui::dim);
        g.setFont(bsui::font(21.0f, selected));
        g.drawText(juce::String(proc.getPatches()[(size_t)row].name), 66, 0, w - 80, h,
                   juce::Justification::centredLeft);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override {
        proc.selectPatch(row); refreshAll();
    }
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { setView(View::Play); }

    struct LibraryModel : juce::ListBoxModel {
        BlackSkyEditor* owner = nullptr;
        int getNumRows() override { return owner ? (int)owner->libraryFiles.size() : 0; }
        void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
            if (!owner || row < 0 || row >= (int)owner->libraryFiles.size()) return;
            if (selected) {
                g.setColour(bsui::accent.withAlpha(0.28f));
                g.fillRoundedRectangle(3, 3, w - 6, h - 6, 10);
            }
            auto f = owner->libraryFiles[(size_t)row];
            g.setColour(selected ? bsui::text : bsui::dim);
            g.setFont(bsui::font(19.0f, selected));
            g.drawText(f.getFileNameWithoutExtension(), 16, 0, w - 180, h,
                       juce::Justification::centredLeft);
            g.setColour(bsui::dim);
            g.setFont(bsui::font(14.0f));
            g.drawText(juce::File::descriptionOfSizeInBytes(f.getSize()), w - 170, 0, 150, h,
                       juce::Justification::centredRight);
        }
        void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override {
            if (owner) owner->assignSelectedSample();
        }
    } libraryModel;

    juce::File libraryFolder() {
        auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                       .getChildFile("BlackSky Piano").getChildFile("Instruments");
        dir.createDirectory();
        return dir;
    }
    void refreshLibrary() {
        libraryFiles.clear();
        for (auto& f : libraryFolder().findChildFiles(juce::File::findFiles, false, "*.bspiano"))
            libraryFiles.push_back(f);
        std::sort(libraryFiles.begin(), libraryFiles.end(),
                  [](const juce::File& a, const juce::File& b) {
                      return a.getFileName().compareIgnoreCase(b.getFileName()) < 0;
                  });
        libraryInfo.setText(libraryFiles.empty()
            ? u8"Todavía no hay instrumentos. Importa un .bspiano o carga el de ejemplo."
            : juce::String((int)libraryFiles.size()) + " instrumento(s) en tu biblioteca. "
              "Doble clic para asignarlo a una capa.",
            juce::dontSendNotification);
        libraryBox.updateContent();
    }
    juce::File findExample() {
        auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::Array<juce::File> candidates = {
            exeDir.getChildFile("examples/BlackSky-Ejemplo.bspiano"),
            exeDir.getParentDirectory().getChildFile("examples/BlackSky-Ejemplo.bspiano"),
            juce::File::getCurrentWorkingDirectory().getChildFile("examples/BlackSky-Ejemplo.bspiano"),
            libraryFolder().getChildFile("BlackSky-Ejemplo.bspiano"),
        };
        for (auto& f : candidates) if (f.existsAsFile()) return f;
        return {};
    }
    void loadExample() {
        auto f = findExample();
        if (f == juce::File{}) {
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "BlackSky Piano",
                u8"No encontré BlackSky-Ejemplo.bspiano junto al programa. "
                u8"Está en la carpeta examples del paquete descargado; impórtalo desde ahí.");
            return;
        }
        assignSampleFile(f);
    }
    void assignSelectedSample() {
        int row = libraryBox.getSelectedRow();
        if (row < 0 || row >= (int)libraryFiles.size()) {
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "BlackSky Piano",
                "Elige primero un instrumento de la lista.");
            return;
        }
        assignSampleFile(libraryFiles[(size_t)row]);
    }
    void assignSampleFile(const juce::File& f) {
        juce::String err;
        if (!proc.loadSampleInstrument(f, err)) {
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "BlackSky Piano", err);
            return;
        }
        auto& layers = currentLayers();
        bool hasSample = false;
        for (auto& l : layers) hasSample = hasSample || l.instrument == blacksky::Instrument::Sampled;
        if (!hasSample) {
            if (layers.size() < 8) {
                blacksky::LayerConfig l;
                l.instrument = blacksky::Instrument::Sampled;
                l.samplePath = f.getFullPathName().toStdString();
                layers.push_back(l);
            } else {
                layers[0].instrument = blacksky::Instrument::Sampled;
                layers[0].samplePath = f.getFullPathName().toStdString();
            }
            proc.applyCurrentPatchToEngine();
        }
        refreshAll();
        setView(View::Play);
    }
    void importSample(bool copyToLibrary) {
        chooser = std::make_unique<juce::FileChooser>("Importar instrumento .bspiano", juce::File{}, "*.bspiano");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this, copyToLibrary](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f == juce::File{}) return;
                juce::File target = f;
                if (copyToLibrary) {
                    target = libraryFolder().getChildFile(f.getFileName());
                    if (target != f) f.copyFileTo(target);
                    refreshLibrary();
                }
                assignSampleFile(target);
            });
    }
    void launchSampleTool() {
        auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::Array<juce::File> candidates = {
            exeDir.getChildFile("BlackSky Sample.exe"),
            exeDir.getChildFile("BlackSky Sample"),
            exeDir.getParentDirectory().getChildFile("BlackSky Sample.exe"),
            exeDir.getParentDirectory().getChildFile("BlackSky Sample.app"),
            exeDir.getChildFile("BlackSky Sample.app"),
        };
        for (auto& f : candidates) {
            if (f.exists()) {
                if (f.startAsProcess()) return;
            }
        }
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "BlackSky Sample",
            u8"No encontré BlackSky Sample junto a BlackSky Piano. "
            u8"Descárgalo del mismo paquete (BlackSky-Windows.zip / BlackSky-Mac.dmg) "
            u8"y déjalo en la misma carpeta.");
    }
    void openAudioSettings() {
        if (!standalone) {
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "BlackSky Piano",
                u8"En el DAW, el audio y el MIDI los maneja tu programa anfitrión.");
            return;
        }
        // El standalone de JUCE tiene botón Options en su barra de título.
        std::function<juce::Component*(juce::Component*)> findOptions =
            [&](juce::Component* c) -> juce::Component* {
                if (!c) return nullptr;
                if (auto* b = dynamic_cast<juce::TextButton*>(c))
                    if (b->getButtonText() == "Options") return b;
                for (auto* child : c->getChildren())
                    if (auto* found = findOptions(child)) return found;
                return nullptr;
            };
        if (auto* options = dynamic_cast<juce::TextButton*>(findOptions(getTopLevelComponent()))) {
            if (auto* peer = getPeer(); peer && peer->isFullScreen()) peer->setFullScreen(false);
            options->triggerClick();
            return;
        }
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "BlackSky Piano",
            "Sal de pantalla completa con Esc y pulsa Options (arriba a la izquierda) "
            "para elegir tu interfaz de audio y tu controlador MIDI.");
    }
    void applyMetronome() {
        proc.setMetronome(proc.metronomeOn(), bpmSlider.getValue(),
                          beatsBox.getSelectedId(), accentToggle.getToggleState());
        bpmLabel.setText(juce::String((int)std::round(bpmSlider.getValue())) + " BPM",
                         juce::dontSendNotification);
    }
    void setMetronomeOn(bool on) {
        proc.setMetronome(on, bpmSlider.getValue(), beatsBox.getSelectedId(),
                          accentToggle.getToggleState());
        refreshAll();
    }
    void tapTempo() {
        double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        tapTimes.erase(std::remove_if(tapTimes.begin(), tapTimes.end(),
                                      [now](double t) { return now - t > 2.5; }), tapTimes.end());
        tapTimes.push_back(now);
        if (tapTimes.size() >= 2) {
            double avg = (tapTimes.back() - tapTimes.front()) / (double)(tapTimes.size() - 1);
            if (avg > 0.2) bpmSlider.setValue(juce::jlimit(30.0, 240.0, 60.0 / avg));
        }
    }
    void exportRecording() {
        if (!proc.hasRecording()) {
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "Grabadora",
                u8"Graba algo primero y luego expórtalo a WAV.");
            return;
        }
        chooser = std::make_unique<juce::FileChooser>(u8"Exportar grabación WAV",
            juce::File::getSpecialLocation(juce::File::userMusicDirectory)
                .getChildFile("BlackSky-" + juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S") + ".wav"),
            "*.wav");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f == juce::File{}) return;
                if (!f.hasFileExtension(".wav")) f = f.withFileExtension(".wav");
                juce::String err;
                if (proc.exportRecording(f, err))
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "Grabadora",
                        "Guardado en:\n" + f.getFullPathName());
                else
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Grabadora", err);
            });
    }
    void movePatch(int dir) {
        int i = proc.getCurrentPatchIndex(), j = i + dir;
        if (j < 0 || j >= (int)proc.getPatches().size()) return;
        std::swap(proc.getPatches()[(size_t)i], proc.getPatches()[(size_t)j]);
        proc.selectPatch(j); refreshAll();
    }
    void renamePatch() {
        auto* w = new juce::AlertWindow("Renombrar patch", u8"Nombre del patch/canción:", juce::AlertWindow::NoIcon);
        w->addTextEditor("name", juce::String(proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].name));
        w->addButton("Guardar", 1); w->addButton("Cancelar", 0);
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int result) {
            if (result == 1) {
                proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].name =
                    w->getTextEditorContents("name").toStdString();
                refreshAll();
            }
        }), true);
    }
    void saveSetlist() {
        chooser = std::make_unique<juce::FileChooser>("Guardar setlist", juce::File{}, "*.bssetlist;*.json");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f != juce::File{}) f.replaceWithText(proc.setlistToJson());
            });
    }
    void loadSetlist() {
        chooser = std::make_unique<juce::FileChooser>("Cargar setlist", juce::File{}, "*.bssetlist;*.json");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f == juce::File{}) return;
                juce::String err;
                if (!proc.setlistFromJson(f.loadFileAsString(), err))
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "BlackSky Piano", err);
                refreshAll();
            });
    }


    // ---- Workstation: categorías, banco de sonidos y favoritos ----
    static std::vector<juce::String> categoryNames() {
        return {"Piano", juce::String::fromUTF8("Piano eléctrico"), juce::String::fromUTF8("Órgano"),
                "Cuerdas", "Pad", "Bajo", "Sample", "Favoritos"};
    }
    struct BankPreset { juce::String category; blacksky::Patch patch; };
    static blacksky::LayerConfig bl(blacksky::Instrument i, float db = 0.0f) {
        blacksky::LayerConfig l; l.instrument = i; l.volumeDb = db; return l;
    }
    static std::vector<BankPreset> bankPresets() {
        using I = blacksky::Instrument;
        std::vector<BankPreset> b;
        auto add = [&b](const char* cat, const char* name, std::vector<blacksky::LayerConfig> layers,
                        float rev = 0.3f, float cho = 0.0f, float del = 0.0f) {
            blacksky::Patch x; x.name = name; x.layers = std::move(layers);
            x.reverb = rev; x.chorus = cho; x.delay = del;
            b.push_back({juce::String::fromUTF8(cat), x});
        };
        add("Piano", "Piano solo", {bl(I::GrandPiano)}, .28f);
        add("Piano", "Piano brillante", {bl(I::BrightPiano)}, .22f);
        add("Piano", "Piano + Pad", {bl(I::GrandPiano), bl(I::WarmPad, -9)}, .38f, .25f);
        add("Piano", "Piano + Cuerdas", {bl(I::GrandPiano), bl(I::SoftStrings, -11)}, .42f);
        add("Piano", "Adoración suave", {bl(I::GrandPiano, -2), bl(I::WarmPad, -8), bl(I::SoftStrings, -15)}, .5f, .3f, .12f);
        add("Piano eléctrico", "Rhodes solo", {bl(I::Rhodes)}, .25f, .3f);
        add("Piano eléctrico", "Rhodes + Pad", {bl(I::Rhodes, -2), bl(I::WarmPad, -12)}, .35f, .4f, .18f);
        add("Piano eléctrico", "Rhodes + Cuerdas", {bl(I::Rhodes, -2), bl(I::SoftStrings, -13)}, .4f, .35f);
        add("Órgano", "Órgano suave", {bl(I::SoftOrgan)}, .35f);
        add("Órgano", "Piano brillante + Organo", {bl(I::BrightPiano), bl(I::SoftOrgan, -14)}, .3f);
        add("Órgano", "Órgano + Pad", {bl(I::SoftOrgan, -2), bl(I::WarmPad, -12)}, .45f, .2f);
        add("Cuerdas", "Cuerdas suaves", {bl(I::SoftStrings)}, .45f);
        add("Cuerdas", "Cuerdas + Pad", {bl(I::SoftStrings, -2), bl(I::WarmPad, -10)}, .5f, .25f);
        add("Cuerdas", "Piano + Cuerdas", {bl(I::GrandPiano), bl(I::SoftStrings, -11)}, .42f);
        add("Pad", "Pad cálido", {bl(I::WarmPad)}, .5f, .3f);
        add("Pad", "Pad + Cuerdas", {bl(I::WarmPad, -2), bl(I::SoftStrings, -12)}, .55f, .3f);
        add("Pad", "Piano + Pad", {bl(I::GrandPiano), bl(I::WarmPad, -9)}, .38f, .25f);
        add("Bajo", "Bajo solo", {bl(I::SubBass)}, .08f);
        {
            auto bass = bl(I::SubBass, -2); bass.keyHigh = 47; bass.transpose = -12;
            auto piano = bl(I::GrandPiano); piano.keyLow = 48;
            add("Bajo", "Split Bajo + Piano", {bass, piano}, .22f);
            auto rhodes = bl(I::Rhodes); rhodes.keyLow = 48;
            add("Bajo", "Split Bajo + Rhodes", {bass, rhodes}, .25f, .3f);
        }
        add("Sample", "Sample solo", {bl(I::Sampled)}, .25f);
        add("Sample", "Sample + Pad", {bl(I::Sampled), bl(I::WarmPad, -12)}, .4f, .2f);
        add("Sample", "Sample + Cuerdas", {bl(I::Sampled), bl(I::SoftStrings, -13)}, .42f);
        return b;
    }
    juce::String categoryOfPatch(const blacksky::Patch& patch) {
        for (auto& bp : bankPresets())
            if (bp.patch.name == patch.name) return bp.category;
        for (auto& l : patch.layers) {
            if (!l.enabled || l.mute) continue;
            switch (l.instrument) {
                case blacksky::Instrument::GrandPiano:
                case blacksky::Instrument::BrightPiano: return "Piano";
                case blacksky::Instrument::Rhodes: return juce::String::fromUTF8("Piano eléctrico");
                case blacksky::Instrument::SoftOrgan: return juce::String::fromUTF8("Órgano");
                case blacksky::Instrument::SoftStrings: return "Cuerdas";
                case blacksky::Instrument::WarmPad: return "Pad";
                case blacksky::Instrument::SubBass: return "Bajo";
                case blacksky::Instrument::Sampled: return "Sample";
            }
        }
        return "Piano";
    }
    juce::File favoritesFile() {
        auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("BlackSky Piano");
        dir.createDirectory();
        return dir.getChildFile("favoritos.txt");
    }
    void loadFavorites() {
        favorites.clear();
        auto f = favoritesFile();
        if (!f.existsAsFile()) return;
        for (auto& line : juce::StringArray::fromLines(f.loadFileAsString()))
            if (line.trim().isNotEmpty()) favorites.insert(line.trim().toStdString());
    }
    void saveFavorites() {
        juce::String text;
        for (auto& n : favorites) text += juce::String(n) + "\n";
        favoritesFile().replaceWithText(text);
    }
    bool isFavorite(const std::string& name) const { return favorites.count(name) > 0; }
    void toggleFavorite() {
        auto name = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()].name;
        if (isFavorite(name)) favorites.erase(name); else favorites.insert(name);
        saveFavorites();
        if (selectedCategory == "Favoritos") rebuildSoundCards();
        refreshAll();
    }
    void shiftOctave(int dir) {
        if (auto* param = proc.apvts.getParameter("transpose")) {
            float cur = proc.apvts.getRawParameterValue("transpose")->load();
            float next = juce::jlimit(-24.0f, 24.0f, cur + 12.0f * dir);
            param->setValueNotifyingHost(param->convertTo0to1(next));
        }
        updateHeader();
    }
    void updateHeader() {
        if (proc.getPatches().empty()) return;
        auto& patch = proc.getPatches()[(size_t)proc.getCurrentPatchIndex()];
        int transposeNow = (int)proc.apvts.getRawParameterValue("transpose")->load();
        patchSub.setText(categoryOfPatch(patch) + juce::String(u8"   ·   ") +
                         juce::String((int)std::round(proc.metronomeBpm())) + " BPM" +
                         juce::String(u8"   ·   Transp. ") + (transposeNow > 0 ? "+" : "") +
                         juce::String(transposeNow) + juce::String(u8"   ·   Octava ") +
                         (transposeNow >= 0 ? "+" : "") + juce::String(transposeNow / 12),
                         juce::dontSendNotification);
        recQuickBtn.setButtonText(proc.isRecording() ? juce::String::fromUTF8("■ Grabando")
                                                     : juce::String::fromUTF8("● Grabar"));
        metroQuickBtn.setButtonText(proc.metronomeOn()
            ? juce::String::fromUTF8("■ Metrónomo ") + juce::String((int)std::round(proc.metronomeBpm()))
            : juce::String::fromUTF8("◷ Metrónomo"));
    }
    void selectBankPreset(const blacksky::Patch& preset) {
        for (int i = 0; i < (int)proc.getPatches().size(); ++i) {
            if (proc.getPatches()[(size_t)i].name == preset.name) {
                proc.selectPatch(i);
                setView(View::Play);
                return;
            }
        }
        proc.getPatches().push_back(preset);
        proc.selectPatch((int)proc.getPatches().size() - 1);
        setView(View::Play);
    }
    void rebuildSoundCards() {
        soundCards.clear();
        std::vector<BankPreset> list;
        if (selectedCategory == "Favoritos") {
            for (auto& patch : proc.getPatches())
                if (isFavorite(patch.name)) list.push_back({categoryOfPatch(patch), patch});
            for (auto& bp : bankPresets()) {
                bool dup = false;
                for (auto& x : list) dup = dup || x.patch.name == bp.patch.name;
                if (!dup && isFavorite(bp.patch.name)) list.push_back(bp);
            }
        } else {
            for (auto& bp : bankPresets())
                if (bp.category == selectedCategory) list.push_back(bp);
        }
        soundsTitle.setText(selectedCategory == "Favoritos" && list.empty()
            ? juce::String::fromUTF8("Favoritos — marca ★ en Interpretar para llenar esta lista")
            : selectedCategory + juce::String(u8"  ·  toca un sonido para cargarlo"),
            juce::dontSendNotification);
        for (auto& item : list) {
            juce::String layers;
            for (auto& l : item.patch.layers) {
                if (layers.isNotEmpty()) layers += " + ";
                layers += juce::String::fromUTF8(blacksky::instrumentName(l.instrument));
            }
            auto card = std::make_unique<juce::TextButton>(
                juce::String(item.patch.name) + "\n" + layers +
                (isFavorite(item.patch.name) ? juce::String::fromUTF8("\n★ favorito") : juce::String()));
            auto preset = item.patch;
            card->onClick = [this, preset] { selectBankPreset(preset); };
            addChildComponent(card.get());
            soundCards.push_back(std::move(card));
        }
        refreshVisibility();
        resized();
    }

    BsLnf lnf;
    BlackSkyProcessor& proc;
    View view = View::Boot;
    bool standalone = false, windowMode = false, triedFullscreen = false;
    float bootProgress = 0.0f;
    int ticks = 0, midiFlash = 0, selectedLayer = 0;
    std::vector<double> tapTimes;
    std::vector<juce::File> libraryFiles;

    juce::TextButton homeBtn, fullBtn;
    juce::Label clockLabel, topInfo;
    juce::Slider masterSlider;
    std::vector<std::unique_ptr<AppTile>> tiles;
    juce::Label desktopPatch, desktopSub;
    juce::Label patchTitle, patchSub, layerSummary;
    juce::TextButton prevBtn, nextBtn, favBtn, octMinusBtn, octPlusBtn, recQuickBtn, metroQuickBtn;
    juce::Slider fxMaster, fxReverb, fxChorus, fxDelay, fxBright;
    std::vector<std::unique_ptr<juce::TextButton>> categoryBtns, modeBtns, soundCards;
    std::vector<View> modeViews;
    juce::Label soundsTitle;
    juce::String selectedCategory = "Piano";
    std::set<std::string> favorites;
    std::vector<std::unique_ptr<juce::Label>> fxLabels;
    BigKeyboard keyboard;
    RangeBars rangeBars;
    std::vector<std::unique_ptr<juce::TextButton>> layerChips;
    juce::ComboBox instrumentBox;
    juce::ToggleButton layerOn, layerMute, layerSolo;
    juce::Slider lVol, lPan, lTranspose, lKeyLow, lKeyHigh, lVelLow, lVelHigh;
    std::vector<std::unique_ptr<juce::Label>> layerLabels;
    juce::TextButton addLayerBtn, removeLayerBtn, splitBtn;
    juce::ListBox setlistBox, libraryBox;
    juce::TextButton addPatchBtn, dupPatchBtn, renameBtn, delPatchBtn, upBtn, downBtn, saveBtn, loadBtn;
    juce::Label libraryInfo;
    juce::TextButton importBtn, assignBtn, exampleBtn, openLibBtn;
    juce::Label sampleInfo;
    juce::TextButton launchSampleBtn, sampleImportBtn;
    juce::Label recTime, recInfo;
    juce::TextButton recBtn, playRecBtn, exportRecBtn;
    juce::Label bpmLabel;
    juce::Slider bpmSlider;
    juce::TextButton bpmMinus, bpmPlus, tapBtn, metroBtn;
    juce::ComboBox beatsBox;
    juce::ToggleButton accentToggle;
    juce::TextButton audioBtn;
    juce::Label settingsInfo;
    juce::Slider setTranspose, setFine, setCurve;
    std::vector<std::unique_ptr<juce::Label>> settingsLabels;
    juce::Label helpText;
    std::vector<std::unique_ptr<Attachment>> attachments;
    std::unique_ptr<juce::FileChooser> chooser;
};
