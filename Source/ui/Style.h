#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace golum::ui
{
// Bauhaus palette: ink on paper. Greys only for secondary structure.
inline const juce::Colour ink   { 0xff0e0e0e };
inline const juce::Colour paper { 0xfff4f3ef };
inline const juce::Colour white { 0xffffffff };
inline const juce::Colour grey  { 0xffb9b8b3 };
inline const juce::Colour faint { 0xffdedcd6 };

inline juce::Font font (float size, bool bold = false, float kerning = 0.06f)
{
    return juce::Font (juce::FontOptions ("Futura", size, bold ? juce::Font::bold : juce::Font::plain))
               .withExtraKerningFactor (kerning);
}

enum class Icon { disc, ring, grain, square, squareDisc, triangle, ramp, halfDisc, cross, hollowSquare, bar };

inline void drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> r, juce::Colour c)
{
    using namespace juce;
    r = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight()), jmin (r.getWidth(), r.getHeight()));
    g.setColour (c);
    switch (icon)
    {
        case Icon::disc:         g.fillEllipse (r); break;
        case Icon::ring:         g.drawEllipse (r.reduced (1.5f), 3.0f); break;
        case Icon::square:       g.fillRect (r.reduced (1.0f)); break;
        case Icon::hollowSquare: g.drawRect (r.reduced (1.5f), 3.0f); break;
        case Icon::bar:          g.fillRect (r.withSizeKeepingCentre (r.getWidth(), r.getHeight() * 0.3f)); break;
        case Icon::squareDisc:
            g.fillRect (r.reduced (1.0f));
            g.setColour (c.contrasting (1.0f));
            g.fillEllipse (r.reduced (r.getWidth() * 0.27f));
            break;
        case Icon::triangle:
        {
            Path p; p.addTriangle (r.getCentreX(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getBottom());
            g.fillPath (p);
            break;
        }
        case Icon::ramp:
        {
            Path p; p.addTriangle (r.getX(), r.getBottom(), r.getRight(), r.getY(), r.getRight(), r.getBottom());
            g.fillPath (p);
            break;
        }
        case Icon::halfDisc:
        {
            Path p; p.addPieSegment (r, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, 0.0f);
            g.fillPath (p);
            g.drawEllipse (r.reduced (1.0f), 2.0f);
            break;
        }
        case Icon::cross:
            g.drawLine (r.getX(), r.getY(), r.getRight(), r.getBottom(), 3.5f);
            g.drawLine (r.getRight(), r.getY(), r.getX(), r.getBottom(), 3.5f);
            break;
        case Icon::grain:
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    if ((i + j) % 2 == 0)
                        g.fillRect (Rectangle<float> (r.getX() + r.getWidth() * (float) i / 3.0f, r.getY() + r.getHeight() * (float) j / 3.0f,
                                                      r.getWidth() / 3.0f, r.getHeight() / 3.0f).reduced (0.5f));
            break;
    }
}

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, paper);
        setColour (juce::PopupMenu::textColourId, ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, ink);
        setColour (juce::PopupMenu::highlightedTextColourId, paper);
        setColour (juce::TooltipWindow::backgroundColourId, ink);
        setColour (juce::TooltipWindow::textColourId, paper);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        using namespace juce;
        const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float size  = jmin (bounds.getWidth(), bounds.getHeight());
        const auto  r     = bounds.withSizeKeepingCentre (size, size).reduced (2.0f);
        const auto  c     = r.getCentre();
        const float radius = r.getWidth() * 0.5f;

        const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
        const float angle  = startAngle + pos * (endAngle - startAngle);
        const float origin = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

        // track
        Path track;
        track.addCentredArc (c.x, c.y, radius - 3.0f, radius - 3.0f, 0.0f, startAngle, endAngle, true);
        g.setColour (grey);
        g.strokePath (track, PathStrokeType (1.5f));

        // value arc — the thick Bauhaus stroke
        Path value;
        value.addCentredArc (c.x, c.y, radius - 3.0f, radius - 3.0f, 0.0f, jmin (origin, angle), jmax (origin, angle), true);
        g.setColour (ink);
        g.strokePath (value, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::butt));

        // body
        const float bodyR = radius * 0.62f;
        g.setColour (slider.isMouseOverOrDragging() ? Colour (0xff2a2a2a) : ink);
        g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        // pointer
        const auto tip  = c.getPointOnCircumference (bodyR * 0.85f, angle);
        const auto base = c.getPointOnCircumference (bodyR * 0.15f, angle);
        g.setColour (white);
        g.drawLine ({ base, tip }, 2.5f);
    }

    juce::Font getPopupMenuFont() override { return font (14.0f); }
};
} // namespace golum::ui
