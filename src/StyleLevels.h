


#pragma once
//==============================================================================
// StyleLevels.h — three controls, and only three.
//
//   BOOST                     0..100   how hard the style bus is driven
//   FOLLOW PROGRAMMED GAINS   0..100   how much of the style's own gain writing lands
//
// Owned by the SET.  Nothing else writes them, nothing else reads them, and
// there is no file of defaults any more: the values below ARE the defaults.
//
// ── WHAT WENT, AND WHY ───────────────────────────────────────────────────────
//
// This block used to carry ten things: three role-fader percentages (PERC /
// BASS / DRUMS) and four switches for automatic corrections (auto-makeup, drum
// auto-balance, rhythm ceiling, BS.1770 section trim), on top of the three that
// remain.
//
// Every one of those was a gain stage nobody could see.  With eight faders in
// the set and a full sound editor per slot, the user has direct control of the
// same levels — and an automatic correction riding underneath a fader someone
// deliberately moved does not help them, it argues with them.  So the role
// percentages went to the MIXER, the per-slot shaping went to the SOUND EDITOR,
// and the automatic corrections went away entirely rather than being switched
// off by default and left as a trap.
//
// AUTO-MAKEUP did not need a switch either: MAKEUP at 0 was the switch.
//
// ── AND THEN MAKEUP WENT TOO ─────────────────────────────────────────────────
//
// It was a loudness normaliser fed by `slotLoadGain`, which is built from the
// user's own faders and per-instrument calibration.  So a number meant to be a
// per-STYLE constant was computed from the user's level settings and applied to
// the whole style bus: turn one instrument up and everything else moved
// underneath it.  Worse, it only recomputed on a style load or a slider move, so
// edits piled up invisibly and then arrived all at once.
//
// A correction the user cannot see, cannot predict and did not ask for is not a
// feature.  It is gone, exactly as the four before it went.
//
// ── AND SO DID IGNORE STYLE VOLUMES ──────────────────────────────────────────
//
// FOLLOW at 0 IS that switch, and it is the same collapse MAKEUP's own on/off
// button made: a depth whose zero is the off position needs no separate button.
// What it buys over the old boolean is everything between - the style's writing
// applied at a quarter strength rather than all or nothing.
//
// ── THE 0..100 SCALE ─────────────────────────────────────────────────────────
//
// Both sliders read 0 = NO EFFECT, 100 = FULL EFFECT, in 101 steps.  Same scale,
// same direction, same meaning at both ends — which is the point.  Two controls
// that both say "how much of this?" should not be one in decibels and one in a
// ratio around an invisible target.
//
//   BOOST   0 -> 0 dB (untouched)      100 -> +24 dB
//   FOLLOW  0 -> style gains ignored   100 -> style obeyed exactly
//
// FOLLOW is a DEPTH.  At 100 every gain the style writes is applied as written;
// at 25 each one travels a quarter of the way from where the user's fader
// already sits to where the style asked for it.  That is what lets a style keep
// the SHAPE of its own mix while giving the player back the last word on the
// level - and it is why 0 needed no separate switch beside it.
//
// ── THREAD RULES ─────────────────────────────────────────────────────────────
//
// Atomics.  Written from the UI and from set load on the message thread, read at
// style load and from the runtime CC 7 handler.  Never per-sample.
//==============================================================================

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <cmath>

namespace Betel
{
    class StyleLevels
    {
    public:
        static StyleLevels& get()
        {
            static StyleLevels instance;
            return instance;
        }

        //----------------------------------------------------------------------
        // THE DEFAULTS.  Hard-coded, deliberately: there is no grex_levels.xml
        // any more, because a template file for three values that every set
        // carries anyway is one more owner than the design has room for.
        //----------------------------------------------------------------------
        static constexpr float kDefaultBoost  = 80.0f;

        //----------------------------------------------------------------------
        // FOLLOW defaults to 100 - the behaviour every existing install already
        // has - so a set written before this control existed comes back sounding
        // exactly as it did.  A new default would silently re-voice the whole
        // library, which is the one thing a compatibility default must not do.
        //----------------------------------------------------------------------
        static constexpr float kDefaultStyleVolFollow = 100.0f;

        /** BOOST 100 in decibels.  The old slider topped out here too, so a set
            written against the dB scale converts cleanly (see valuesFromTree). */
        static constexpr float kBoostMaxDb = 24.0f;

        /** One style's level settings, as a plain value. */
        struct Values
        {
            float boost          = kDefaultBoost;           // 0..100
            float styleVolFollow = kDefaultStyleVolFollow;  // 0..100

            void clampInPlace() noexcept
            {
                boost          = juce::jlimit (0.0f, 100.0f, boost);
                styleVolFollow = juce::jlimit (0.0f, 100.0f, styleVolFollow);
            }

            bool operator== (const Values& o) const noexcept
            {
                auto same = [] (float a, float b) { return std::abs (a - b) < 1.0e-4f; };
                return same (boost, o.boost)
                    && same (styleVolFollow, o.styleVolFollow);
            }

            bool operator!= (const Values& o) const noexcept { return ! (*this == o); }
        };

        static Values factoryDefaults() noexcept { return {}; }

        // ── Reads (engine side) ───────────────────────────────────────────────

        /** BOOST as a LINEAR multiplier on the style bus.

            std::pow rather than juce::Decibels so this header stays light — it is
            included by the engine, and dragging juce_audio_basics in for one
            conversion would be a poor trade. */
        float sectionBoost() const noexcept
        { return std::pow (10.0f, boostDb() / 20.0f); }

