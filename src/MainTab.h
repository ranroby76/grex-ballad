
#pragma once
#include "BalladaPalette.h"   // Betel::Pal - the pool-blue accent scheme
#include "AssignPopup.h"
#include "Harmonizer.h"     // harmonyBlue(), shared by all four views
#include "SpaceAnimation.h" // the plate's starfield
#include <JuceHeader.h>

// =====================================================================================
//  LedButton
//  Toggle or Push button with a LED bar on top.
//  LED: dim blue when off, bright pool blue when on (override via setLedColourOn)
// =====================================================================================
class LedButton : public juce::TextButton
{
public:
    // Plate: draws like a button but is not one. Added for SOLO 8, which
    // BECAME the harmony channel and must stop looking pressable - its on/off
    // lives on the feature panel's power switch, and two controls for one state
    // is two controls that can disagree.
    enum class Mode { Toggle, Push, Selector, Plate };

    /** Solo slot index that carries the harmony voice.  Must match
        BetelgeuseProcessor::kHarmonySlot; stated here so MainTab does not need
        to include Main.h just for one integer. */
    static constexpr int kHarmonySoloSlot = 7;

    /** Solo slot index that carries MANUAL BASS - the left hand's own voice
        while that mode is on.  Must match BetelgeuseProcessor::kBassSlotDefault,
        and duplicated here for the same reason kHarmonySoloSlot is.

        Manual bass has no slot selector: it is one button, and it is always
        this slot.  (MULTI SPLIT's bass zone is separate and keeps its cycler -
        the two modes are mutually exclusive, so they never both want a slot.) */
    static constexpr int kManualBassSoloSlot = 6;

    LedButton(const juce::String& text = {}, Mode mode = Mode::Toggle)
        : juce::TextButton(text), buttonMode(mode)
    {
        setClickingTogglesState(mode == Mode::Toggle || mode == Mode::Selector);
    }

    void setMode(Mode m)
    {
        buttonMode = m;
        setClickingTogglesState(m == Mode::Toggle || m == Mode::Selector);
    }

    void setSubLabel(const juce::String& s) { subLabel = s; repaint(); }

    /** Override the background/border colour.  Transparent (the default) means
        the normal grey scheme.  Used for the harmony blue - see
        Harmonizer::harmonyBlue, which is where that colour is defined once for
        all four views that carry it. */
    void setTintColour(juce::Colour c) { tint = c; repaint(); }

    //==========================================================================
    // A DRIFTING STARFIELD INSIDE THE PLATE, same component the header uses.
    //
    // Created only on demand - one 60 Hz timer and 160 particles is not
    // something every button on the panel should be paying for, and only the
    // HARMONY plate asks.
    //
    // WHY THE TEXT MOVES TO paintOverChildren. Children paint AFTER their
    // parent, so a starfield child would draw straight over a caption drawn in
    // paintButton. Painting the field first, the stars over it, and the word
    // over both is the only order that puts the text in front - which is what
    // was asked for.
    //==========================================================================
    void setStarfield(bool on, float alphaScale = 0.28f)
    {
        if (! on)
        {
            starfield.reset();
            repaint();
            return;
        }

        if (starfield == nullptr)
        {
            starfield = std::make_unique<SpaceAnimationComponent>();
            addAndMakeVisible (*starfield);
            starfield->toBack();                  // under the caption, over the fill
            starfield->setBounds (getLocalBounds());
        }

        // Stars only. An orb's glow is 3.5x its core radius, which on a 111 px
        // plate is a coloured smear behind the word rather than a distant star.
        starfield->setOrbsVisible (false);
        starfield->setStarAlphaScale (alphaScale);
        repaint();
    }

