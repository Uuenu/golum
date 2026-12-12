#include "PluginEditor.h"
#include "Presets.h"

namespace golum::ui
{
using namespace juce;

// ── Orbit scope ──────────────────────────────────────────────────────────────
OrbitScope::OrbitScope (GolumProcessor& p)
    : proc (p),
      sides (p.state.getRawParameterValue (id::A_SIDES)),
      teeth (p.state.getRawParameterValue (id::A_TEETH)),
      rot   (p.state.getRawParameterValue (id::A_ROT))
{
    startTimerHz (40);
}

void OrbitScope::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (white);
    g.fillRect (bounds);

    auto header = bounds.removeFromTop (28.0f);
    g.setColour (ink);
    g.fillRect (header);
    g.setColour (paper);
    g.setFont (font (11.0f, true));
    g.drawText ("14", header.reduced (8.0f, 0.0f), Justification::centredLeft);
    g.setFont (font (13.0f, true, 0.14f));
    g.drawText ("ORBIT VIEW", header.reduced (36.0f, 0.0f), Justification::centredLeft);
    drawIcon (g, Icon::ring, header.removeFromRight (22.0f).withSizeKeepingCentre (14.0f, 14.0f), paper);

    auto body = bounds.reduced (10.0f);
    const float plotSize = jmin (body.getHeight(), body.getWidth() * 0.6f);
    auto plot = body.removeFromLeft (plotSize).withSizeKeepingCentre (plotSize, plotSize);
    const auto c = plot.getCentre();
    const float radius = plotSize * 0.46f;

    // frame: circle in a square
    g.setColour (faint);
    g.drawLine (plot.getX(), c.y, plot.getRight(), c.y, 1.0f);
    g.drawLine (c.x, plot.getY(), c.x, plot.getBottom(), 1.0f);
    g.drawEllipse (plot.withSizeKeepingCentre (radius * 2.0f, radius * 2.0f), 1.0f);

    // ideal polygon of ORBIT A
    {
        const float n = sides->load(), t = teeth->load(), a = rot->load() * MathConstants<float>::twoPi;
        golum::dsp::OrbitOsc osc;
        Path shape;
        constexpr int steps = 360;
        for (int i = 0; i <= steps; ++i)
        {
            float x, y;
            osc.tick (i == 0 ? 0.0 : 1.0 / steps, n, t, std::cos (a), std::sin (a), x, y);
            const Point<float> pt (c.x + x * radius * 0.92f, c.y - y * radius * 0.92f);
            if (i == 0) shape.startNewSubPath (pt); else shape.lineTo (pt);
        }
        g.setColour (grey);
        g.strokePath (shape, PathStrokeType (1.6f));
    }

    // live output trace
    {
        constexpr int count = 1024;
        const int w = proc.scopeWrite.load (std::memory_order_acquire);
        float peak = 0.0f;
        std::array<Point<float>, count> pts;
        for (int i = 0; i < count; ++i)
        {
            const int idx = (w - count + i + GolumProcessor::scopeSize) % GolumProcessor::scopeSize;
            pts[(size_t) i] = { proc.scopeL[(size_t) idx].load (std::memory_order_relaxed),
                                proc.scopeR[(size_t) idx].load (std::memory_order_relaxed) };
            peak = jmax (peak, std::abs (pts[(size_t) i].x), std::abs (pts[(size_t) i].y));
        }
        const float wanted = peak > 0.002f ? 1.0f / peak : gainFollower;
        gainFollower += (jlimit (0.5f, 60.0f, wanted) - gainFollower) * 0.15f;

        if (peak > 0.0005f)
        {
            Path trace;
            for (int i = 0; i < count; ++i)
            {
                // Rotate 45° so mono sits on the vertical axis (goniometer convention).
                const float l = pts[(size_t) i].x * gainFollower, r = pts[(size_t) i].y * gainFollower;
                const Point<float> pt (c.x + (r - l) * 0.7071f * radius * 0.9f, c.y - (l + r) * 0.7071f * radius * 0.9f);
                if (i == 0) trace.startNewSubPath (pt); else trace.lineTo (pt);
            }
            g.setColour (ink);
            g.strokePath (trace, PathStrokeType (1.3f));
        }
    }