        float boostDb() const noexcept
        { return boostVal.load() * (kBoostMaxDb * 0.01f); }

        float boostValue()  const noexcept { return boostVal.load(); }

        /** FOLLOW PROGRAMMED GAINS.

            A Yamaha style writes its own gain staging: a CC 7 per channel when
            it loads, then more of them at every section boundary and through
            every fill.  This is how much of ALL of that Grex actually applies.

            It governs both halves, and that is the whole point of it being one
            control.  At load it decides how far each part is moved from where
            the user's fader already sits toward where the style wants it; while
            playing it decides how far a mid-song ride may travel from where the
            style itself parked that channel.

              0    the style's gain writing is ignored completely.  Every part
                   sits at the user's own fader and stays there.
              25   a quarter of it lands - the arrangement keeps its shape and
                   its direction and loses most of its travel.
              100  the style is obeyed exactly, which is what every build before
                   this control did.

            The one exception is deliberate and lives in StylePlayer: a CC 7 that
            arrives WITH a program change is the style correcting for an
            instrument it just swapped, not stating a preference, so it lands in
            full at any depth.  Damping it would leave the new voice at the old
            one's level.

            CC 11 EXPRESSION is untouched at every depth: that is the composer's
            performance shape - the swells and the ending fade-outs - not a mix
            level, and flattening it would remove the arrangement rather than
            hand over control of it. */
        //======================================================================
        // FOLLOW PROGRAMMED GAINS IS RETIRED.
        //
        // It blended each style channel's fader between the player's level and
        // the style's, because both wrote the SAME number and something had to
        // arbitrate. The gain model made them two numbers that MULTIPLY, so the
        // competition - and with it the arbitrator - is gone. The style states
        // the base; the mixer trims afterwards.
        //
        // THE FIELD IS KEPT AND STILL ROUND-TRIPS through the .bset on purpose:
        // every set already on disk carries a styleVolFollow, and a reader that
        // dropped it would rewrite those files without it the first time each
        // was saved. Nothing reads the value any more.
        //======================================================================
        float styleVolFollowValue() const noexcept { return styleVolFollow.load(); }

        // ── Writes (UI side) ──────────────────────────────────────────────────
        void setBoost     (float v) { boostVal .store (juce::jlimit (0.0f, 100.0f, v)); }
        void setStyleVolFollow (float v) { styleVolFollow.store (juce::jlimit (0.0f, 100.0f, v)); }

        // ── The whole block, in and out ───────────────────────────────────────
        Values current() const noexcept
        {
            Values v;
            v.boost          = boostVal.load();
            v.styleVolFollow = styleVolFollow.load();
            return v;
        }

        void applyValues (Values v)
        {
            v.clampInPlace();
            boostVal .store (v.boost);
            styleVolFollow.store (v.styleVolFollow);
        }

        /** Back to the hard-coded defaults. */
        void applyDefaults() { applyValues (factoryDefaults()); }
        void resetToDefaults() { applyDefaults(); }

        // ── Set-file round trip ───────────────────────────────────────────────
        static constexpr const char* kTreeType = "StyleLevels";

        juce::ValueTree toTree() const
        {
            const auto v = current();
            juce::ValueTree t (kTreeType);
            t.setProperty ("boost",          v.boost,          nullptr);
            t.setProperty ("styleVolFollow", v.styleVolFollow, nullptr);
            return t;
        }

        /** Read a block written by toTree().

            Also understands the OLD ten-property shape, so a set saved before
            this change still loads: sectionBoostDb converts straight onto the
            0..100 scale, and anything that no longer exists is simply dropped.
            The old makeupTarget does NOT convert — it was a target, this is a
            depth, and there is no honest mapping between them — so such a set
            comes back on the default depth. */
        static Values valuesFromTree (const juce::ValueTree& t, const Values& base)
        {
            if (! t.isValid() || ! t.hasType (kTreeType)) return base;

            Values v = base;

            if (t.hasProperty ("boost"))
                v.boost = (float) t.getProperty ("boost", v.boost);
            else if (t.hasProperty ("sectionBoostDb"))
                v.boost = (float) t.getProperty ("sectionBoostDb", 0.0) * (100.0f / kBoostMaxDb);

            // A set written before FOLLOW existed has no such property, so the
            // getProperty default carries `base` through - and base comes from
            // factoryDefaults(), which is 100.  An old set therefore loads on
            // full follow, i.e. exactly the behaviour it was saved under.
            v.styleVolFollow = (float) t.getProperty ("styleVolFollow", v.styleVolFollow);

            // MIGRATION: a set saved with IGNORE STYLE VOLUMES on meant "apply
            // none of the style's gain writing", and that is precisely FOLLOW 0.
            // Only honoured when the set predates FOLLOW - once both exist the
            // slider is the owner and a stale boolean must not override it.
            if (! t.hasProperty ("styleVolFollow") && (bool) t.getProperty ("ignoreCc7", false))
                v.styleVolFollow = 0.0f;

            // `makeup` is read and discarded.  The stage it drove is gone, and a
            // depth for a normaliser that no longer exists has nothing to mean.

            v.clampInPlace();
            return v;
        }

        void fromTree (const juce::ValueTree& t)
        { applyValues (valuesFromTree (t, factoryDefaults())); }

    private:
        StyleLevels() = default;

        std::atomic<float> boostVal       { kDefaultBoost  };
        std::atomic<float> styleVolFollow { kDefaultStyleVolFollow };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StyleLevels)
    };
} // namespace Betel
