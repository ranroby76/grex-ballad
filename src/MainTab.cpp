
#include "MainTab.h"

// ── Static name tables ────────────────────────────────────────────────────────

static const juce::StringArray kSoloNames {
    "CH. 17", "CH. 18", "CH. 19", "CH. 20",
    "CH. 21", "CH. 22", "CH. 23", "CH. 24"
};

static const juce::StringArray kStyleNames {
    "DRUMS",   "PERC",    "BASS",    "CHORD 1",
    "CHORD 2", "PAD",     "LEAD 1",  "LEAD 2"
};

static const juce::StringArray kVariNames {
    "INTRO 1", "INTRO 2", "INTRO 3", "INTRO 4",
    "VAR 1",   "VAR 2",   "VAR 3",   "VAR 4",
    "FILL 1",  "FILL 2",  "FILL 3",  "FILL 4",
    "BRAKE",   "END 1",   "END 2",   "END 3"
};

// =====================================================================================
//  Helpers
// =====================================================================================
void MainTab::initSectionLabel(juce::Label& lbl, const juce::String& text)
{
    lbl.setText(text, juce::dontSendNotification);
    lbl.setFont(juce::Font(12.5f, juce::Font::bold));
    lbl.setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.85f));
    lbl.setJustificationType(juce::Justification::centredLeft);
    lbl.setOpaque(false);
}

void MainTab::layoutRow(juce::Component** items, int count,
                        int x, int y, int totalW, int h, int gap)
{
    if (count <= 0) return;
    const int totalGaps = gap * (count - 1);
    const float btnW = (float)(totalW - totalGaps) / (float)count;

    for (int i = 0; i < count; ++i)
    {
        const int bx = x + (int)std::round(i * (btnW + (float)gap));
        const int bw = (i == count - 1) ? (x + totalW - bx) : (int)std::round(btnW);
        items[i]->setBounds(bx, y, bw, h);
    }
}

// =====================================================================================
//  setSelectedVariation
// =====================================================================================
void MainTab::setSelectedVariation(int i, bool /*notify*/)
{
    i = juce::jlimit(0, 15, i);
    selectedVariation = i;
    for (int j = 0; j < 16; ++j)
        variButtons[j].setToggleState(j == i, juce::dontSendNotification);
}

// =====================================================================================
//  setSoloSingleMode
// =====================================================================================
void MainTab::setSoloSingleMode(bool isSingle)
{
    soloSingleMode = isSingle;

    if (isSingle)
    {
        int firstOn = -1;
        for (int i = 0; i < 8; ++i)
            if (soloButtons[i].getToggleState()) { firstOn = i; break; }

        for (int i = 0; i < 8; ++i)
            soloButtons[i].setToggleState(i == firstOn, juce::dontSendNotification);

        // The collapse changed the effective selection -- push the new mask to
        // the host, otherwise the engine keeps layering the old MULTI set
        // while the UI shows a single instrument.
        juce::uint8 mask = 0;
        for (int j = 0; j < 8; ++j)
            if (soloButtons[j].getToggleState()) mask |= (juce::uint8) (1u << j);
        if (onSoloMaskChanged) onSoloMaskChanged (mask);
    }
}

