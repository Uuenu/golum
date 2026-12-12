#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"
#include "../Params.h"

namespace golum::ui
{
// ── Knob: rotary + caption that turns into the value while touched ───────────
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const char* caption,
          std::function<juce::String (double)> formatter = {}, double defaultValue = -1.0)
        : name (juce::String::fromUTF8 (caption))
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.setMouseDragSensitivity (220);
        slider.setVelocityBasedMode (false);
        slider.onValueChange = [this] { repaint(); };
        slider.onDragStart   = [this] { repaint(); };
        slider.onDragEnd     = [this] { repaint(); };
        addAndMakeVisible (slider);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);

        if (auto* p = state.getParameter (paramId))
        {
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            slider.setTooltip (p->getName (64));
        }
        if (formatter) slider.textFromValueFunction = std::move (formatter);
        if (defaultValue >= 0.0) slider.setDoubleClickReturnValue (true, defaultValue);
        slider.addMouseListener (this, false);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const bool showValue = slider.isMouseOverOrDragging();
        g.setColour (ink);
        g.setFont (font (showValue ? 11.0f : 10.5f, showValue));
        g.drawFittedText (showValue ? slider.getTextFromValue (slider.getValue()) : name,
                          getLocalBounds().removeFromBottom (16), juce::Justification::centred, 1);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromBottom (18);
        const int size = juce::jmin (r.getWidth(), r.getHeight(), 54);
        slider.setBounds (r.withSizeKeepingCentre (size, size));
    }

private:
    juce::String name;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// ── Module: numbered panel with a black header band and a geometric glyph ───
class Module final : public juce::Component
{
public:
    struct Control { const char* paramId; const char* caption; };

    Module (juce::AudioProcessorValueTreeState& state, juce::String number, juce::String title, Icon glyph,
            int columns, std::initializer_list<Control> controls)
        : num (std::move (number)), name (std::move (title)), icon (glyph), cols (columns)
    {
        for (const auto& c : controls)
            addAndMakeVisible (knobs.add (new Knob (state, c.paramId, c.caption)));
    }

    int getColumns() const noexcept { return cols; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (white);
        g.fillRect (r);

        auto header = r.removeFromTop ((float) headerHeight);
        g.setColour (ink);
        g.fillRect (header);

        auto h = header.reduced (8.0f, 0.0f);
        g.setColour (paper);
        g.setFont (font (11.0f, true));
        g.drawText (num, h.removeFromLeft (20.0f), juce::Justification::centredLeft);
        drawIcon (g, icon, h.removeFromRight (14.0f).withSizeKeepingCentre (14.0f, 14.0f), paper);
        g.setColour (paper);
        g.setFont (font (13.0f, true, 0.14f));
        g.drawText (name, h, juce::Justification::centredLeft);

        g.setColour (ink);
        g.drawRect (getLocalBounds(), 2);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4);
        r.removeFromTop (headerHeight);
        r.removeFromTop (4);
        const int rows = (knobs.size() + cols - 1) / cols;
        const int cellW = r.getWidth() / cols;
        const int cellH = r.getHeight() / juce::jmax (1, rows);
        for (int i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (r.getX() + (i % cols) * cellW, r.getY() + (i / cols) * cellH, cellW, cellH);
    }

private:
    static constexpr int headerHeight = 28;
    juce::String num, name;
    Icon icon;
    int cols;
    juce::OwnedArray<Knob> knobs;
};