    //==========================================================================
    // CAPTION LENGTH.
    //
    // These buttons carry INSTRUMENT names, and instrument names are not short:
    // "Steel String Guitar", "Syn Strings 1", "Orchestra Hit". drawFittedText
    // shrinks to fit, but only so far - past that it runs into the left and
    // right edges, which is exactly what was happening on the solo row.
    //
    // Ten characters INCLUDING the "..", so the cap is a real width limit
    // rather than a suggestion: eight characters plus the marker can never be
    // wider than eleven could be. Applied at paint time rather than in the
    // setter so the button keeps the FULL name - getButtonText() is what the
    // mirror compares against to decide whether anything changed, and comparing
    // against an already-shortened copy would make two different instruments
    // that share their first eight letters look like no change at all.
    //==========================================================================
    static constexpr int kMaxCaptionChars = 10;

    static juce::String elideCaption (const juce::String& text)
    {
        if (text.length() <= kMaxCaptionChars) return text;
        return text.substring (0, kMaxCaptionChars - 2).trimEnd() + "..";
    }

    /** A small tag in the TOP-LEFT corner, drawn over everything else.

        It exists because the solo buttons now show the INSTRUMENT name, which
        is the useful thing but also the thing that changes - so the button lost
        the one label that never moves. Reading "Kanun" tells you what is
        loaded and nothing about WHICH of the eight you are looking at.

        Deliberately a corner tag rather than a second centred line: the name is
        the button's content and should keep the middle. A tag reads as a label
        ON the button, the way a channel number is printed on a mixer strip. */
    void setCornerTag(const juce::String& s) { cornerTag = s; repaint(); }
    void setLedColourOn(juce::Colour c)     { ledOn = c;    repaint(); }
    void setAlternateText(const juce::String& onText) { altText = onText; repaint(); }

    /** Currently-playing pip — used by MainTab to show which variation
        the StyleSequencer is actually playing right now (distinct from
        the user's most-recent click which sets the toggle state). */
    void setPlaying(bool p) { if (p == isPlaying) return; isPlaying = p; repaint(); }
    bool getPlaying() const noexcept { return isPlaying; }

    /** When set, ALL visual highlight state (background, border, LED bar,
        altText) follows `isPlaying` rather than the toggle/click state.
        This is what variation buttons want: clicking a button queues the
        switch but the button itself only lights up once the sequencer has
        actually moved to that section.  Default false preserves the
        toggle-driven behaviour used by Play/Stop, Sync, Solo, etc. */
    void setLedFollowsPlayingOnly(bool b) { if (b == ledFollowsPlayingOnly) return; ledFollowsPlayingOnly = b; repaint(); }