    // typographic read-out
    auto info = body.reduced (14.0f, 0.0f).withSizeKeepingCentre (body.getWidth() - 28.0f, 162.0f);
    const float n = sides->load();
    auto line = [&] (const String& label, const String& value)
    {
        auto r = info.removeFromTop (54.0f);
        g.setColour (ink);
        g.setFont (font (10.0f, true, 0.12f));
        g.drawText (label, r.removeFromTop (14.0f), Justification::bottomLeft);
        g.setFont (font (26.0f, true, 0.0f));
        g.drawText (value, r, Justification::centredLeft);
    };
    line ("SIDES", n >= 11.95f ? String (CharPointer_UTF8 ("\xe2\x88\x9e")) : String (n, 2));
    line ("TEETH", String (roundToInt (teeth->load() * 100.0f)));
    line ("ROTATION", String (roundToInt (rot->load() * 360.0f)) + String (CharPointer_UTF8 ("\xc2\xb0")));

    g.setColour (ink);
    g.drawRect (getLocalBounds(), 2);
}

// ── Header ───────────────────────────────────────────────────────────────────
Header::Header (GolumProcessor& p) : proc (p)
{
    startTimerHz (30);
}

Rectangle<int> Header::presetArea() const
{
    return getLocalBounds().withTrimmedRight (196).removeFromRight (360).withSizeKeepingCentre (360, 44);
}

void Header::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    // composition: circle · square · triangle
    const float s = 46.0f, top = r.getCentreY() - s * 0.5f;
    g.setColour (ink);
    g.fillEllipse (0.0f, top, s, s);
    g.fillRect (s + 10.0f, top, s, s);
    Path tri;
    tri.addTriangle (2.0f * s + 20.0f, top + s, 2.0f * s + 20.0f + s * 0.5f, top, 3.0f * s + 20.0f, top + s);
    g.fillPath (tri);

    const float textX = 3.0f * s + 40.0f;
    g.setFont (font (54.0f, true, 0.16f));
    g.drawText ("GOLUM", Rectangle<float> (textX, r.getY() - 2.0f, 260.0f, r.getHeight()), Justification::centredLeft);
    g.setColour (ink);
    g.fillRect (textX + 262.0f, r.getCentreY() - 1.0f, 40.0f, 3.0f);
    g.setFont (font (11.0f, true, 0.18f));
    g.drawText ("ORBITAL MODULAR SYNTHESIS", Rectangle<float> (textX + 312.0f, r.getCentreY() - 16.0f, 300.0f, 16.0f), Justification::centredLeft);
    g.setColour (grey);
    g.drawText (String::fromUTF8 ("VERSION 0.1  \xc2\xb7  8 VOICES"), Rectangle<float> (textX + 312.0f, r.getCentreY() + 1.0f, 300.0f, 16.0f).withTrimmedRight (0.0f),
                Justification::centredLeft);

    // preset selector
    const auto pa = presetArea().toFloat();
    g.setColour (ink);
    g.fillRect (pa);
    auto inner = pa.reduced (2.0f);
    auto left  = inner.removeFromLeft (40.0f);
    auto right = inner.removeFromRight (40.0f);
    g.setColour (white);
    g.fillRect (inner);
    g.setColour (paper);
    Path l, rr;
    l.addTriangle (left.getCentreX() + 5.0f, left.getCentreY() - 7.0f, left.getCentreX() + 5.0f, left.getCentreY() + 7.0f, left.getCentreX() - 6.0f, left.getCentreY());
    rr.addTriangle (right.getCentreX() - 5.0f, right.getCentreY() - 7.0f, right.getCentreX() - 5.0f, right.getCentreY() + 7.0f, right.getCentreX() + 6.0f, right.getCentreY());
    g.fillPath (l);
    g.fillPath (rr);
    g.setColour (ink);
    const int program = proc.getCurrentProgram();
    g.setFont (font (10.0f, true, 0.12f));
    g.drawText (String (program + 1).paddedLeft ('0', 2), inner.reduced (10.0f, 0.0f), Justification::centredLeft);
    if (isPositiveAndBelow (program, (int) golum::factoryPresets().size()))
    {
        g.setColour (grey);
        g.drawText (golum::factoryPresets()[(size_t) program].pack, inner.reduced (10.0f, 0.0f), Justification::centredRight);
        g.setColour (ink);
    }
    g.setFont (font (17.0f, true, 0.12f));
    g.drawText (proc.getProgramName (program), inner, Justification::centred);

    // voice activity
    auto va = getLocalBounds().removeFromRight (176).toFloat().withSizeKeepingCentre (176.0f, 44.0f);
    g.setFont (font (10.0f, true, 0.14f));
    g.drawText ("VOICES", va.removeFromTop (14.0f), Justification::centredLeft);
    const float cell = 18.0f, gap = 4.0f;
    for (int i = 0; i < (int) voiceLevels.size(); ++i)
    {
        const auto sq = Rectangle<float> (va.getX() + (float) i * (cell + gap), va.getY() + 6.0f, cell, cell);
        g.setColour (ink);
        g.drawRect (sq, 2.0f);
        const float lv = voiceLevels[(size_t) i];
        if (lv > 0.001f)
            g.fillRect (sq.withSizeKeepingCentre (cell * jmin (1.0f, 0.3f + lv), cell * jmin (1.0f, 0.3f + lv)));
    }
}

