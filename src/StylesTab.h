#pragma once
#include "BalladaPalette.h"   // Betel::Pal - the pool-blue accent scheme
#include <juce_gui_basics/juce_gui_basics.h>
#include "GlobalMacros.h"   // Betel::displayNameFor

#include <cmath>

#include "StyleFavorites.h"   // the star on every cell

//==============================================================================
//  StylesTab — the Grex Ballada style browser.
//
//  Layout (full width, stacked, everything inside the tab canvas):
//     • Search row  : selected-style pill + count | search box | SEARCH | CLEAR
//     • Page row    : one button per page of the library
//     • Style grid  : 6 x 5 = 30 cells, a clean matrix with no tail.
//
//  ── WHAT THIS IS NOT ANY MORE, AND WHY ──────────────────────────────────────
//
//  Grex browses by GENRE: sixteen selectors across the top, each opening a
//  folder of styles, paged 32 at a time with - / + buttons.
//
//  Ballada ships ONE genre.  Every style is a Ballad, so a genre row would be
//  one lit button and fifteen dead ones, and the - / + pager would be the only
//  way to reach a style that a direct page button reaches in one press.
//
//  So the genre row BECAME the page row.  Same band of buttons, same place,
//  doing the job that is actually left: one button per page, every style in the
//  library no more than one press away.  There is no genre concept in this class
//  any more - the host pushes one flat list through setStyles().
//
//  ── PAGE COUNT IS DATA-DRIVEN, THE BUTTON ARRAY IS THE ONLY LIMIT ───────────
//
//  90 / 30 = 3 exactly, which is where "3 pages" comes from - but it is
//  COMPUTED, never assumed.  Hard-coding 3 would mean the 91st style existed in
//  the blob, counted in the total, and could not be reached by any gesture: a
//  silent loss that gets blamed on the blob builder for a week.  kMaxPages only
//  sizes the button array, and passing it is REPORTED.
//
//  ── THE SELECTION IS A REF, NOT AN INDEX ────────────────────────────────────
//
//  A cell lights iff its own style ref matches the loaded one, so exactly one
//  button in the whole library can be lit and it stays lit through page turns
//  and searches.  Browsing genuinely only browses.
//
//  ── STYLE CHANGES ARE FORBIDDEN WHILE PLAYING ───────────────────────────────
//
//  onIsPlaying lets the host veto a selection.  Swapping the style under a
//  running arrangement means re-voicing every slot and recomposing every kit
//  mid-bar, so the transport has to be stopped first; the tab says so in the
//  pill rather than silently doing nothing.
//==============================================================================
class StylesTab : public juce::Component,
                  private juce::Timer
{
public:
    // ── THE PAGE SHAPE ───────────────────────────────────────────────────────
    // 6 x 5 = 30, a plain matrix.
    //
    // THE TAIL PAIR IS GONE.  It existed only because 26 x 6 was 156 and 24 x 6
    // was not - two odd cells centred under the matrix, bought to avoid a
    // seventh page holding twelve styles.  The library is now 90 pure ballads,
    // 90 / 30 = 3 exactly, and the tail has nothing left to solve.  Deleting it
    // removes a special case from the layout, the click handler's index maths
    // and the grid refresh all at once.
    //
    // THE CELLS DO NOT CHANGE SIZE.  The old page drew 4 rows plus a tail row,
    // so five rows of cells occupied the grid area either way; the fifth row is
    // simply full now instead of holding two centred cells.
    static constexpr int kPageCols  = 6;
    static constexpr int kPageRows  = 5;
    static constexpr int kPageSize  = kPageCols * kPageRows;                // 30

    // Sizes the page-button array only.  The number of buttons SHOWN comes from
    // the style count; this is the ceiling past which styles become unreachable.
    //
    // 18 PAGES = 540 STYLES AT THE NEW PAGE SIZE.  The library is 90, so three
    // buttons show and fifteen stay hidden.
    //
    // DELIBERATELY NOT LOWERED TO 3.  This is the ceiling past which a style
    // becomes unreachable, not the number of pages drawn - that is computed from
    // the style count in getNumPages().  Trimming it to fit today's library is
    // precisely the mistake this constant has already made once: it was set to
    // 12 when the library was 156 and looked like plenty.  Headroom here costs
    // fifteen hidden button objects.
    static constexpr int kMaxPages  = 18;

    // Fired when the user picks a style cell — reports its style ref (an id in
    // the blob library, or a legacy absolute path).
    std::function<void(const juce::String& styleRef)> onStyleSelected;

    // Host predicate: is the arranger currently running?  A style may only be
    // changed from STOP, so a true answer refuses the selection.  Absent = never
    // playing, i.e. no restriction.
    std::function<bool()> onIsPlaying;

    // A star was toggled.  The tab has already written the flag; this is the
    // host's chance to react (nothing needs to today).
    std::function<void(const juce::String& styleRef, bool isFavorite)> onFavoriteToggled;

    // Host predicate for the STARTUP auto-arm: "is a style still missing?".
    // Lets the host veto the arm when something else (default.bset, a restored
    // session) already loaded one.  Absent = always arm.
    std::function<bool()> onNeedsStyle;

    // ── SEARCH IS A WINDOW NOW, AND THE TAB ONLY OPENS IT ────────────────────
    //
    // The inline text box that used to sit here is gone, and not for layout
    // reasons: a plugin editor does not own the keyboard, the DAW does, and
    // typing into that box drove the host's transport instead of entering text.
    // See StyleSearchWindow.h - the fix is a real OS window, which is the only
    // thing Windows will hand keyboard focus to directly.
    //
    // So this tab keeps exactly one search control, a button, and the results
    // never come back here: they are shown IN the window, and clicking one calls
    // selectStyleByRef below.  That deleted the whole search-overlay mode this
    // class used to carry - inSearchMode, the parallel name/path arrays and the
    // activeNames/activePaths indirection on every read.
    std::function<void()> onSearchWindowRequested;

    //==========================================================================
    // AUTO-ARM — guarantee a style is loaded and ready to play.
    //
    // STARTUP ONLY.  A style is armed when the plugin comes up with none — and
    // nowhere else: not on a page turn, not on any browsing action.  Changing
    // the selected style is an explicit act (a style button, or loading a set).
    //
    // The arm is DELAYED rather than immediate because the style list arrives
    // asynchronously: at startup the host is still opening the blob, so an
    // immediate selectFirstStyle() finds an empty list and silently no-ops —
    // which is why the transport could come up with nothing to play.
    //
    // Any deliberate user action during the wait CANCELS the arm, so it can
    // never fight the user or double-load a style.
    //==========================================================================
    static constexpr int kAutoArmDelayMs = 1000;

    /** Startup: after the delay, select the first style — unless onNeedsStyle
        says the host already has one. */
    void scheduleAutoArmFirstStyle (int delayMs = kAutoArmDelayMs)
    {
        startTimer (delayMs);
    }

    void cancelAutoArm() { stopTimer(); }

    int          getSelectedStyleIndex() const { return selectedStyleIndex; }
    juce::String getSelectedStyleName()  const { return selectedStyleName; }
    juce::String getSelectedStylePath()  const { return selectedStylePath; }

    /** Which page is on screen.  Persisted in UiState so reopening the editor
        lands where the player left it — the successor to the old stylesGenre. */
    int getSelectedPage() const { return currentPage; }

    /** Host -> tab: the style that is actually loaded.  The ONE thing that
        decides which cell is lit, anywhere in the library.

        `ref` is a STYLE ID (`ballad/80s-pop-ballad`) or a legacy file path.

        `displayName` MUST be supplied for an id, and here is why it broke in
        Grex: this used to derive the name with
        `displayNameFor (juce::File (ref))`, which for an id yields the text
        after the last slash cut at the first dot — "80s-pop-ballad".  The
        grid's cells are labelled from the blob's TOC and read "80s Pop Ballad",
        so the two never matched and no cell ever lit.  A click selected
        something the grid could not show as selected, which is exactly what a
        click-twice-to-work bug feels like.

        Empty displayName keeps the old File-derived behaviour for a legacy
        path, which is still what an old set hands over. */
    void setSelectedStylePath (const juce::String& ref,
                               const juce::String& displayName = {})
    {
        selectedStylePath = ref;

        if (displayName.isNotEmpty())
            selectedStyleName = displayName;
        else if (ref.isNotEmpty())
            selectedStyleName = Betel::displayNameFor (juce::File (ref));

        refreshGrid();
    }

    /** Restore a previous selection WITHOUT firing onStyleSelected.
        Used by the editor-reopen path: the processor kept the style loaded, so
        re-firing the callback would pointlessly reload it — the tab only needs
        to LOOK right again.  Matching is by NAME, because an index can shift
        between sessions if the library changed. */
    void restoreSelection (const juce::String& styleName)
    {
        if (styleName.isEmpty()) return;

        const int idx = styleNames.indexOf (styleName);
        if (idx < 0) return;                // style no longer present — leave as is

        // ── CANCEL THE ARM ONLY IF A STYLE IS ACTUALLY LOADED ───────────────
        //
        // THIS WAS A CANCEL-THEN-FAIL HOLE.  restoreSelection deliberately does
        // NOT load anything - it only makes the tab LOOK right again, because
        // the reopen path assumes the processor kept its style.  When that
        // assumption is false (a project whose snapshot named a style that no
        // longer resolves, or a factory set whose StyleLink was orphaned by the
        // move to blobs) this cancelled the one remaining backstop and left the
        // grid showing a lit cell for a style that was never loaded.
        //
        // Everything downstream then looked healthy while hasStyle() stayed
        // false - and PLAY does nothing at all in that state.
        if (onNeedsStyle == nullptr || ! onNeedsStyle())
            cancelAutoArm();

        selectedStyleIndex = idx;
        selectedStyleName  = styleName;
        selectedStylePath  = (idx < stylePaths.size()) ? stylePaths[idx] : juce::String();
        currentPage        = idx / kPageSize;      // page the selection into view
        refreshPageButtons();
        refreshGrid();
    }

    /** Select a style BY REF and turn the grid to its page, exactly as if the
        player had found the cell and clicked it.

        This is what the search window calls when a result is chosen.  It goes
        through the same onGridButtonClicked path as a real click rather than
        setting the selection directly, so the stop-only refusal, the auto-arm
        cancel and the onStyleSelected callback all fire once and in one order.
        A second path that "just selects" is how two ways of choosing a style
        drift into behaving differently. */
    bool selectStyleByRef (const juce::String& ref)
    {
        if (ref.isEmpty()) return false;

        const int idx = stylePaths.indexOf (ref);
        if (idx < 0) return false;

        currentPage = idx / kPageSize;
        refreshPageButtons();
        refreshGrid();                       // the cell must exist before it is clicked
        onGridButtonClicked (idx % kPageSize);
        return true;
    }

    //==========================================================================
    /** Host → tab: THE WHOLE LIBRARY, one flat list, names + parallel refs.

        Replaces Grex's setGenres() + setGenreStyles() pair.  There is one
        category here, so a per-genre push was a loop of one that still forced
        every consumer to carry a genre index.

        NOTHING is auto-selected.  Pushing styles used to light cell 0, which is
        how the grid ended up showing a highlighted style the host had never
        loaded.  The lit cell is whichever matches selectedStylePath, and that
        only changes when the user picks a style or the host restores one. */
    void setStyles (const juce::StringArray& names, const juce::StringArray& paths)
    {
        styleNames = names;
        stylePaths = paths;

        // OVERFLOW IS REPORTED, NOT SWALLOWED.  Past kMaxPages there is no
        // button to reach a style with, and a style that exists, counts toward
        // the total and cannot be opened is a fault nobody would look for here.
        if (styleNames.size() > kMaxPages * kPageSize)
            showNotice ("LIBRARY EXCEEDS " + juce::String (kMaxPages * kPageSize)
                        + " STYLES - RAISE kMaxPages");

        refreshPageButtons();
        refreshGrid();
    }

    void setSelectedStyleName (const juce::String& name)
    {
        selectedStyleName = name;
        repaint();
    }

    /** Select the first style and fire onStyleSelected, so the host loads a
        style immediately.  No-op if the library is empty.

        RETURNS FALSE rather than no-opping in silence: "the library is empty"
        and "I loaded one" used to be the same answer — void — so a caller
        relying on this as a last-resort guarantee could not tell the guarantee
        had not been met, and the instrument came up with nothing to play and
        nothing to say about it. */
    bool selectFirstStyle()
    {
        if (stylePaths.isEmpty()) return false;

        currentPage = 0;
        refreshPageButtons();
        onGridButtonClicked (0);      // selects style 0 AND fires onStyleSelected
        return true;
    }

    //==========================================================================
    StylesTab()
    {
        setOpaque (false);

        for (int i = 0; i < kMaxPages; ++i)
        {
            pageButtons[i].setButtonText (juce::String (i + 1));
            pageButtons[i].setClickingTogglesState (false);
            // Turning a page only SHOWS styles.  It deliberately does not arm
            // anything: the selected style changes on an explicit style-button
            // press, on the startup arm, or when a set is loaded — never as a
            // side effect of looking around.
            pageButtons[i].onClick = [this, i] { selectPage (i); };
            addChildComponent (pageButtons[i]);
        }

        for (int i = 0; i < kPageSize; ++i)
        {
            gridButtons[i].setClickingTogglesState (false);
            gridButtons[i].onClick      = [this, i] { onGridButtonClicked (i); };
            gridButtons[i].star.onClick = [this, i] { onStarClicked (i); };
            addAndMakeVisible (gridButtons[i]);
        }

        // ── The one search control left: a button that opens the window ──────
        btnSearch.setButtonText ("SEARCH");
        btnSearch.onClick = [this] { if (onSearchWindowRequested) onSearchWindowRequested(); };
        addAndMakeVisible (btnSearch);

        refreshPageButtons();
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xFF1A1A1A));
        g.fillRoundedRectangle (headerPanelBounds.toFloat(), 5.0f);

        g.setColour (juce::Colour (0xFF181818));
        g.fillRoundedRectangle (gridPanelBounds.toFloat(), 5.0f);

        // ── Selected-style pill ──────────────────────────────────────────────
        //
        // KEPT even though the header row it used to share with the pager and
        // STYLE DATA is gone, because it is not decoration: showNotice() draws
        // here, and that is the only way the stop-only refusal and the host's
        // "no styles found" ever reach the player.  Dropping it with the rest of
        // that row would have made two failure paths completely silent.
        auto pill = pillBounds.toFloat();
        g.setColour (juce::Colour (0xFF2A2A2A));
        g.fillRoundedRectangle (pill, 6.0f);
        g.setColour (juce::Colour (0xFF555555));
        g.drawRoundedRectangle (pill, 6.0f, 1.0f);

        // A refusal outranks the style name for as long as it is showing, and
        // is drawn in red so it cannot be mistaken for the selection.
        g.setColour (notice.isNotEmpty() ? juce::Colour (0xFFE53935) : juce::Colours::white);
        g.setFont (juce::Font (juce::jmin (pill.getHeight() * 0.50f, 13.0f), juce::Font::bold));

        juce::String pillText = notice.isNotEmpty() ? notice
                                                    : Betel::prettyName (selectedStyleName);
        if (pillText.isEmpty())
            pillText = "No Style Selected";

        // The count rides on the pill's right edge rather than owning a label of
        // its own — it is the same fact about the same list, and a second
        // control for it was one more thing to lay out and keep in sync.
        auto textArea = pillBounds.reduced (8, 2);
        const int total = styleNames.size();
        const juce::String countText = juce::String (total) + (total == 1 ? " style" : " styles");

        g.drawFittedText (pillText, textArea.withTrimmedRight (76),
                          juce::Justification::centredLeft, 1);

        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (juce::Font (juce::jmin (pill.getHeight() * 0.42f, 11.0f), juce::Font::bold));
        g.drawFittedText (countText, textArea, juce::Justification::centredRight, 1);
    }

    void resized() override
    {
        const int W = getWidth(), H = getHeight();
        const int pad = 6, gap = 4;

        // ── Top row: the selected-style pill, and SEARCH on the right ────────
        //
        // The pill now takes the whole row bar the button. It used to share the
        // width with a text box; that box moved into its own window, and giving
        // the freed space to the pill is what lets a long style name and a
        // refusal message both show without eliding.
        const int searchH = juce::jmax (26, (int) (H * 0.068f));
        const int btnW    = juce::jlimit (70, 110, W / 9);

        btnSearch.setBounds (W - pad - btnW, pad, btnW, searchH);
        pillBounds = { pad, pad, juce::jmax (160, W - 2 * pad - btnW - gap), searchH };

        // ── Page row(s) ──────────────────────────────────────────────────────
        //
        // THE HEADER GROWS WITH THE PAGE COUNT, AND THAT IS A FIX, NOT A FLOURISH.
        //
        // This used to size the header for exactly ONE row of page buttons while
        // placing button 7 onwards on a second row below it - so the moment the
        // library passed 156 styles (6 x 26), the seventh page button was drawn
        // on top of the first row of style cells. Six pages was the library size
        // on the day it was written, which is how a layout ends up with a cliff
        // one style past where anyone tested it.
        //
        // rowsNeeded comes from the CURRENT page count, so the band is one row
        // at 156 styles - identical to before - two rows up to 312, three to 468.
        const int pageY     = pad + searchH + gap;
        const int pageH     = juce::jmax (26, (int) (H * 0.078f));
        const int rowsNeeded = juce::jmax (1, (getNumPages() + kPageCols - 1) / kPageCols);

        headerPanelBounds = { 0, 0, W,
                              pageY + rowsNeeded * pageH + (rowsNeeded - 1) * gap + pad / 2 };

        // ── THE PAGE ROW FILLS THE WIDTH IT STARTS IN ────────────────────────
        //
        // The width used to be a sixth of the band no matter how many pages
        // existed, because the row inherited the six-wide genre selector it
        // replaced.  At 156 styles that was invisible - there were exactly six
        // pages.  At 90 there are three, so three buttons sat in the left half
        // and the right half was empty, which reads as a row that failed to
        // load rather than a row that is complete.
        //
        // Divide by the number of buttons ACTUALLY ON THE ROW instead, so the
        // row runs from pad to W - pad whatever the page count is.  Capped at
        // kPageCols so that a library big enough to wrap keeps every row the
        // same cell width rather than stretching a short last row across the
        // whole band.
        const int perRow = juce::jlimit (1, kPageCols, getNumPages());
        const int pbW    = (W - 2 * pad - (perRow - 1) * gap) / perRow;

        for (int i = 0; i < kMaxPages; ++i)
        {
            const int r = i / perRow, c = i % perRow;
            pageButtons[i].setBounds (pad + c * (pbW + gap),
                                      pageY + r * (pageH + gap), pbW, pageH);
        }

        // ── Style grid: kPageRows full rows, no tail ─────────────────────────
        const int gridY = headerPanelBounds.getBottom() + gap;
        const int gridH = H - gridY - pad;
        gridPanelBounds = { 0, gridY - 2, W, gridH + 4 };

        const int cellGap = 3;
        const int cellW = (W - 2 * pad - (kPageCols - 1) * cellGap) / kPageCols;
        // (kPageRows - 1) gaps between kPageRows rows.  With 5 rows and no tail
        // this is the same arithmetic the 4-rows-plus-tail layout produced, so
        // the cells keep their old size.
        const int cellH = (gridH - (kPageRows - 1) * cellGap) / kPageRows;

        for (int r = 0; r < kPageRows; ++r)
            for (int c = 0; c < kPageCols; ++c)
            {
                const int idx = r * kPageCols + c;
                gridButtons[idx].setBounds (pad + c * (cellW + cellGap),
                                            gridY + r * (cellH + cellGap), cellW, cellH);
            }

        refreshGrid();
    }