    /** THE PLATE'S CAPTION, drawn after the starfield child.  See setStarfield
        for why it cannot live in paintButton. Only the plate uses this; every
        other mode draws its text in paintButton as before. */
    void paintOverChildren(juce::Graphics& g) override
    {
        if (buttonMode != Mode::Plate) return;

        auto bounds = getLocalBounds().toFloat();
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::jmin(bounds.getHeight() * 0.34f, 14.0f),
                             juce::Font::bold));
        g.drawFittedText(elideCaption(getButtonText()),
                         bounds.toNearestInt().reduced(3),
                         juce::Justification::centred, 1);

        // THE CORNER TAG, IN WHITE, and here rather than in paintButton for the
        // same reason the caption is: the starfield is a child and would paint
        // straight over anything written earlier.
        //
        // White rather than the dimmed grey the other modes use. Grey is right
        // when the tag sits behind a lit caption on a dark button; on the blue
        // field it reads as disabled, which is the wrong thing to say about the
        // one control here that is deliberately not pressable.
        if (cornerTag.isNotEmpty())
        {
            const float tagH = juce::jmax(7.0f, bounds.getHeight() * 0.20f);
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.setFont(juce::Font(tagH * 0.95f, juce::Font::bold));
            g.drawText(cornerTag,
                       bounds.toNearestInt().reduced(4, 2),
                       juce::Justification::topLeft, false);
        }
    }

    void resized() override
    {
        if (starfield != nullptr)
            starfield->setBounds(getLocalBounds());
    }

    void paintButton(juce::Graphics& g, bool isHighlighted, bool isButtonDown) override
    {
        auto bounds = getLocalBounds().toFloat();
        const float ledH = juce::jmax(5.0f, bounds.getHeight() * 0.10f);

        //----------------------------------------------------------------------
        // PLATE: a field with a word on it, and none of the button furniture.
        //
        // Everything below this - the border, the LED bar, the corner tag, the
        // hover and press shading - exists to say "this is pressable and here
        // is its state". A plate is neither, so drawing them was the button
        // showing through the thing that is supposed to have replaced it.
        //
        // Returns early rather than guarding each piece: one exit is easier to
        // keep true than six conditions, and there is nothing below that a
        // plate wants.
        //----------------------------------------------------------------------
        if (buttonMode == Mode::Plate)
        {
            if (! tint.isTransparent())
            {
                g.setColour(tint);
                g.fillRoundedRectangle(bounds.reduced(0.5f), 4.0f);
            }

            // The caption is drawn in paintOverChildren, NOT here: the
            // starfield is a child and children paint after their parent, so a
            // word written here would end up behind the stars.
            return;
        }

        const bool toggleOn    = (buttonMode == Mode::Push) ? isButtonDown : getToggleState();

        // UNAVAILABLE = the style has no such section.  Drawn dim and, crucially,
        // its LED can never light: the button stays on screen so the panel keeps
        // its shape, but it reads as absent rather than as merely unlit.
        const bool avail = isEnabled();

        // ── LED ONLY, FOR VARIATION BUTTONS ─────────────────────────────────
        //
        // The background used to follow the CLICK while the LED followed what
        // was actually playing.  Two indicators for one question: after a
        // switch the old section kept a bright panel while the new one had the
        // lit LED, so the brightest thing on screen was the variation that had
        // just STOPPED.  A player reads brightness first and the small red bar
        // second, so the panel was actively telling them the wrong section.
        //
        // Now ledFollowsPlayingOnly means exactly that - the LED is the whole
        // indication and the background never highlights.  Hover and press
        // feedback below are untouched; those answer "am I about to click
        // this", not "what is playing".
        const bool highlightOn = ledFollowsPlayingOnly ? false : toggleOn;
        const bool ledOnState  = avail && (ledFollowsPlayingOnly ? isPlaying : toggleOn);

        // altText has to follow whatever this button uses as its lit state, or
        // a variation button would never show it now that highlightOn is false.
        const bool textLit     = ledFollowsPlayingOnly ? ledOnState : highlightOn;

        // Background
        const bool tinted = ! tint.isTransparent();

        if (tinted)
            g.setColour(tint.withMultipliedBrightness(0.42f));
        else if (! avail)
            g.setColour(juce::Colour(0xFF151515));      // sunk below the panel
        else if (highlightOn)
            g.setColour(juce::Colour(0xFF3A3A3A));
        else if (isButtonDown)
            g.setColour(juce::Colour(0xFF2E2E2E));
        else if (isHighlighted)
            g.setColour(juce::Colour(0xFF2A2A2A));
        else
            g.setColour(juce::Colour(0xFF1E1E1E));

        g.fillRoundedRectangle(bounds.reduced(0.5f), 4.0f);

        // Border
        g.setColour(tinted       ? tint
                   : ! avail     ? juce::Colour(0xFF2A2A2A)
                   : highlightOn ? juce::Colour(0xFF666666)
                                 : juce::Colour(0xFF444444));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);

        // LED bar
        auto ledArea = juce::Rectangle<float>(
            bounds.getX() + 3.0f, bounds.getY() + 2.5f,
            bounds.getWidth() - 6.0f, ledH - 1.5f);

        // Two dim levels: an available-but-silent LED still reads as a lamp
        // that could light, an unavailable one has to read as no lamp at all.
        const juce::Colour ledDim = avail ? juce::Colour(Betel::Pal::kLedDimAvail)
                                          : juce::Colour(Betel::Pal::kLedDimOff);
        const juce::Colour ledLit = ledOn;
        g.setColour(ledOnState ? ledLit : ledDim);
        g.fillRoundedRectangle(ledArea, 1.5f);

        if (ledOnState)
        {
            g.setColour(juce::Colours::white.withAlpha(0.45f));
            g.fillRoundedRectangle(ledArea.reduced(0.5f, 0.5f).withHeight(ledArea.getHeight() * 0.45f), 1.0f);
        }

        // Text
        // ONE place, so nothing can be added later that misses it.
        juce::String displayText = elideCaption (
            (textLit && altText.isNotEmpty()) ? altText : getButtonText());
        g.setColour(juce::Colours::white.withAlpha(avail ? 0.92f : 0.28f));

        if (subLabel.isNotEmpty())
        {
            auto top    = bounds.withY(bounds.getY() + ledH + 2.0f)
                                .withHeight(bounds.getHeight() * 0.40f);
            auto bottom = juce::Rectangle<float>(bounds.getX(),
                                                  top.getBottom(),
                                                  bounds.getWidth(),
                                                  bounds.getBottom() - top.getBottom() - 2.0f);
            g.setFont(juce::Font(juce::jmin(top.getHeight() * 0.65f, 13.0f), juce::Font::bold));
            g.drawFittedText(displayText, top.toNearestInt().reduced(2), juce::Justification::centred, 1);
            g.setFont(juce::Font(juce::jmin(bottom.getHeight() * 0.55f, 11.0f)));
            g.setColour(juce::Colours::white.withAlpha(avail ? 0.65f : 0.22f));
            g.drawFittedText(subLabel, bottom.toNearestInt().reduced(2), juce::Justification::centred, 2);
        }
        else
        {
            // A corner tag takes its band off the TOP of the text area rather
            // than being drawn over it. Centring the caption in the full height
            // and then painting a tag into the same space is how two labels end
            // up touching on a short button - and these buttons get shorter
            // every time the panel is resized down.
            const float tagBand = cornerTag.isNotEmpty()
                                    ? juce::jlimit (7.0f, 11.0f, bounds.getHeight() * 0.22f) + 1.0f
                                    : 0.0f;

            auto textBounds = bounds.withY(bounds.getY() + ledH + 2.0f + tagBand)
                                    .withHeight(bounds.getHeight() - ledH - 4.0f - tagBand);
            g.setFont(juce::Font(juce::jmin(textBounds.getHeight() * 0.45f, 14.0f), juce::Font::bold));
            g.drawFittedText(displayText, textBounds.toNearestInt().reduced(2), juce::Justification::centred, 2);
        }

        // ── CORNER TAG ──────────────────────────────────────────────────────
        //
        // LAST, so nothing can draw over it, and tucked under the LED bar so it
        // never fights the caption for the middle of the button.
        //
        // Dimmer than the instrument name on purpose. It is there to be found
        // when looked for, not to compete with the name for attention - a tag
        // as bright as the content would make every button read as two labels
        // of equal weight, which is worse than the single label it replaced.
        if (cornerTag.isNotEmpty())
        {
            const float tagH = juce::jlimit (7.0f, 11.0f, bounds.getHeight() * 0.22f);
            auto tagArea = juce::Rectangle<float> (bounds.getX() + 3.0f,
                                                   bounds.getY() + ledH + 1.0f,
                                                   bounds.getWidth() * 0.62f,
                                                   tagH);

            g.setFont (juce::Font (tagH * 0.95f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (avail ? 0.45f : 0.18f));
            g.drawFittedText (cornerTag, tagArea.toNearestInt(),
                              juce::Justification::centredLeft, 1);
        }
    }