void Header::mouseDown (const MouseEvent& e)
{
    const auto pa = presetArea();
    if (! pa.contains (e.getPosition())) return;
    const int x = e.getPosition().x - pa.getX();
    if (x < 42)                     { step (-1); return; }
    if (x > pa.getWidth() - 42)     { step (+1); return; }

    PopupMenu menu;
    String section;
    const auto& presets = golum::factoryPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        if (presets[(size_t) i].pack != section)
        {
            section = presets[(size_t) i].pack;
            menu.addSectionHeader (section);
        }
        menu.addItem (i + 1, String (i + 1).paddedLeft ('0', 2) + "   " + proc.getProgramName (i), true, i == proc.getCurrentProgram());
    }
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (pa)),
                        [safe = Component::SafePointer<Header> (this)] (int result)
                        {
                            if (safe != nullptr && result > 0)
                            {
                                safe->proc.setCurrentProgram (result - 1);
                                safe->proc.updateHostDisplay (AudioProcessor::ChangeDetails().withProgramChanged (true));
                                safe->repaint();
                            }
                        });
}

void Header::step (int delta)
{
    const int n = proc.getNumPrograms();
    proc.setCurrentProgram ((proc.getCurrentProgram() + delta + n) % n);
    proc.updateHostDisplay (AudioProcessor::ChangeDetails().withProgramChanged (true));
    repaint();
}

void Header::timerCallback()
{
    bool changed = false;
    auto& levels = proc.getEngine().voiceLevels;
    for (size_t i = 0; i < voiceLevels.size(); ++i)
    {
        const float v = levels[i].load (std::memory_order_relaxed);
        if (std::abs (v - voiceLevels[i]) > 0.01f) { voiceLevels[i] = v; changed = true; }
    }
    const int seen = proc.presetChanged.load();
    if (seen != lastSeen) { lastSeen = seen; changed = true; }
    if (changed) repaint();
}

