


#pragma once
//==============================================================================
// StyleLevelsPanel.h — the STYLE LEVELS block of the SET EDITOR.
//
//   +- STYLE LEVELS - <the loaded style> ------------------------------------+
//   |    [ BOOST                   ]                                         |
//   |    [ FOLLOW PROGRAMMED GAINS ]                                         |
//   |    Per style - live. SAVE SET keeps it with this style.                |
//   +------------------------------------------------------------------------+
//
// Two controls.  That is the whole panel.
//
// ── WHY SO FEW ───────────────────────────────────────────────────────────────
//
// It used to carry ten: three role-fader percentages and four switches for
// automatic corrections, on top of BOOST, MAKEUP and IGNORE STYLE VOLUMES.
// Every one of them was a gain stage the user could not see on the mixer,
// quietly moving levels underneath the faders they had just set.
//
// The role percentages are the MIXER's job now and the per-slot shaping is the
// SOUND EDITOR's.  MAKEUP went last, and for the sharpest version of the same
// reason: it normalised the style bus using a figure computed from the user's
// own faders and calibration, so turning one instrument up moved everything
// else - and only at the next style load, so the cause and the effect were
// never in the same gesture.  How loud the band sits is now one number the
// player sets by hand, on STYLE VOLUME's own detent.
//
// IGNORE STYLE VOLUMES went with it because FOLLOW at 0 IS that switch.  The
// same collapse MAKEUP's own on/off button made once: a depth whose zero is the
// off position does not need a button beside it.
//
// ── THE SCALE ────────────────────────────────────────────────────────────────
//
// Both sliders read 0..100 in 101 steps, 0 = no effect, 100 = full effect.  The
// same scale on both, because they answer the same question: how much of this?
//
//   BOOST   0 -> untouched          100 -> +24 dB on the style bus
//   FOLLOW  0 -> style gains ignored 100 -> the style obeyed exactly
//
// (This block still described MAKEUP and IGNORE STYLE VOLUMES after both were
// deleted - a comment claiming two controls that are not on the panel, which is
// worse than no comment because it is believable.)
//
// FOLLOW PROGRAMMED GAINS is a DEPTH.  A style does not state its channel
// volumes once: it writes a level per channel when it loads, then more at every
// section boundary and through every fill.  All of that used to land in full, so
// a level set by hand was taken back a few seconds later at the next variation
// with nothing on screen to explain why.
//
// At 100 the style is obeyed as written, which is what every build before this
// control did.  At 25 each gain travels a quarter of the way from where the
// user's fader already sits to where the style asked for it, so the arrangement
// keeps its shape and loses most of its travel.  At 0 the style's gain writing
// is ignored completely - which is what the IGNORE STYLE VOLUMES button used to
// be, and why it no longer needs to exist.
//
// Two exceptions, both in StylePlayer rather than here: a CC 7 arriving WITH a
// program change is the style correcting for an instrument it just swapped and
// lands in full at any depth, and CC 11 expression - the swells and ending
// fades - is never touched at all.
//
// ── NO DEFAULTS BUTTONS ──────────────────────────────────────────────────────
//
// DEFAULTS and SAVE AS DEFAULT are gone with grex_levels.xml.  Every set carries
// these values, so a template file was a third owner of something that already
// had one too many.  The defaults are compiled in: BOOST 80 and FOLLOW 100 -
// and FOLLOW's default is 100 precisely because that is what every build before
// it did, so no existing set changes character on load.
//==============================================================================

#include "AssignPopup.h"
#include <JuceHeader.h>
#include <functional>
#include <vector>

#include "InstrEditPanel.h"     // GoldSlider / InstrEditStyle
#include "StyleLevels.h"

class StyleLevelsPanel : public juce::Component
{
public:
    /** A value changed.  The host re-applies the style so the new level is
        audible without the user having to reload it by hand. */
    std::function<void()> onLevelsChanged;

