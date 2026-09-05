
#pragma once
#include <JuceHeader.h>
#include "FstLoader.h"

//==============================================================================
//  FstLibrary.h — THE STYLE LIBRARY, AS A FOLDER OF FILES.
//
//  Replaces StyleBlobReader::StyleLibrary. Every style is a loose .fst in
//  <root>/styles, which is what the converter produces and what the player can
//  see, count, back up and delete without a tool.
//
//  ── ONLY THE *STYLE* BLOBS WENT. SOUNDS ARE STILL BLOBS. ────────────────────
//
//  This is worth stating because "we abandoned the blobs" is the kind of half-
//  remembered sentence that gets acted on a year later against the wrong layer.
//
//  STILL BLOBS, UNCHANGED, and none of them were touched by this migration:
//     <root>/sounds_gm/*.frb        the melodic sample packs
//     <root>/drums/*_kit.frb        the drum kits
//  Both are memory-mapped through BlobReader and unlocked with AccessCode.h's
//  ChaCha20 - real protection over real sample data, which is a different
//  problem from telling one style library apart from another.
//
//  A style is a few kilobytes of note numbers; a sound pack is hundreds of
//  megabytes of audio. The blob exists to map the second cheaply, and it was
//  never earning its keep on the first.
//
//  ── THE ID IS THE FILENAME STEM, AND THAT IS THE WHOLE DESIGN ───────────────
//
//  A blob gave styles synthetic ids like `ballad/80s-pop-ballad` because the
//  file they lived in had no names of its own. A folder does. So the id, the
//  display name and the file are one thing with one spelling, and the class of
//  bug where a set references an id no library produces cannot happen.
//
//  It also means the renaming pass already done on this library IS the naming:
//  "12-8 Ballad.fst" shows as "12-8 Ballad" with nothing in between to disagree.
//
//  ── SCANNED, NOT PARSED ─────────────────────────────────────────────────────
//
//  Opening the folder reads a 96-byte header per file and stops. 300 styles is
//  300 short reads, and no note data is touched until one is actually chosen.
//  That is deliberately unlike the blob, which mapped everything at open.
//
//  ── AN ID THAT DOES NOT RESOLVE IS TRIED AS A NAME ──────────────────────────
//
//  Sets written while the blob existed carry `ballad/80s-pop-ballad`. Rather
//  than migrate them — which means rewriting files the player did not ask us to
//  touch — the last path segment is matched against the stems. An old set finds
//  its style and keeps working; nothing is rewritten behind anyone's back.
//==============================================================================
namespace Betel
{

class FstLibrary
{
public:
    // Declared because JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR brings in a
    // leak-detector member, and a class with one is no longer an aggregate with
    // an implicit default constructor.
    FstLibrary() = default;

    struct Entry
    {
        juce::String styleId;      // the filename stem — stable, what sets store
        juce::String displayName;  // the same string; kept separate for the API
        juce::String group;        // always "Ballad" here; one category
        juce::File   file;
        double       tempo = 120.0;
        int          timeSigNum = 4, timeSigDen = 4;
        int          sectionCount = 0;
    };

    /** Scan a folder for *.fst. NOT recursive: a styles folder with
        subdirectories is a library someone has organised by hand, and quietly
        flattening it would make two styles of the same name collide with no
        way to see why. */
    void openFolder (const juce::File& folder, juce::StringArray& problems)
    {
        entries.clear();
        scanned = folder;

        if (! folder.isDirectory()) return;

        for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.fst"))
        {
            const auto s = Fst::peek (f);
            if (! s.ok)
            {
                // REPORTED AND SKIPPED. One unreadable file must not cost the
                // other 299 — and a style that vanished silently is the fault
                // nobody can trace.
                problems.add (f.getFileName() + ": not a readable .fst (bad magic, "
                              "wrong version, or truncated)");
                continue;
            }

            if (s.accessCodeHash != Fst::hashAccessCode (Fst::kAccessCode))
            {
                problems.add (f.getFileName() + ": converted for a different product "
                              "(access code does not match)");
                continue;
            }

            Entry e;
            e.file         = f;
            e.styleId      = f.getFileNameWithoutExtension();
            e.displayName  = e.styleId;
            e.group        = "Ballad";
            e.tempo        = s.tempo;
            e.timeSigNum   = s.timeSigNum;
            e.timeSigDen   = s.timeSigDen;
            e.sectionCount = s.sectionCount;
            entries.push_back (std::move (e));
        }

        // Alphabetical, so page 1 is the start of the alphabet rather than the
        // order the filesystem happened to hand them over in.
        std::sort (entries.begin(), entries.end(),
                   [] (const Entry& a, const Entry& b)
                   { return a.displayName.compareNatural (b.displayName) < 0; });
    }

    const std::vector<Entry>& allEntries() const noexcept { return entries; }
    int  getNumStyles() const noexcept { return (int) entries.size(); }
    bool isEmpty()      const noexcept { return entries.empty(); }
    juce::File getScannedFolder() const { return scanned; }

    /** Find by id, then by name, then by the last segment of a legacy blob id.
        Returns nullptr rather than throwing: a missing style is a normal state
        for a set that references something no longer installed. */
    const Entry* find (const juce::String& ref) const
    {
        if (ref.isEmpty()) return nullptr;

        for (const auto& e : entries)
            if (e.styleId.equalsIgnoreCase (ref)) return &e;

        // A LEGACY BLOB ID: "ballad/80s-pop-ballad". The tail is the slugged
        // display name, so it is compared with the separators normalised out
        // rather than by guessing at the slug rule.
        const auto tail = ref.fromLastOccurrenceOf ("/", false, false);
        if (tail.isNotEmpty())
        {
            const auto want = squash (tail);
            for (const auto& e : entries)
                if (squash (e.displayName) == want) return &e;
        }
        return nullptr;
    }

    /** Read one style's bytes. The bytes are still scrambled — decoding is
        FstLoader's job, and keeping the two apart means the library never needs
        to hold a decoded style it was not asked for. */
    bool readStyleById (const juce::String& ref, juce::MemoryBlock& dest) const
    {
        if (const auto* e = find (ref))
            return e->file.loadFileAsData (dest) && dest.getSize() > 0;
        return false;
    }

private:
    /** Lower-cased with every space, dash, dot and underscore removed, so
        "80s Pop Ballad", "80s-pop-ballad" and "80sPopBallad" all match. */
    static juce::String squash (const juce::String& s)
    {
        return s.toLowerCase().removeCharacters (" -_.");
    }

    std::vector<Entry> entries;
    juce::File         scanned;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FstLibrary)
};

} // namespace Betel