// ── Canvas ───────────────────────────────────────────────────────────────────
Canvas::Canvas (GolumProcessor& p)
    : header (p), scope (p), pins (p.state),
      keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard)
{
    auto& s = p.state;
    using C = Module::Control;

    row1.add (new Module (s, "01", "ORBIT A", Icon::disc, 4,
        { C { id::A_SIDES, "SIDES" }, C { id::A_TEETH, "TEETH" }, C { id::A_ROT, "ROTATE" }, C { id::A_FM, "FM \xe2\x86\x90 B" },
          C { id::A_OCT, "OCTAVE" }, C { id::A_TUNE, "TUNE" }, C { id::A_LEVEL, "LEVEL" }, C { id::A_SWARM, "SWARM" } }));
    row1.add (new Module (s, "02", "ORBIT B", Icon::ring, 3,
        { C { id::B_SIDES, "SIDES" }, C { id::B_TEETH, "TEETH" }, C { id::B_ROT, "ROTATE" },
          C { id::B_OCT, "OCTAVE" }, C { id::B_TUNE, "TUNE" }, C { id::B_LEVEL, "LEVEL" } }));
    row1.add (new Module (s, "03", "NOISE", Icon::grain, 1,
        { C { id::NOISE_LEVEL, "LEVEL" }, C { id::NOISE_COLOR, "COLOR" } }));
    row1.add (new Module (s, "04", "FILTER", Icon::square, 3,
        { C { id::FLT_CUTOFF, "CUTOFF" }, C { id::FLT_RESO, "RESO" }, C { id::FLT_MORPH, "MORPH" },
          C { id::FLT_DRIVE, "DRIVE" }, C { id::FLT_KEY, "KEY" } }));
    row1.add (new Module (s, "05", "BODY", Icon::squareDisc, 2,
        { C { id::BODY_MIX, "MIX" }, C { id::BODY_MATERIAL, "MATTER" }, C { id::BODY_DECAY, "DECAY" }, C { id::BODY_BRIGHT, "BRIGHT" } }));
    row1.add (new Module (s, "06", "FOLD", Icon::triangle, 1,
        { C { id::FOLD_AMT, "FOLD" }, C { id::FOLD_SYM, "SYMM" } }));

    row2.add (new Module (s, "07", "ENV AMP", Icon::ramp, 2,
        { C { id::ENV1_A, "ATTACK" }, C { id::ENV1_D, "DECAY" }, C { id::ENV1_S, "SUSTAIN" }, C { id::ENV1_R, "RELEASE" } }));
    row2.add (new Module (s, "08", "ENV MOD", Icon::ramp, 2,
        { C { id::ENV2_A, "ATTACK" }, C { id::ENV2_D, "DECAY" }, C { id::ENV2_S, "SUSTAIN" }, C { id::ENV2_R, "RELEASE" } }));
    row2.add (new Module (s, "09", "LFO 1", Icon::halfDisc, 1,
        { C { id::LFO1_RATE, "RATE" }, C { id::LFO1_SHAPE, "SHAPE" } }));
    row2.add (new Module (s, "10", "LFO 2", Icon::halfDisc, 1,
        { C { id::LFO2_RATE, "RATE" }, C { id::LFO2_SHAPE, "SHAPE" } }));
    row2.add (new Module (s, "11", "CHAOS", Icon::cross, 1,
        { C { id::CHAOS_RATE, "RATE" }, C { id::CHAOS_TURB, "TURB" } }));
    row2.add (new Module (s, "12", "SPACE", Icon::hollowSquare, 2,
        { C { id::DLY_TIME, "TIME" }, C { id::DLY_FB, "FEEDBK" }, C { id::DLY_MIX, "MIX" }, C { id::SPREAD, "SPREAD" } }));
    row2.add (new Module (s, "13", "MASTER", Icon::bar, 2,
        { C { id::GLIDE, "GLIDE" }, C { id::MODE, "MODE" }, C { id::VOLUME, "VOLUME" } }));

    for (auto* m : row1) addAndMakeVisible (m);
    for (auto* m : row2) addAndMakeVisible (m);
    addAndMakeVisible (header);
    addAndMakeVisible (scope);
    addAndMakeVisible (pins);

    keyboard.setColour (MidiKeyboardComponent::whiteNoteColourId, white);
    keyboard.setColour (MidiKeyboardComponent::blackNoteColourId, ink);
    keyboard.setColour (MidiKeyboardComponent::keySeparatorLineColourId, ink);
    keyboard.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, grey.withAlpha (0.5f));
    keyboard.setColour (MidiKeyboardComponent::keyDownOverlayColourId, ink.withAlpha (0.85f));
    keyboard.setColour (MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);
    keyboard.setColour (MidiKeyboardComponent::upDownButtonBackgroundColourId, ink);
    keyboard.setColour (MidiKeyboardComponent::upDownButtonArrowColourId, paper);
    keyboard.setColour (MidiKeyboardComponent::textLabelColourId, ink);
    keyboard.setAvailableRange (36, 96);
    keyboard.setLowestVisibleKey (36);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setWantsKeyboardFocus (true);
    keyboard.setScrollButtonsVisible (false);
    addAndMakeVisible (keyboard);

    setSize (width, height);
}