private:
    Mode buttonMode = Mode::Toggle;
    // POOL BLUE, not red. JumpsTab reuses this same class for its selector
    // grid, so both tabs' lamps follow this one member - and both follow kBase
    // through it.
    juce::Colour ledOn { Betel::Pal::kLedOn };
    juce::String subLabel;
    juce::Colour tint { juce::Colours::transparentBlack };
    std::unique_ptr<SpaceAnimationComponent> starfield;
    juce::String cornerTag;
    juce::String altText;
    bool isPlaying = false;
    bool ledFollowsPlayingOnly = false;
};


//======================================================================================
// PlainButton — LedButton's chrome without the lamp.
//
// The record and song buttons are not transport state, they are actions, and a
// red LED bar on them would read as "this section is playing" alongside the six
// buttons beside them that mean exactly that. State is carried by the FILL
// colour instead, which is what a record button does everywhere.
//======================================================================================
class PlainButton : public juce::Button
{
public:
    PlainButton() : juce::Button ({}) {}

    /** Background when lit. Empty (default) leaves the normal dark fill. */
    void setLitColour (juce::Colour c)   { litCol = c; repaint(); }
    void setLit (bool b)                 { if (b == lit) return; lit = b; repaint(); }
    bool isLit() const noexcept          { return lit; }