// =====================================================================================
//  Constructor
// =====================================================================================
MainTab::MainTab()
{
    setOpaque(false);

    initSectionLabel(lblSolo,        "SOLO ELEMENTS");
    initSectionLabel(lblStyle,       "STYLE ELEMENTS ON \\ OFF");
    initSectionLabel(lblVariations,  "VARIATIONS");
    initSectionLabel(lblPlayControl, "PLAY CONTROL");

    addAndMakeVisible(lblSolo);
    addAndMakeVisible(lblStyle);
    addAndMakeVisible(lblVariations);
    addAndMakeVisible(lblPlayControl);

    // ── Solo buttons (MIDI ch 17-24) ─────────────────────────────────────────
    auto rebuildSoloMaskAndNotify = [this]()
    {
        juce::uint8 mask = 0;
        for (int j = 0; j < 8; ++j)
            if (soloButtons[j].getToggleState()) mask |= (juce::uint8) (1u << j);
        if (onSoloMaskChanged) onSoloMaskChanged (mask);
    };

    for (int i = 0; i < 8; ++i)
    {
        soloButtons[i].setButtonText(kSoloNames[i]);

        // SOLO 1..8, set once and never touched again.
        //
        // The button TEXT is replaced with the loaded instrument's name by the
        // 30 Hz mirror, so it cannot also carry the slot number - and a slot
        // number is the one thing about these eight that never changes. It goes
        // in the corner, where it stays put while the name underneath it moves.
        //
        // Not "CH. 17" like the initial caption: the player thinks in SOLO 1-8,
        // and the MIDI channel is only interesting when wiring something up.
        //
        // ── TWO OF THE EIGHT ARE LAMPS, NOT BUTTONS ──────────────────────
        //
        // SOLO 8 is the HARMONY channel; SOLO 7 is the MANUAL BASS channel.
        // Neither is something you switch on from this row - harmony lives on
        // the feature panel's power switch and manual bass on its own button -
        // and a second control for one state is a second control that can
        // disagree with it. Left pressable they would also be traps: six
        // identical neighbours that layer the lead, and two that quietly do
        // something else.
        //
        // THEY ARE STILL DRAWN AS ORDINARY BUTTONS WITH A LIT LED, which is
        // the change from the old HARMONY plate. Plate mode returns out of
        // paintButton before the LED bar is reached, so a plate can never show
        // whether its feature is actually on - the one thing a player wants to
        // know at a glance. Now the row is eight buttons that all look alike
        // and two of them simply cannot be pressed.
        //
        // THREE SETTINGS MAKE A LAMP, and the third is the subtle one:
        //   setClickingTogglesState(false) - a click cannot flip it
        //   setInterceptsMouseClicks(false) - a click does not reach it at all
        //   setLedFollowsPlayingOnly(true)  - the highlight follows setPlaying()
        //                                     instead of the toggle state
        //
        // That last one matters because the toggle state of these eight IS the
        // solo mask: MainComponent mirrors the processor's mask onto it thirty
        // times a second, and rebuildSoloMaskAndNotify reads it back. Lighting
        // a lamp by writing its toggle would therefore be writing the solo
        // mask, and the lamp would silently enable its own slot on the right
        // hand. setPlaying is a purely visual channel with no such meaning.
        //
        // NOT setEnabled(false): the normal paint path treats a disabled button
        // as UNAVAILABLE and refuses to light its LED at all, which is exactly
        // what these two need to do.
        const bool isLamp = (i == LedButton::kHarmonySoloSlot
                          || i == LedButton::kManualBassSoloSlot);

        if (isLamp)
        {
            const bool harmony = (i == LedButton::kHarmonySoloSlot);

            soloButtons[i].setButtonText (harmony ? "HARMONY" : "M.BASS");
            soloButtons[i].setCornerTag  ("SOLO " + juce::String (i + 1));
            soloButtons[i].setMode (LedButton::Mode::Toggle);
            soloButtons[i].setClickingTogglesState (false);
            soloButtons[i].setInterceptsMouseClicks (false, false);
            soloButtons[i].setLedFollowsPlayingOnly (true);
            soloButtons[i].setPlaying (false);      // lit by the 30 Hz mirror

            // ONE COLOUR PER FEATURE, so the row answers "which of the two is
            // live" without reading a word. Green for harmony, purple for
            // manual bass - and the purple is Harmonizer::bassZone(), the same
            // value the tinted slot and the feature panel's own switch already
            // use, so there is one definition of "this is the bass zone".
            soloButtons[i].setLedColourOn (harmony ? Betel::Harmonizer::harmonyGreen()
                                                   : Betel::Harmonizer::bassZone());
        }
        else
        {
            soloButtons[i].setCornerTag("SOLO " + juce::String(i + 1));
            soloButtons[i].setMode(LedButton::Mode::Toggle);
        }

        // No handler on a lamp. It can never fire (clicks do not reach the
        // component), but an unreachable lambda that writes the solo mask is
        // the kind of thing that becomes reachable again the day someone makes
        // one of these pressable for a moment to test something.
        if (! isLamp)
        {
            soloButtons[i].onClick = [this, i, rebuildSoloMaskAndNotify]
            {
                if (soloSingleMode)
                {
                    for (int j = 0; j < 8; ++j)
                        soloButtons[j].setToggleState(j == i, juce::dontSendNotification);
                }
                rebuildSoloMaskAndNotify();
            };
        }

        addAndMakeVisible(soloButtons[i]);
    }

    // ── Style buttons (the 8 fixed style roles, default ON) ──────────────────
    for (int i = 0; i < 8; ++i)
    {
        // The ROLE is the thing that never changes, so it goes in the corner -
        // identical reasoning to SOLO 1-8 above. The caption starts as the role
        // too, so a button reads sensibly before any style has loaded, and the
        // 30 Hz mirror replaces it with the instrument name once one has.
        styleButtons[i].setButtonText(kStyleNames[i]);
        styleButtons[i].setCornerTag(kStyleNames[i]);
        styleButtons[i].setToggleState(true, juce::dontSendNotification);

        styleButtons[i].onClick = [this, i]
        {
            if (onStyleElementToggled)
                onStyleElementToggled (i, styleButtons[i].getToggleState());
        };

        addAndMakeVisible(styleButtons[i]);
    }

    // ── Variation buttons (selector) ──────────────────────────────────────────
    for (int i = 0; i < 16; ++i)
    {
        variButtons[i].setButtonText(kVariNames[i]);
        variButtons[i].setMode(LedButton::Mode::Toggle);
        // The LED follows the PLAYING state only, never the click: pressing a
        // variation queues the switch, and the button lights only once the
        // sequencer has actually moved to it (setCurrentlyPlayingVariation()
        // from the host's timer).  For VAR 1-4 exactly one is always lit (the
        // current main variation); intro / fill / break / ending light only
        // while their section is the one playing right now.
        variButtons[i].setLedFollowsPlayingOnly(true);

        // Update the visual selection AND notify the host so it can dispatch
        // the appropriate StyleSequencer command (intro / variation / fill /
        // break / ending).  The translation from button-index to section
        // lives in MainComponent so MainTab stays UI-only.
        variButtons[i].onClick = [this, i]
        {
            setSelectedVariation(i);
            if (onVariationClicked) onVariationClicked(i);
        };

        addAndMakeVisible(variButtons[i]);
    }

    setSelectedVariation(4);             // VAR 1 (internal selection bookkeeping)
    setCurrentlyPlayingVariation(4);     // VAR 1 lit immediately (last-played default)

    // ── Play controls ─────────────────────────────────────────────────────────
    btnFingered.setAlternateText("FINGERED");

    // ── RECORD / SONG PLAYER ─────────────────────────────────────────────────

    btnPlayStop.onClick = [this]
    {
        const bool wantsPlay = btnPlayStop.getToggleState();
        btnPlayStop.setButtonText (wantsPlay ? "STOP" : "PLAY");
        if (onPlayStopToggled) onPlayStopToggled (wantsPlay);
    };

    btnSyncPlay.onClick = [this]
    {
        if (onSyncPlayToggled) onSyncPlayToggled (btnSyncPlay.getToggleState());
    };

    btnOnPress.onClick = [this]
    {
        // ONPRESS = Sync-Stop: when toggled on, lifting all chord-zone keys
        // halts the band.  Off by default; user-armable.
        if (onSyncStopToggled) onSyncStopToggled (btnOnPress.getToggleState());
    };

    btnFunkey.onClick = [this]
    {
        if (onFunkeyToggled) onFunkeyToggled (btnFunkey.getToggleState());
    };

    btnCrash.onClick = [this]
    {
        if (onCrashClicked) onCrashClicked();
    };

    btnRestart.onClick = [this]
    {
        if (onRestartClicked) onRestartClicked();
    };

    btnFingered.onClick = [this]
    {
        // Toggle off (default) = SINGLE FINGER mode; toggle on = FINGERED.
        // The button text already swaps via setAlternateText("FINGERED").
        if (onChordModeToggled)
            onChordModeToggled (btnFingered.getToggleState());
    };

    // The style-info status strip that used to sit here is GONE.  It repeated
    // the style name, the tempo and the time signature - all three of which the
    // left panel already shows, larger and in one place - so it was a second
    // copy of the same facts competing for the eye above the transport.

    addAndMakeVisible(btnSyncPlay);
    addAndMakeVisible(btnPlayStop);
    addAndMakeVisible(btnOnPress);
    addAndMakeVisible(btnFunkey);
    addAndMakeVisible(btnCrash);
    addAndMakeVisible(btnFingered);
    addAndMakeVisible(btnRestart);
}

