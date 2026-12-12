#pragma once

#include "Components.h"

namespace golum::ui
{
inline Icon iconFor (SlotType t)
{
    switch (t)
    {
        case SlotType::orbit:  return Icon::disc;
        case SlotType::noise:  return Icon::grain;
        case SlotType::filter: return Icon::square;
        case SlotType::body:   return Icon::squareDisc;
        case SlotType::fold:   return Icon::triangle;
        case SlotType::drive:  return Icon::ramp;
        case SlotType::comb:   return Icon::ring;
        case SlotType::empty:
        case SlotType::count:  break;
    }
    return Icon::hollowSquare;
}

class Rack;

// One slot of the rack. Its header is the handle: click the name to change the
// module, drag it onto another slot to swap them, × empties the slot.
class SlotPanel final : public juce::Component
{
public:
    SlotPanel (Rack& r, juce::AudioProcessorValueTreeState& s, int index) : rack (r), state (s), slot (index) { rebuild(); }

    int  getSlot() const noexcept { return slot; }
    int  getType() const noexcept { return type; }
    bool isEmpty() const noexcept { return type == (int) SlotType::empty; }
    int  getColumns() const       { return typeSpec (type).columns; }

    int currentTypeFromState() const
    {
        return juce::jlimit (0, numSlotTypes - 1, (int) std::round (state.getRawParameterValue (slotTypeId (slot))->load()));
    }

    void rebuild()
    {
        type = currentTypeFromState();
        knobs.clear();
        const auto& spec = typeSpec (type);
        for (int k = 0; k < spec.numParams; ++k)
        {
            const auto ps = spec.params[(size_t) k];
            addAndMakeVisible (knobs.add (new Knob (state, slotParamId (slot, k), ps.label,
                                                    [ps] (double n) { return formatValue (ps, normToReal (ps, (float) n)); },
                                                    realToNorm (ps, ps.def))));
        }
        resized();
        repaint();
    }

    void setDropHighlight (bool on) { if (on != dropTarget) { dropTarget = on; repaint(); } }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override { hoverPos = e.position; repaint (0, 0, getWidth(), headerHeight); }
    void mouseExit (const juce::MouseEvent&) override   { hoverPos = { -100.0f, -100.0f }; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    static constexpr int headerHeight = 28;

private:
    juce::Rectangle<float> closeBox() const { return { (float) getWidth() - 24.0f, 5.0f, 18.0f, 18.0f }; }
    juce::Rectangle<float> headerBox() const { return { 0.0f, 0.0f, (float) getWidth(), (float) headerHeight }; }
    void showTypeMenu();

    Rack& rack;
    juce::AudioProcessorValueTreeState& state;
    const int slot;
    int type = 0;
    juce::OwnedArray<Knob> knobs;
    juce::Point<float> hoverPos { -100.0f, -100.0f };
    bool dragging = false, dropTarget = false, pressedHeader = false;
};

class Rack final : public juce::Component, private juce::Timer
{
public:
    explicit Rack (juce::AudioProcessorValueTreeState& s) : state (s)
    {
        for (int i = 0; i < numSlots; ++i)
            addAndMakeVisible (panels.add (new SlotPanel (*this, state, i)));
        startTimerHz (15);
    }

    void resized() override
    {
        constexpr int gap = 12;
        float weights = 0.0f;
        for (auto* p : panels) weights += weightOf (*p);
        const float unit = (float) (getWidth() - gap * (panels.size() - 1)) / weights;
        float x = 0.0f;
        for (int i = 0; i < panels.size(); ++i)
        {
            const float w = weightOf (*panels[i]) * unit;
            const int xi = juce::roundToInt (x);
            const int wi = (i == panels.size() - 1) ? getWidth() - xi : juce::roundToInt (x + w) - xi;
            panels[i]->setBounds (xi, 0, wi, getHeight());
            x += w + (float) gap;
        }
    }