    void paintButton (juce::Graphics& g, bool isHighlighted, bool isButtonDown) override
    {
        auto bounds = getLocalBounds().toFloat();
        const bool avail = isEnabled();

        juce::Colour fill = lit             ? litCol
                          : ! avail         ? juce::Colour (0xFF151515)
                          : isButtonDown    ? juce::Colour (0xFF2E2E2E)
                          : isHighlighted   ? juce::Colour (0xFF2A2A2A)
                                            : juce::Colour (0xFF1E1E1E);

        g.setColour (fill);
        g.fillRoundedRectangle (bounds.reduced (0.5f), 4.0f);

        g.setColour (! avail ? juce::Colour (0xFF2A2A2A)
                   : lit     ? fill.brighter (0.35f)
                             : juce::Colour (0xFF444444));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);

        // White on a lit fill, the usual dim white otherwise - a dark red panel
        // needs the text at full strength or it disappears into it.
        g.setColour (lit ? juce::Colours::white
                         : juce::Colours::white.withAlpha (avail ? 0.92f : 0.28f));
        g.setFont (juce::Font (juce::jmin (bounds.getHeight() * 0.42f, 12.0f),
                               juce::Font::bold));
        g.drawFittedText (getButtonText(), getLocalBounds().reduced (3, 1),
                          juce::Justification::centred, 1);
    }

private:
    juce::Colour litCol { 0xFF8B0000 };   // dark red
    bool lit = false;
};


// =====================================================================================
//  MainTab — Canvas: 918 x 435 (design coords)
//
//  This tab is the arranger's panel.  It owns the 16 variation buttons
//  (3 intros + 4 mains + 4 fills + break + 3 endings, plus one spare),
//  the 8 solo selectors, the 8 style-element on/off buttons, and the
//  play-control row (sync-play, play/stop, on-press, funkey, crash, fingered,
//  restart).
//
//  Wiring to the engine is OUTSIDE this class: MainTab fires generic
//  callbacks and MainComponent translates them into StyleSequencer
//  commands.  This keeps MainTab UI-only and engine-agnostic.
//
//  Variation-button index layout (kVariNames in the .cpp):
//       0..3   INTRO 1-4     (only 1-3 map to IntroA/B/C; index 3 is a
//                             spare with no underlying section)
//       4..7   VAR 1-4       → Main A/B/C/D
//       8..11  FILL 1-4      → Fill AA/BB/CC/DD
//       12     BRAKE         → FillBA (the "Break" section)
//       13..15 END 1-3       → Ending A/B/C
// =====================================================================================
class MainTab : public juce::Component
{
public:
    MainTab();
    ~MainTab() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // ── Transport callbacks (wired by MainComponent) ──────────────────────────
    //
    // onVariationClicked fires AFTER setSelectedVariation() has updated the
    // LED row, so the host doesn't have to worry about visual state.
    std::function<void(int variIndex)> onVariationClicked;
    std::function<void(bool wantsPlay)> onPlayStopToggled;
    std::function<void(bool on)>        onSyncPlayToggled;
    std::function<void()>               onCrashClicked;
    std::function<void()>               onRestartClicked;