private:
    // ── Page selector button ──────────────────────────────────────────────────
    class PageButton : public juce::TextButton
    {
    public:
        void setActive (bool a) { active = a; repaint(); }
        void paintButton (juce::Graphics& g, bool isHighlighted, bool isButtonDown) override
        {
            auto b = getLocalBounds().toFloat();
            if      (active)        g.setColour (juce::Colour (Betel::Pal::kAccent));
            else if (isButtonDown)  g.setColour (juce::Colour (0xFF444444));
            else if (isHighlighted) g.setColour (juce::Colour (0xFF2E2E2E));
            else                    g.setColour (juce::Colour (0xFF222222));
            g.fillRoundedRectangle (b.reduced (1.0f), 4.0f);
            // Black on the amber ON fill, white on the inert one.
            g.setColour (active ? juce::Colours::black : juce::Colours::white.withAlpha (0.75f));
            g.setFont (juce::Font (juce::jmin (b.getHeight() * 0.52f, 15.0f), juce::Font::bold));
            g.drawFittedText (getButtonText(), getLocalBounds().reduced (4, 2),
                              juce::Justification::centred, 1);
        }
    private:
        bool active = false;
    };

    // ── FAVOURITE STAR ────────────────────────────────────────────────────────
    //
    // Transparent when off, red when on — exactly that, no plate behind it and
    // no hover fill.  It sits in the top-right corner of a style cell and is a
    // CHILD of that cell, so it follows the cell through every layout and the
    // click lands on the star rather than on the button underneath (JUCE routes
    // a press to the topmost component under the mouse).
    //
    // Off is drawn as an outline rather than nothing at all: an invisible
    // control cannot be discovered, and a hollow star reads as "you may fill
    // this" without competing with the style name beside it.
    //==========================================================================
    class StarButton : public juce::Button
    {
    public:
        StarButton() : juce::Button ("fav") { setWantsKeyboardFocus (false); }

        void setOn (bool o) { on = o; repaint(); }
        bool isOn() const   { return on; }

        void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
        {
            auto b = getLocalBounds().toFloat().reduced (1.0f);
            const auto star = makeStar (b.getCentreX(), b.getCentreY(),
                                        juce::jmin (b.getWidth(), b.getHeight()) * 0.5f);

            if (on)
            {
                g.setColour (juce::Colour (0xFFE53935));       // red fill
                g.fillPath (star);
            }
            else
            {
                // Transparent body.  The outline brightens on hover so the
                // control still answers the mouse.
                g.setColour (juce::Colours::white.withAlpha (isOver ? 0.75f : 0.35f));
                g.strokePath (star, juce::PathStrokeType (1.2f));
            }

            if (isDown)
            {
                g.setColour (juce::Colours::white.withAlpha (0.35f));
                g.strokePath (star, juce::PathStrokeType (1.2f));
            }
        }

    private:
        /** A five-point star, outer radius r, inner radius 0.42r, first point
            straight up. */
        static juce::Path makeStar (float cx, float cy, float r)
        {
            juce::Path p;
            const float inner = r * 0.42f;
            for (int i = 0; i < 10; ++i)
            {
                const float rad = (i % 2 == 0) ? r : inner;
                const float ang = juce::MathConstants<float>::pi * (-0.5f + (float) i * 0.2f);
                const float x = cx + rad * std::cos (ang);
                const float y = cy + rad * std::sin (ang);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            p.closeSubPath();
            return p;
        }

        bool on = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StarButton)
    };

    // ── Style cell ─────────────────────────────────────────────────────────────
    class SmallButton : public juce::TextButton
    {
    public:
        SmallButton() { addAndMakeVisible (star); }

        void setHighlighted (bool h) { highlighted = h; repaint(); }

        /** The star lives in the top-right corner and is sized off the cell, so
            it stays proportionate at every grid size. */
        void resized() override
        {
            const int d = juce::jlimit (12, 20, getHeight() / 3);
            star.setBounds (getWidth() - d - 3, 3, d, d);
        }

        void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
        {
            auto b = getLocalBounds().toFloat();
            if      (highlighted) g.setColour (juce::Colour (Betel::Pal::kAccent));
            else if (isDown)      g.setColour (juce::Colour (0xFF444444));
            else if (isOver)      g.setColour (juce::Colour (0xFF333333));
            else                  g.setColour (juce::Colour (0xFF252525));
            g.fillRoundedRectangle (b.reduced (0.5f), 4.0f);
            g.setColour (juce::Colour (0xFF555555));
            g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
            // Black on the gold selection — the selected style is the one lit
            // control on this page and white on amber reads worst of all here,
            // where the label is a long style name at 12 px.
            g.setColour (highlighted ? juce::Colours::black
                                     : juce::Colours::white.withAlpha (0.80f));
            g.setFont (juce::Font (juce::jmin (b.getHeight() * 0.34f, 12.0f), juce::Font::bold));
            // Reserved width on the right so a long style name cannot run under
            // the star.  The text stays centred in what is left, which reads
            // better than centring in the whole cell and colliding.
            auto textArea = getLocalBounds().reduced (3, 2);
            textArea.removeFromRight (star.getWidth() + 2);
            g.drawFittedText (getButtonText(), textArea,
                              juce::Justification::centred, 2);
        }

        /** Public: the tab wires its onClick and drives its state directly.
            A child rather than a painted glyph with a hit test, so JUCE routes
            the press for us and the cell underneath never sees it. */
        StarButton star;

    private:
        bool highlighted = false;
    };

    // ── Flat action button (SEARCH / CLEAR) ──────────────────────────────────
    class FlatButton : public juce::TextButton
    {
    public:
        void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
        {
            auto b = getLocalBounds().toFloat();
            g.setColour (isDown ? juce::Colour (Betel::Pal::kAccent)
                                : isOver ? juce::Colour (0xFF444444)
                                         : juce::Colour (0xFF2A2A2A));
            g.fillRoundedRectangle (b.reduced (0.5f), 4.0f);
            g.setColour (juce::Colour (0xFF666666));
            g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
            // Amber here is the held state, so the label follows the same rule.
            g.setColour (isDown ? juce::Colours::black : juce::Colours::white);
            g.setFont (juce::Font (juce::jmin (b.getHeight() * 0.44f, 12.0f), juce::Font::bold));
            g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred);
        }
    };

    // ── Members ───────────────────────────────────────────────────────────────
    PageButton  pageButtons[kMaxPages];
    SmallButton gridButtons[kPageSize];

    FlatButton       btnSearch;

    // THE LIBRARY, flat.  One category, so one list.
    juce::StringArray styleNames, stylePaths;

    static constexpr int kNoticeMs = 2200;   // how long the pill holds a refusal

    int selectedStyleIndex = -1;       // absolute index within the active list
    int currentPage        = 0;
    juce::String selectedStyleName;
    // THE selection.  A style ref, so it identifies one style in the whole
    // library rather than one cell on the page currently on screen.
    juce::String selectedStylePath;
    // Transient message shown in the pill instead of the style name.
    juce::String notice;

    juce::Rectangle<int> headerPanelBounds, gridPanelBounds, pillBounds;

    // How many rows of page buttons the last layout was built for.  Compared in
    // refreshPageButtons so a library that crosses a row boundary re-lays out.
    int lastPageRows = 1;

    // ── Helpers ───────────────────────────────────────────────────────────────
    int getNumPages() const
    {
        const int n = styleNames.size();
        return juce::jlimit (1, kMaxPages, (n + kPageSize - 1) / kPageSize);
    }

    /** Show exactly as many page buttons as the current list needs, and light
        the one on screen.  Hidden rather than disabled: a dead button in a row
        of live ones invites the press that does nothing. */
    void refreshPageButtons()
    {
        const int n = getNumPages();
        currentPage = juce::jlimit (0, n - 1, currentPage);
        for (int i = 0; i < kMaxPages; ++i)
        {
            pageButtons[i].setVisible (i < n);
            pageButtons[i].setActive  (i == currentPage);
        }

        // A CHANGE IN ROW COUNT MOVES THE GRID, so the layout has to be redone.
        // setStyles is the only caller that can change it, and it arrives long
        // after the last resized() - without this the header would be sized for
        // whatever the page count was when the tab was last laid out.
        const int rows = juce::jmax (1, (n + kPageCols - 1) / kPageCols);
        if (rows != lastPageRows)
        {
            lastPageRows = rows;
            if (getWidth() > 0 && getHeight() > 0) resized();
        }
    }

    void selectPage (int p)
    {
        cancelAutoArm();
        currentPage = juce::jlimit (0, juce::jmax (0, getNumPages() - 1), p);
        // DELIBERATELY does not touch the selection.  Turning a page is looking,
        // not choosing; the loaded style keeps its light whether or not it
        // happens to live on the page now on screen.
        refreshPageButtons();
        refreshGrid();
    }

    void refreshGrid()
    {
        const auto& styles = styleNames;
        const auto& paths  = stylePaths;
        const int   offset = currentPage * kPageSize;

        for (int i = 0; i < kPageSize; ++i)
        {
            const int absIdx = offset + i;
            const bool has = absIdx < styles.size();
            const juce::String path = (has && absIdx < paths.size()) ? paths[absIdx]
                                                                     : juce::String();

            // The ARRAY keeps the real name, because selectedStyleName is
            // matched against it by indexOf and the display name is half of the
            // .bset path (setFileNameForStyle(displayName)).  Prettied at the
            // draw, never in the store.
            gridButtons[i].setButtonText (has ? Betel::prettyName (styles[absIdx]) : juce::String());
            gridButtons[i].setEnabled (has);

            // ONE lit cell in the whole library — the one whose ref is the
            // loaded style's.  Not "cell N of the page I am looking at".
            gridButtons[i].setHighlighted (path.isNotEmpty()
                                             && path == selectedStylePath);

            gridButtons[i].star.setVisible (has);
            gridButtons[i].star.setOn (path.isNotEmpty()
                                         && Betel::StyleFavorites::get().isFavorite (path));
        }
        repaint();
    }

    void onGridButtonClicked (int slotIndex)
    {
        const int absIdx = currentPage * kPageSize + slotIndex;
        const auto& names = styleNames;
        const auto& paths = stylePaths;
        if (absIdx >= names.size()) return;

        // ── STOP-ONLY.  A style change re-voices all eight slots and recomposes
        //    every drum kit; doing that under a running arrangement is a
        //    guaranteed glitch at best.  Refuse, say so, and leave the current
        //    selection exactly where it is.
        if (onIsPlaying && onIsPlaying())
        {
            showNotice ("STOP the arranger to change style");
            return;
        }

        cancelAutoArm();        // the user chose — nothing may choose for them now
        clearNotice();

        selectedStyleIndex = absIdx;
        selectedStyleName  = names[absIdx];
        selectedStylePath  = (absIdx < paths.size()) ? paths[absIdx] : juce::String();
        refreshGrid();

        if (onStyleSelected && selectedStylePath.isNotEmpty())
            onStyleSelected (selectedStylePath);
    }

    /** The star is INDEPENDENT of the selection and of the transport: marking a
        favourite is a note about the library, not a load, so it is allowed at
        any time and never changes which style is playing. */
    void onStarClicked (int slotIndex)
    {
        const int absIdx = currentPage * kPageSize + slotIndex;
        const auto& paths = stylePaths;
        if (absIdx >= paths.size()) return;

        const auto path = paths[absIdx];
        if (path.isEmpty()) return;

        const bool now = Betel::StyleFavorites::get().toggle (path);
        gridButtons[slotIndex].star.setOn (now);

        if (onFavoriteToggled) onFavoriteToggled (path, now);
    }