void Canvas::paint (Graphics& g)
{
    g.fillAll (paper);
    // a single structural rule under the header
    g.setColour (ink);
    g.fillRect (20, 94, width - 40, 3);
}

void Canvas::resized()
{
    constexpr int margin = 20, gap = 12;
    header.setBounds (margin, 16, width - 2 * margin, 72);

    const int leftW  = 930;
    const int rightX = margin + leftW + gap + 4;
    const int rightW = width - margin - rightX;
    const int rowH   = 212, row1Y = 110, row2Y = row1Y + rowH + gap;

    auto layoutRow = [&] (OwnedArray<Module>& mods, int y)
    {
        float weights = 0.0f;
        for (auto* m : mods) weights += jmax ((float) m->getColumns(), 1.75f);
        const float unit = (float) (leftW - gap * (mods.size() - 1)) / weights;
        float x = (float) margin;
        for (int i = 0; i < mods.size(); ++i)
        {
            const float w = jmax ((float) mods[i]->getColumns(), 1.75f) * unit;
            const int xi = roundToInt (x);
            const int wi = (i == mods.size() - 1) ? margin + leftW - xi : roundToInt (x + w) - xi;
            mods[i]->setBounds (xi, y, wi, rowH);
            x += w + (float) gap;
        }
    };
    layoutRow (row1, row1Y);
    layoutRow (row2, row2Y);

    scope.setBounds (rightX, row1Y, rightW, rowH);
    const int pinsY = row2Y;
    pins.setBounds (rightX, pinsY, rightW, height - margin - pinsY);

    const int kbY = row2Y + rowH + gap;
    keyboard.setBounds (margin, kbY, leftW, height - margin - kbY);
    keyboard.setKeyWidth ((float) leftW / 36.0f);
    keyboard.setLowestVisibleKey (36);
}
} // namespace golum::ui

// ── Editor ───────────────────────────────────────────────────────────────────
GolumEditor::GolumEditor (GolumProcessor& p)
    : AudioProcessorEditor (p), canvas (p)
{
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
    setLookAndFeel (&lnf);
    addAndMakeVisible (canvas);

    setResizable (true, true);
    setResizeLimits (golum::ui::Canvas::width / 2, golum::ui::Canvas::height / 2,
                     golum::ui::Canvas::width * 2, golum::ui::Canvas::height * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) golum::ui::Canvas::width / (double) golum::ui::Canvas::height);
    setSize (golum::ui::Canvas::width, golum::ui::Canvas::height);
    setWantsKeyboardFocus (false);
}

GolumEditor::~GolumEditor()
{
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void GolumEditor::resized()
{
    const float scale = (float) getWidth() / (float) golum::ui::Canvas::width;
    canvas.setTransform (juce::AffineTransform::scale (scale));
    canvas.setBounds (0, 0, golum::ui::Canvas::width, golum::ui::Canvas::height);
}