    /** Fires when a STYLE ELEMENTS ON/OFF button is clicked.  `on` is the
        new toggle state of that button (true = element ON / unmuted). */
    std::function<void(int slotIndex, bool on)> onStyleElementToggled;

    /** Fires whenever any SOLO ELEMENTS button changes state, passing the
        full 8-bit enable mask (bit N = slot N).  The host routes upper-
        keyboard input to all enabled slots; when mask is 0 it falls back
        to the legacy single-slot routing via activeSoloSlot. */
    std::function<void(juce::uint8 mask)> onSoloMaskChanged;

    /** Fires when ONPRESS (sync-stop) toggles. */
    std::function<void(bool on)> onSyncStopToggled;

    /** FUNKEY MODE toggled from the play-control row.  It sits here rather than
        on the left panel because it is a PERFORMANCE switch - something you hit
        mid-song beside ONPRESS and CRASH - not a settings toggle you set once
        and forget. */
    std::function<void(bool on)> onFunkeyToggled;

    /** Fires when FINGERED / 1 FINGER toggles.  `fingeredMode` = true means
        full-chord recognition; false means Yamaha single-finger mode. */
    std::function<void(bool fingeredMode)> onChordModeToggled;

    /** NO-OP, kept so the host's per-frame call site does not have to change.

        The status strip it used to write to is gone - it repeated the style
        name, tempo and time signature that the left panel already shows. */
    void setStyleInfo (const juce::String&, float, int, int) {}

    /** Drives the variation-button LEDs as ONE mutually-exclusive selector:
        exactly one of the 16 buttons is lit — the section that is active
        right now — and every other LED is off.  The host guarantees a valid
        index is always passed (never -1), so a button is never blank: while a
        section plays its own button is lit; when stopped the last-played main
        variation's button stays lit.  The LED moves only when the active
        section actually changes. */
    void setCurrentlyPlayingVariation (int activeBtn) noexcept
    {
        for (int i = 0; i < 16; ++i)
            variButtons[i].setPlaying (i == activeBtn);
    }

    // Called by MainComponent when Single/Multi selector changes
    void setSoloSingleMode(bool isSingle);

    // Set instrument name shown below channel label
    // Solo channels use MIDI ch 17-24 (indices 0-7)
    void setSoloInstrumentName(int index, const juce::String& name)
    {
        jassert(index >= 0 && index < 8);
        soloButtons[index].setSubLabel(name);
    }

    // Style channels use 8 roles: DRUMS / PERC / BASS / CHORD 1 / CHORD 2 /
    // PAD / LEAD 1 / LEAD 2 (matching SoundsTab::kStyleRoleNames).
    //
    // SAME TREATMENT AS SOLO, and it used to differ for no reason: this wrote a
    // subLabel, which draws a SECOND centred line and squeezes both. The solo
    // buttons had already settled the question - the instrument name is the
    // button's content and keeps the middle, the fixed role goes in the corner
    // tag where it stays put while the name under it changes.
    //
    // (It was also dead: nothing in the tree ever called it, so the style
    // buttons showed their role and never named the sound loaded on them.)
    void setStyleInstrumentName(int index, const juce::String& name)
    {
        jassert(index >= 0 && index < 8);
        styleButtons[index].setButtonText(name);
    }