    // Change a slot's module: fresh defaults, and its patch-field pins are cleared
    // (their meaning would change).
    void setType (int slot, int newType)
    {
        auto* typeParam = state.getParameter (slotTypeId (slot));
        gesture (*typeParam, typeParam->convertTo0to1 ((float) newType));
        const auto& spec = typeSpec (newType);
        for (int k = 0; k < paramsPerSlot; ++k)
            gesture (*state.getParameter (slotParamId (slot, k)),
                     k < spec.numParams ? realToNorm (spec.params[(size_t) k], spec.params[(size_t) k].def) : 0.0f);
        for (int src = 0; src < numSources; ++src)
            for (int t = 0; t < 2; ++t)
                if (auto* p = state.getParameter (matrixId (src, slotDest (slot, t))))
                    gesture (*p, p->convertTo0to1 (0.0f));
        refresh();
    }

    // Swap two slots completely: module, controls and patch-field pins.
    void swap (int a, int b)
    {
        if (a == b) return;
        auto swapParams = [this] (const juce::String& ida, const juce::String& idb)
        {
            auto* pa = state.getParameter (ida);
            auto* pb = state.getParameter (idb);
            const float va = pa->getValue(), vb = pb->getValue();
            gesture (*pa, vb);
            gesture (*pb, va);
        };
        swapParams (slotTypeId (a), slotTypeId (b));
        for (int k = 0; k < paramsPerSlot; ++k)
            swapParams (slotParamId (a, k), slotParamId (b, k));
        for (int src = 0; src < numSources; ++src)
            for (int t = 0; t < 2; ++t)
                swapParams (matrixId (src, slotDest (a, t)), matrixId (src, slotDest (b, t)));
        refresh();
    }

    void dragOver (int fromSlot, juce::Point<int> screenPos)
    {
        dragFrom = fromSlot;
        dropSlot = -1;
        for (auto* p : panels)
        {
            const bool over = p->getSlot() != fromSlot && p->getScreenBounds().contains (screenPos);
            p->setDropHighlight (over);
            if (over) dropSlot = p->getSlot();
        }
    }

    void dragEnd()
    {
        for (auto* p : panels) p->setDropHighlight (false);
        if (dragFrom >= 0 && dropSlot >= 0) swap (dragFrom, dropSlot);
        dragFrom = dropSlot = -1;
    }

    void refresh()
    {
        bool changed = false;
        for (auto* p : panels)
            if (p->currentTypeFromState() != p->getType()) { p->rebuild(); changed = true; }
        if (changed) resized();
    }

private:
    static float weightOf (const SlotPanel& p) { return p.isEmpty() ? 1.0f : juce::jmax ((float) p.getColumns(), 2.0f); }

    static void gesture (juce::RangedAudioParameter& p, float norm)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (norm);
        p.endChangeGesture();
    }

    void timerCallback() override { refresh(); }   // follows host automation and preset loads

    juce::AudioProcessorValueTreeState& state;
    juce::OwnedArray<SlotPanel> panels;
    int dragFrom = -1, dropSlot = -1;
};

// ── SlotPanel implementation ─────────────────────────────────────────────────
inline void SlotPanel::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& spec = typeSpec (type);
    auto r = getLocalBounds().toFloat();

    g.setColour (isEmpty() ? paper : white);
    g.fillRect (r);

    auto header = r.removeFromTop ((float) headerHeight);
    const bool headerHot = headerBox().contains (hoverPos) && ! closeBox().contains (hoverPos);
    g.setColour (isEmpty() ? (headerHot ? ink : grey) : ink);
    g.fillRect (header);

    auto h = header.reduced (8.0f, 0.0f);
    g.setColour (paper);
    g.setFont (font (11.0f, true));
    g.drawText (String (slot + 1).paddedLeft ('0', 2), h.removeFromLeft (20.0f), Justification::centredLeft);

    const String title = spec.name;
    const auto titleFont = font (13.0f, true, 0.14f);
    const float titleW = GlyphArrangement::getStringWidth (titleFont, title);