// =====================================================================================
//  Paint
// =====================================================================================
void MainTab::paint(juce::Graphics& g)
{
    auto drawSep = [&](juce::Label& lbl)
    {
        const int y = lbl.getBottom() + 1;
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawHorizontalLine(y, (float)lbl.getX(), (float)(lbl.getX() + lbl.getWidth()));
    };

    drawSep(lblSolo);
    drawSep(lblStyle);
    drawSep(lblVariations);
    drawSep(lblPlayControl);
}

// =====================================================================================
//  Layout  (918 x 435 canvas)
//
//  Section heights are expressed as fractions of H so the layout is
//  fully proportional and compresses gracefully at smaller heights.
// =====================================================================================
void MainTab::resized()
{
    const int W    = getWidth();
    const int H    = getHeight();
    const int padX = 6;
    const int usW  = W - 2 * padX;
    const int gap  = 2;

    const int labelH   = juce::jmax(14, (int)(H * 0.042f));   // ~18px
    const int btnH     = juce::jmax(48, (int)(H * 0.143f));   // ~62px  (sub-label fits)
    const int varBtnH  = juce::jmax(36, (int)(H * 0.101f));   // ~44px
    const int secGap   = juce::jmax(8,  (int)(H * 0.032f));   // ~14px
    const int labelPad = juce::jmax(2,  (int)(H * 0.007f));   // ~3px

    // Total height of the stacked control block, used to centre it vertically
    // within the working zone (4 section labels, 3 full-height button rows,
    // 2 variation rows, 3 section gaps + 1 inter-variation gap).
    const int totalContentH = 4 * (labelH + labelPad)
                            + 3 * btnH
                            + 2 * varBtnH + gap
                            + 3 * secGap;

    int y = juce::jmax(2, (H - totalContentH) / 2);

    // ── SOLO ELEMENTS ────────────────────────────────────────────────────────
    lblSolo.setBounds(padX, y, usW, labelH);
    y += labelH + labelPad;

    {
        juce::Component* items[8];
        for (int i = 0; i < 8; ++i) items[i] = &soloButtons[i];
        layoutRow(items, 8, padX, y, usW, btnH, gap);
    }
    y += btnH + secGap;

    // ── STYLE ELEMENTS ───────────────────────────────────────────────────────
    lblStyle.setBounds(padX, y, usW, labelH);
    y += labelH + labelPad;

    {
        juce::Component* items[8];
        for (int i = 0; i < 8; ++i) items[i] = &styleButtons[i];
        layoutRow(items, 8, padX, y, usW, btnH, gap);
    }
    y += btnH + secGap;

    // ── VARIATIONS ───────────────────────────────────────────────────────────
    //
    // Full width again.  These two rows and the PLAY CONTROL row below used to
    // give up a column down their right to the FILL METHOD selector; with the
    // selector gone (GRID is now the only timing there is) the width returns to
    // the buttons that were paying for it.
    lblVariations.setBounds(padX, y, usW, labelH);
    y += labelH + labelPad;

    {
        juce::Component* row1[8];
        for (int i = 0; i < 8; ++i) row1[i] = &variButtons[i];
        layoutRow(row1, 8, padX, y, usW, varBtnH, gap);
        y += varBtnH + gap;

        juce::Component* row2[8];
        for (int i = 0; i < 8; ++i) row2[i] = &variButtons[8 + i];
        layoutRow(row2, 8, padX, y, usW, varBtnH, gap);
        y += varBtnH + secGap;
    }

    // ── PLAY CONTROL ─────────────────────────────────────────────────────────
    {
        // The label takes the full width now the status strip is gone.
        lblPlayControl.setBounds (padX, y, usW, labelH);
        y += labelH + labelPad;

        // SEVEN SLOTS, COAST TO COAST.  It was eight, and the eighth was a
        // placeholder split at its mid-Y into RECORD and SONG PLAYER.  Both have
        // moved to their own area on the left panel, so the slot went with them
        // and the seven that remain share the full usW - every button in this
        // row is wider than it was, which is the point of the move.
        //
        // FUNKEY sits BETWEEN ONPRESS AND CRASH, which is where it belongs
        // rather than where there happened to be room: the row reads left to
        // right as things you do to the arrangement while it plays, and funk
        // character is one of those, not a setting.
        //
        // Everything widens going 8 -> 7, so nothing that fitted before can
        // stop fitting now.  If an eighth is ever wanted back, "SYNC PLAY" is
        // already two lines and "FINGERED" is the longest single word here -
        // that is the pair to check.
        juce::Component* items[7] = {
            &btnSyncPlay, &btnPlayStop, &btnOnPress, &btnFunkey,
            &btnCrash,    &btnFingered, &btnRestart
        };
        layoutRow(items, 7, padX, y, usW, btnH, gap);
    }
}