    // ── Accessors for engine hookup ───────────────────────────────────────────
    //==========================================================================
    // REGISTER THIS TAB'S CONTROLS FOR MIDI ASSIGNMENT.
    //
    // The tab does it rather than MainComponent reaching in, for one reason: the
    // id belongs beside the widget. A mapping table kept somewhere else drifts
    // the first time a button is renamed or moved, and drifts SILENTLY - the
    // wrong control simply becomes assignable and nobody notices until a pad
    // fires the wrong thing.
    //==========================================================================
    void attachRemotes (Betel::RemoteAssignHub& hub)
    {
        using R = Betel::RemoteId;

        for (int i = 0; i < 16; ++i)
            hub.attach (variButtons[(size_t) i], (R) ((int) R::Intro1 + i));

        for (int i = 0; i < 8; ++i)
        {
            hub.attach (styleButtons[(size_t) i], (R) ((int) R::Element1 + i));
            hub.attach (soloButtons [(size_t) i], (R) ((int) R::Solo1    + i));
        }

        hub.attach (btnPlayStop, R::PlayStop);
        hub.attach (btnRestart,  R::Restart);
        hub.attach (btnSyncPlay, R::SyncPlay);
        hub.attach (btnOnPress,  R::OnPress);
        hub.attach (btnCrash,    R::Crash);
        hub.attach (btnFunkey,   R::FunkeyMode);
        hub.attach (btnFingered, R::Fingered);
    }

    //==========================================================================
    // RECORD AND SONG PLAYER HAVE LEFT THIS COMPONENT.
    //
    // They were the eighth play-control slot, split at its mid-Y. They now sit
    // in their own painted area on the LEFT PANEL, which is outside this tab's
    // canvas entirely - so they are MainComponent's children now, along with
    // RecordState, setRecordState/getRecordState and setSongActive.
    //
    // The play-control row went 8 slots -> 7 and every button in it got wider
    // as a result; see MainTab::resized.
    //
    // setSongMode below no longer disables the record button either. MainComponent
    // does that beside its own two buttons, through setSongModeLocksRecord.
    //==========================================================================

    //==========================================================================
    // SONG MODE: the band is the song's, the RIGHT HAND is still yours.
    //
    // The whole MainComponent used to be setEnabled(false) while the song
    // window was open, which was right about the band and wrong about the
    // player: the solo selectors choose which slots the keyboard reaches, and
    // over a backing track that is the one thing you most want to change
    // mid-song. A blanket disable on the parent cannot be undone by a child -
    // JUCE's isEnabled() walks up - so the disable has to be selective from the
    // start.
    //
    // DISABLED: everything that would move the band under the song - the style
    // row, the sixteen variations, and the transport.
    // LEFT LIVE: the eight solo selectors. Pitch bend, modulation and sustain
    // never needed anything here; they are handled processor-side and never
    // pass through this component at all.
    //==========================================================================
    void setSongMode (bool on)
    {
        for (auto& b : styleButtons) b.setEnabled (! on);
        for (auto& b : variButtons)  b.setEnabled (! on);

        btnPlayStop.setEnabled (! on);
        btnSyncPlay.setEnabled (! on);
        btnOnPress .setEnabled (! on);
        btnCrash   .setEnabled (! on);
        btnFingered.setEnabled (! on);
        btnRestart .setEnabled (! on);
        // btnRecord is MainComponent's now - it disables it on the same signal.

        // Solo row deliberately untouched - see above.
    }

    LedButton& getSoloButton(int i)  { jassert(i >= 0 && i < 8);  return soloButtons[i]; }
    LedButton& getStyleButton(int i) { jassert(i >= 0 && i < 8);  return styleButtons[i]; }
    LedButton& getVariButton(int i)  { jassert(i >= 0 && i < 16); return variButtons[i]; }
    LedButton& getBtnSyncPlay()      { return btnSyncPlay; }
    LedButton& getBtnPlayStop()      { return btnPlayStop; }
    LedButton& getBtnOnPress()       { return btnOnPress;  }
    LedButton& getBtnCrash()         { return btnCrash;    }
    LedButton& getBtnFingered()      { return btnFingered; }
    LedButton& getBtnRestart()       { return btnRestart;  }