    StyleLevelsPanel()
    {
        // 101 steps across 0..100 - whole numbers, so a value can be read off,
        // written down and dialled again exactly.
        boost.setStep (1.0f);

        // HORIZONTAL.  These two read as amounts on a scale, not as faders in a
        // mixer strip - and a horizontal track shows the 0..100 span at a glance
        // where a vertical one makes you read the number to know where you are.
        boost.setHorizontal (true);

        for (auto* s : allSliders())
        {
            addAndMakeVisible (*s);
            s->onChange = [this] (float) { push(); };
        }

        hint.setText ("Per style - live. SAVE SET keeps it with this style.",
                      juce::dontSendNotification);
        hint.setColour (juce::Label::textColourId, InstrEditStyle::kPanelLabel.withAlpha (0.70f));
        hint.setFont (juce::Font (13.0f, juce::Font::plain));
        addAndMakeVisible (hint);

        refreshFromState();
    }

    /** The style these levels belong to, for the frame title. */
    void setStyleName (const juce::String& name)
    {
        styleName = name;
        repaint();
    }

    /** Pull every control from the live settings - after a load or a set change. */
    void refreshFromState()
    {
        auto& sl = Betel::StyleLevels::get();
        seeding = true;

        boost .setValue (sl.boostValue());


        seeding = false;
    }

    void paint (juce::Graphics& g) override
    {
        const auto title = styleName.isNotEmpty() ? "STYLE LEVELS - " + styleName.toUpperCase()
                                                  : juce::String ("STYLE LEVELS");
        InstrEditStyle::paintComponentFrame (g, getLocalBounds(), title);
    }

    void resized() override
    {
        auto inner = InstrEditStyle::componentFrameContent (getLocalBounds());

        // ── ONE BLOCK, ONE COLUMN ────────────────────────────────────────────
        //
        // The right-hand toggle column is gone with IGNORE STYLE VOLUMES, so both
        // sliders now run the FULL width of the frame.  That is not just tidying:
        // FOLLOW PROGRAMMED GAINS is a long label, and it had nowhere to sit while
        // a third of the row was reserved for a button.
        //
        // TWO rows again, so the arithmetic is back to /2 with one gap, and the
        // row-height floor goes back up to 52 - it was only lowered to 40 to fit
        // three rows, and a floor no longer needed is a floor that should be
        // returned, or the next person reads it as a constraint that never was.
        const int rowGap = 14;
        const int hintH  = 22;

        const int rowH   = juce::jlimit (52, 76,
                                         inner.getHeight() - hintH - 10);
        const int blockH = rowH;

        auto block = inner.removeFromTop (juce::jmin (blockH, inner.getHeight()));

        // ONE ROW NOW.  FOLLOW PROGRAMMED GAINS is gone: it blended the fader
        // between the player's level and the style's, and that competition no
        // longer exists - the style states the base and the mixer multiplies
        // afterwards, so there is nothing left to blend between.
        boost.setBounds (block.removeFromTop (rowH));

        // Directly under the block rather than pinned to the frame's bottom edge,
        // which is what left the dead band below the last slider.
        inner.removeFromTop (10);
        hint.setBounds (inner.removeFromTop (hintH));
    }

    //==========================================================================
    // Register the two sliders for MIDI assignment.  Public because SetEditorTab
    // forwards to it; the panel owns the widgets, so it owns the ids.
    //==========================================================================
    void attachRemotes (Betel::RemoteAssignHub& hub)
    {
        // StyleFollow is deliberately no longer attached. The RemoteId enum
        // keeps the entry so existing saved CC maps do not renumber - an id is
        // a persistence key, and removing one silently re-points every
        // assignment above it.
        hub.attach (boost, Betel::RemoteId::StyleBoost);
    }

private:
    std::vector<GoldSlider*> allSliders() { return { &boost }; }

    void push()
    {
        if (seeding) return;

        auto& sl = Betel::StyleLevels::get();
        sl.setBoost (boost.getValue());

        if (onLevelsChanged) onLevelsChanged();
    }

    // 0 = no effect, 100 = full effect, on both.  Defaults compiled in.
    GoldSlider boost { "BOOST", 0.0f, 100.0f, Betel::StyleLevels::kDefaultBoost, "" };

    juce::Label      hint;
    juce::String     styleName;
    bool             seeding = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StyleLevelsPanel)
};

// The StyleLevelsWindow that used to live here is gone.  The panel is mounted
// directly in the SET EDITOR tab now (see SetEditorTab.h), so a floating window
// over the top of it would be a second door into the same room - and the tab is
// the better one, because levels have to be judged against a playing style and
// a window sitting over the transport gets in the way of that.