// ── Pin field: the modulation matrix, drawn as an EMS-style pin board ────────
// Columns follow the rack: two targets per slot, then global PITCH and LEVEL.
class PinField final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit PinField (juce::AudioProcessorValueTreeState& s) : state (s)
    {
        for (int src = 0; src < numSources; ++src)
            for (int d = 0; d < numDests; ++d)
                params[(size_t) (src * numDests + d)] = state.getParameter (matrixId (src, d));
        for (int slot = 0; slot < numSlots; ++slot)
            slotTypes[(size_t) slot] = state.getRawParameterValue (slotTypeId (slot));
        startTimerHz (24);
        setTooltip ("Click to place a pin. Drag up/down for depth. Alt-click flips sign. Double-click removes. RANDOM rolls a new patch.");
    }

    int typeOf (int slot) const { return juce::jlimit (0, numSlotTypes - 1, (int) std::round (slotTypes[(size_t) slot]->load())); }

    bool destUsable (int d) const
    {
        if (d >= dstPitch) return true;
        return typeOf (d / 2) != (int) SlotType::empty;
    }

    juce::String destShortLabel (int d) const
    {
        if (d == dstPitch) return "PIT";
        if (d == dstLevel) return "LVL";
        return typeSpec (typeOf (d / 2)).targetShort[(size_t) (d % 2)];
    }

    juce::String destLongLabel (int d) const
    {
        if (d == dstPitch) return "PITCH (ALL)";
        if (d == dstLevel) return "LEVEL";
        const int slot = d / 2;
        const auto& spec = typeSpec (typeOf (slot));
        const int param = spec.targetParam[(size_t) (d % 2)];
        return juce::String (slot + 1) + " " + spec.name + " " + (param >= 0 ? juce::String::fromUTF8 (spec.params[(size_t) param].label) : juce::String());
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        g.setColour (white);
        g.fillRect (getLocalBounds());

        auto header = getLocalBounds().removeFromTop (28).toFloat();
        g.setColour (ink);
        g.fillRect (header);
        g.setColour (paper);
        g.setFont (font (11.0f, true));
        g.drawText ("15", header.reduced (8.0f, 0.0f), Justification::centredLeft);
        g.setFont (font (13.0f, true, 0.14f));
        g.drawText ("PATCH FIELD", header.reduced (36.0f, 0.0f), Justification::centredLeft);
        drawIcon (g, Icon::grain, header.removeFromRight (22.0f).withSizeKeepingCentre (14.0f, 14.0f), paper);

        for (auto [area, label] : { std::pair { randomButton(), "RANDOM" }, std::pair { clearButton(), "CLEAR" } })
        {
            const bool hot = area.contains (mousePos);
            g.setColour (hot ? paper : ink);
            g.fillRect (area);
            g.setColour (paper);
            g.drawRect (area, 1.5f);
            g.setColour (hot ? ink : paper);
            g.setFont (font (10.0f, true, 0.12f));
            g.drawText (label, area, Justification::centred);
        }

        const auto grid = gridArea();
        const float cw = cellWidth(), ch = cellHeight();

        // Group headers: one per slot, then ALL
        for (int group = 0; group <= numSlots; ++group)
        {
            const auto box = Rectangle<float> (grid.getX() + (float) group * 2.0f * cw + 1.0f, grid.getY() - 34.0f, 2.0f * cw - 2.0f, 15.0f);
            const bool empty = group < numSlots && typeOf (group) == (int) SlotType::empty;
            g.setColour (empty ? faint : ink);
            g.fillRect (box);
            g.setColour (empty ? grey : paper);
            g.setFont (font (9.0f, true, 0.04f));
            g.drawText (group < numSlots ? String (group + 1) + " " + String (typeSpec (typeOf (group)).name).substring (0, 3) : String ("ALL"),
                        box, Justification::centred);
        }
        // Column labels
        g.setFont (font (9.0f, true, 0.0f));
        for (int d = 0; d < numDests; ++d)
        {
            const auto col = Rectangle<float> (grid.getX() + (float) d * cw, grid.getY() - 17.0f, cw, 15.0f);
            const bool hot = hover.y == d;
            if (hot) { g.setColour (ink); g.fillRect (col); }
            g.setColour (hot ? paper : (destUsable (d) ? ink : grey));
            g.drawText (destShortLabel (d), col, Justification::centred);
        }
        // Row labels
        for (int src = 0; src < numSources; ++src)
        {
            const auto row = Rectangle<float> ((float) labelX, grid.getY() + (float) src * ch, grid.getX() - (float) labelX - 4.0f, ch);
            const bool hot = hover.x == src;
            if (hot) { g.setColour (ink); g.fillRect (row); }
            g.setColour (hot ? paper : ink);
            g.setFont (font (10.0f, true));
            g.drawText (sourceNames[(size_t) src], row.reduced (4.0f, 0.0f), Justification::centredLeft);
        }

        // Unusable columns are hatched out
        for (int d = 0; d < numDests; ++d)
            if (! destUsable (d))
            {
                g.setColour (paper);
                g.fillRect (Rectangle<float> (grid.getX() + (float) d * cw, grid.getY(), cw, grid.getHeight()));
            }

        // Grid lines
        g.setColour (faint);
        for (int src = 0; src <= numSources; ++src)
            g.drawHorizontalLine ((int) (grid.getY() + (float) src * ch), grid.getX(), grid.getRight());
        for (int d = 0; d <= numDests; ++d)
            g.drawVerticalLine ((int) (grid.getX() + (float) d * cw), grid.getY(), grid.getBottom());
        g.setColour (grey);
        for (int group = 1; group <= numSlots; ++group)
            g.drawVerticalLine ((int) (grid.getX() + (float) group * 2.0f * cw), grid.getY(), grid.getBottom());

        // Pins
        for (int src = 0; src < numSources; ++src)
            for (int d = 0; d < numDests; ++d)
            {
                const auto cell = Rectangle<float> (grid.getX() + (float) d * cw, grid.getY() + (float) src * ch, cw, ch);
                const float v = valueAt (src, d);
                const bool hot = hover == Point<int> (src, d);
                if (std::abs (v) < 0.005f)
                {
                    if (! destUsable (d)) continue;
                    g.setColour (hot ? ink : grey);
                    g.fillEllipse (cell.withSizeKeepingCentre (hot ? 5.0f : 2.5f, hot ? 5.0f : 2.5f));
                    continue;
                }
                const float maxD = jmin (cw, ch) - 4.0f;
                const float dia  = jmax (5.0f, maxD * std::sqrt (std::abs (v)));
                const auto  pin  = cell.withSizeKeepingCentre (dia, dia);
                g.setColour (destUsable (d) ? ink : grey);
                if (v > 0.0f) g.fillEllipse (pin);
                else          g.drawEllipse (pin.reduced (1.0f), 2.2f);
            }

        // Read-out
        auto foot = Rectangle<float> (grid.getX() - 44.0f, grid.getBottom() + 4.0f, grid.getWidth() + 44.0f, 16.0f);
        g.setFont (font (10.5f, true));
        if (hover.x >= 0)
        {
            const int amount = roundToInt (valueAt (hover.x, hover.y) * 100.0f);
            g.setColour (ink);
            g.drawText (String (sourceNames[(size_t) hover.x]) + String (CharPointer_UTF8 ("  \xe2\x86\x92  ")) + destLongLabel (hover.y)
                            + "   " + (amount > 0 ? "+" : "") + String (amount),
                        foot, Justification::centredLeft);
        }
        else
        {
            g.setColour (grey);
            g.drawText (String::fromUTF8 ("CLICK  \xc2\xb7  DRAG  \xc2\xb7  ALT FLIPS  \xc2\xb7  DOUBLE-CLICK CLEARS"), foot, Justification::centredLeft);
        }

        g.setColour (ink);
        g.drawRect (getLocalBounds(), 2);
    }

    void mouseMove (const juce::MouseEvent& e) override { mousePos = e.position; setHover (cellAt (e.position)); repaint (0, 0, getWidth(), 28); }
    void mouseExit (const juce::MouseEvent&) override   { mousePos = { -100.0f, -100.0f }; setHover ({ -1, -1 }); repaint(); }

    // A musical random patch: a few pins on live targets, gentle on pitch.
    void randomise()
    {
        auto& rnd = juce::Random::getSystemRandom();
        std::vector<int> usable;
        for (int d = 0; d < numDests; ++d) if (destUsable (d)) usable.push_back (d);
        std::array<float, numSources * numDests> next {};
        const int count = 3 + rnd.nextInt (4);
        for (int i = 0; i < count && ! usable.empty(); ++i)
        {
            const int src = rnd.nextInt (numSources);
            const int d   = usable[(size_t) rnd.nextInt ((int) usable.size())];
            float depth = 0.15f + 0.6f * rnd.nextFloat();
            if (d == dstPitch) depth *= (src == srcLfo1 || src == srcLfo2 || src == srcChaos || src == srcWheel) ? 0.06f : 0.5f;
            if (d == dstLevel) depth *= 0.5f;
            next[(size_t) (src * numDests + d)] = rnd.nextBool() ? depth : -depth;
        }
        applyAll (next);
    }

    void clearAll() { applyAll ({}); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (randomButton().contains (e.position)) { randomise(); return; }
        if (clearButton().contains (e.position))  { clearAll();  return; }
        active = cellAt (e.position);
        if (active.x >= 0 && ! destUsable (active.y)) active = { -1, -1 };
        setHover (active);
        if (active.x < 0) return;
        auto* p = param (active.x, active.y);
        p->beginChangeGesture();
        float v = valueAt (active.x, active.y);
        if (e.mods.isAltDown() || e.mods.isPopupMenu())  v = -v;
        else if (std::abs (v) < 0.005f)                  v = 0.5f;
        set (*p, v);
        dragStart = v;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (active.x < 0) return;
        const float v = juce::jlimit (-1.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / 90.0f);
        set (*param (active.x, active.y), std::abs (v) < 0.02f ? 0.0f : v);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (active.x >= 0) param (active.x, active.y)->endChangeGesture();
        active = { -1, -1 };
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto c = cellAt (e.position);
        if (c.x < 0) return;
        auto* p = param (c.x, c.y);
        p->beginChangeGesture();
        set (*p, 0.0f);
        p->endChangeGesture();
    }