    int  getSelectedVariation() const { return selectedVariation; }
    void setSelectedVariation(int i, bool notify = false);

    /** Which of the 16 variation buttons the loaded style can actually play.

        A style is not obliged to carry all fifteen sections - two intros
        instead of three is common, and plenty have no break or only one
        ending.  Those buttons used to look identical to the working ones and
        simply did nothing when pressed, which reads as a broken plugin rather
        than as a style that stops at INTRO 2.

        setEnabled does double duty: it blocks the click AND is what
        LedButton::paintButton reads to draw the dimmed state, so availability
        has one owner instead of a flag that could disagree with the button. */
    void setVariationAvailable (int idx, bool available)
    {
        if (idx < 0 || idx >= 16) return;
        if (variButtons[(size_t) idx].isEnabled() == available) return;
        variButtons[(size_t) idx].setEnabled (available);
        variButtons[(size_t) idx].repaint();
    }

    /** No style loaded: everything is playable again, so the panel does not sit
        greyed out between loads. */
    void setAllVariationsAvailable()
    {
        for (int i = 0; i < 16; ++i) setVariationAvailable (i, true);
    }

    /** Force-set the PLAY/STOP visual state without firing the callback.
        Used by the host when the sequencer transport changes from a non-UI
        source (e.g. external MIDI start). */
    void setPlayStopVisual (bool playing) noexcept
    {
        btnPlayStop.setToggleState (playing, juce::dontSendNotification);
        btnPlayStop.setButtonText  (playing ? "STOP" : "PLAY");
    }

    /** Relight FUNKEY without firing the callback.  The Settings page carries
        the same switch, so whichever surface is used the other has to follow -
        and it must not bounce back through onFunkeyToggled and toggle it again. */
    void setFunkeyVisual (bool on) noexcept
    { btnFunkey.setToggleState (on, juce::dontSendNotification); }

private:
    // ── Section labels ────────────────────────────────────────────────────────
    juce::Label lblSolo, lblStyle, lblVariations, lblPlayControl;

    // ── Solo elements (8) — MIDI ch 17-24 ────────────────────────────────────
    std::array<LedButton, 8>  soloButtons;
    bool soloSingleMode = true;

    // ── Style elements (8) — the 8 fixed Yamaha-arranger roles ───────────────
    // DRUMS / PERC / BASS / CHORD 1 / CHORD 2 / PAD / LEAD 1 / LEAD 2
    std::array<LedButton, 8> styleButtons;

    // ── Variations (16 selector buttons, always one active) ───────────────────
    std::array<LedButton, 16> variButtons;

    int selectedVariation = 4;    // default: VAR 1 (index 4)

    // ── Play controls ─────────────────────────────────────────────────────────
    LedButton btnSyncPlay { "SYNC\nPLAY",  LedButton::Mode::Toggle };
    LedButton btnPlayStop { "PLAY",        LedButton::Mode::Toggle };
    LedButton btnOnPress  { "ONPRESS",     LedButton::Mode::Toggle };
    LedButton btnFunkey   { "FUNKEY",      LedButton::Mode::Toggle };
    LedButton btnCrash    { "CRASH",       LedButton::Mode::Push   };
    LedButton btnFingered { "1 FINGER",    LedButton::Mode::Toggle };
    LedButton btnRestart  { "RESTART",     LedButton::Mode::Push   };

    // ── Layout helpers ────────────────────────────────────────────────────────
    void layoutRow(juce::Component** items, int count, int x, int y, int w, int h, int gap);
    static void initSectionLabel(juce::Label& lbl, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainTab)
};