    // × (empties the slot) — not on an empty slot
    if (! isEmpty())
    {
        const auto cb = closeBox().reduced (4.0f);
        g.setColour (closeBox().contains (hoverPos) ? white : grey);
        g.drawLine (cb.getX(), cb.getY(), cb.getRight(), cb.getBottom(), 2.0f);
        g.drawLine (cb.getRight(), cb.getY(), cb.getX(), cb.getBottom(), 2.0f);
        h.removeFromRight (20.0f);
        if (h.getWidth() > titleW + 30.0f)     // icon only when the name still fits
        {
            drawIcon (g, iconFor ((SlotType) type), h.removeFromRight (14.0f).withSizeKeepingCentre (14.0f, 14.0f), paper);
            h.removeFromRight (4.0f);
        }

        g.setColour (paper);
        g.setFont (titleFont);
        g.drawFittedText (title, h.toNearestInt(), Justification::centredLeft, 1, 0.8f);
        if (titleW + 14.0f < h.getWidth())     // ▾ affordance after the name
        {
            Path tri;
            const float tx = h.getX() + titleW + 6.0f, ty = header.getCentreY();
            tri.addTriangle (tx, ty - 2.5f, tx + 7.0f, ty - 2.5f, tx + 3.5f, ty + 2.5f);
            g.fillPath (tri);
        }
    }

    if (isEmpty())
    {
        const auto plus = r.withSizeKeepingCentre (34.0f, 34.0f);
        g.setColour (r.contains (hoverPos) ? ink : grey);
        g.fillRect (plus.withSizeKeepingCentre (34.0f, 5.0f));
        g.fillRect (plus.withSizeKeepingCentre (5.0f, 34.0f));
        g.setColour (grey);
        const float dashes[] = { 5.0f, 5.0f };
        g.drawDashedLine (Line<float> (1.0f, 1.0f, 1.0f, (float) getHeight() - 1.0f), dashes, 2, 2.0f);
        g.drawDashedLine (Line<float> ((float) getWidth() - 1.0f, 1.0f, (float) getWidth() - 1.0f, (float) getHeight() - 1.0f), dashes, 2, 2.0f);
        g.drawDashedLine (Line<float> (1.0f, (float) getHeight() - 1.0f, (float) getWidth() - 1.0f, (float) getHeight() - 1.0f), dashes, 2, 2.0f);
    }
    else
    {
        g.setColour (ink);
        g.drawRect (getLocalBounds(), 2);
    }

    if (dropTarget)
    {
        g.setColour (ink);
        g.drawRect (getLocalBounds(), 5);
        g.setColour (ink.withAlpha (0.08f));
        g.fillRect (getLocalBounds());
    }
    if (dragging)
    {
        g.setColour (paper.withAlpha (0.6f));
        g.fillRect (getLocalBounds().withTrimmedTop (headerHeight));
    }
}

inline void SlotPanel::resized()
{
    const int cols = getColumns();
    auto r = getLocalBounds().reduced (4);
    r.removeFromTop (headerHeight + 4);
    const int rows = (knobs.size() + cols - 1) / juce::jmax (1, cols);
    const int cellW = r.getWidth() / juce::jmax (1, cols);
    const int cellH = r.getHeight() / juce::jmax (1, rows);
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (r.getX() + (i % cols) * cellW, r.getY() + (i / cols) * cellH, cellW, cellH);
}

inline void SlotPanel::mouseDown (const juce::MouseEvent& e)
{
    pressedHeader = headerBox().contains (e.position);
    dragging = false;
}

inline void SlotPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressedHeader || isEmpty()) return;
    if (! dragging && e.getDistanceFromDragStart() > 6)
    {
        dragging = true;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
    if (dragging)
        rack.dragOver (slot, e.getScreenPosition());
}

inline void SlotPanel::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
    {
        dragging = false;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
        rack.dragEnd();
        return;
    }
    if (pressedHeader && ! isEmpty() && closeBox().contains (e.position))
    {
        rack.setType (slot, (int) SlotType::empty);
        return;
    }
    if (pressedHeader || isEmpty())
        showTypeMenu();
}

inline void SlotPanel::showTypeMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("SLOT " + juce::String (slot + 1));
    for (int t = 1; t < numSlotTypes; ++t)
        menu.addItem (t + 1, typeSpec (t).name, true, t == type);
    menu.addSeparator();
    menu.addItem (1, "EMPTY", ! isEmpty(), false);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (headerBox().toNearestInt())),
                        [safe = juce::Component::SafePointer<SlotPanel> (this)] (int result)
                        {
                            if (safe != nullptr && result > 0 && result - 1 != safe->type)
                                safe->rack.setType (safe->slot, result - 1);
                        });
}
} // namespace golum::ui