private:
    static constexpr int labelX = 8;

    juce::Rectangle<float> randomButton() const { return { (float) getWidth() - 174.0f, 5.0f, 64.0f, 18.0f }; }
    juce::Rectangle<float> clearButton()  const { return { (float) getWidth() - 106.0f, 5.0f, 64.0f, 18.0f }; }

    void applyAll (const std::array<float, numSources * numDests>& values)
    {
        for (size_t i = 0; i < params.size(); ++i)
        {
            auto* p = params[i];
            const float norm = p->convertTo0to1 (values[i]);
            if (! juce::approximatelyEqual (p->getValue(), norm))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (norm);
                p->endChangeGesture();
            }
        }
        repaint();
    }

    juce::Rectangle<float> gridArea() const
    {
        auto r = getLocalBounds().toFloat().reduced (8.0f);
        r.removeFromTop (28.0f + 38.0f);
        r.removeFromBottom (20.0f);
        r.removeFromLeft (48.0f);
        return r;
    }
    float cellWidth()  const { return gridArea().getWidth()  / (float) numDests; }
    float cellHeight() const { return gridArea().getHeight() / (float) numSources; }

    juce::Point<int> cellAt (juce::Point<float> p) const
    {
        const auto grid = gridArea();
        if (! grid.contains (p)) return { -1, -1 };
        return { juce::jlimit (0, numSources - 1, (int) ((p.y - grid.getY()) / cellHeight())),
                 juce::jlimit (0, numDests - 1,   (int) ((p.x - grid.getX()) / cellWidth())) };
    }

    juce::RangedAudioParameter* param (int src, int d) const { return params[(size_t) (src * numDests + d)]; }
    float valueAt (int src, int d) const { auto* p = param (src, d); return p->convertFrom0to1 (p->getValue()); }
    void  set (juce::RangedAudioParameter& p, float v) { p.setValueNotifyingHost (p.convertTo0to1 (v)); repaint(); }
    void  setHover (juce::Point<int> c) { if (c != hover) { hover = c; repaint(); } }

    void timerCallback() override
    {
        float sum = 0.0f;
        for (auto* p : params) sum += p->getValue() * 1.618f + sum * 0.001f;
        for (int slot = 0; slot < numSlots; ++slot) sum += (float) typeOf (slot) * (float) (slot + 3) * 7.0f;
        if (! juce::exactlyEqual (sum, lastSum)) { lastSum = sum; repaint(); }
    }

    juce::AudioProcessorValueTreeState& state;
    std::array<juce::RangedAudioParameter*, numSources * numDests> params {};
    std::array<std::atomic<float>*, numSlots> slotTypes {};
    juce::Point<int> hover { -1, -1 }, active { -1, -1 };
    float dragStart = 0.0f, lastSum = -1.0f;
    juce::Point<float> mousePos { -100.0f, -100.0f };
};
} // namespace golum::ui