public:
    /** A short message in the pill, in place of the style name.  Used for the
        stop-only refusal — a click that does nothing and says nothing reads as
        a broken button.

        PUBLIC because the HOST raises notices too, not only the tab's own
        refusal: MainComponent::recoverNoStyleAndPlay says "no styles found"
        here when PLAY is pressed and the library has nothing to offer. */
    void showNotice (const juce::String& text)
    {
        notice = text;
        repaint();

        // NOT startTimer: this class's Timer belongs to the startup auto-arm,
        // and borrowing it here would either cancel a pending arm or fire
        // selectFirstStyle when the notice expired.  callAfterDelay is a free
        // one-shot, and the SafePointer covers the tab being destroyed first.
        juce::Component::SafePointer<StylesTab> safe (this);
        juce::Timer::callAfterDelay (kNoticeMs, [safe]
        {
            if (auto* t = safe.getComponent()) t->clearNotice();
        });
    }

private:
    void clearNotice()
    {
        if (notice.isEmpty()) return;
        notice.clear();
        repaint();
    }

    void timerCallback() override
    {
        stopTimer();            // one-shot
        // Host veto: something already loaded a style during the wait.
        if (onNeedsStyle && ! onNeedsStyle()) return;
        selectFirstStyle();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StylesTab)
};