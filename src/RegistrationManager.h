
#pragma once

#include <JuceHeader.h>
#include <atomic>

//==============================================================================
// RegistrationManager — GREX BALLADA BUILD.  A DELIBERATE STUB.
//
// Grex Ballada is FREE.  There is no serial, no licence file, no machine lock
// and no demo mute.  Every method below answers the "already paid for" case and
// touches nothing on disk.
//
// ── WHY THE FORMULA IS DELETED RATHER THAN BYPASSED ─────────────────────────
//
// This is the part that matters, and it is the one thing in this file that must
// not be undone by a merge from Grex.
//
// Grex's copy of this class carries calculateExpectedSerial(): a linear
// function of the machine ID, with its constants XOR-masked through a static
// volatile cell so they do not show up in `strings`.  That is adequate
// protection for a paid plugin that a cracker has to buy or pirate first.
//
// Ballada is a FREE DOWNLOAD.  If it shipped the same formula — even with the
// check short-circuited, even with the whole function unreachable — anyone
// could pull the binary off the website, find the arithmetic, and generate
// valid Grex serials from it without ever touching Grex.  The free teaser would
// be a keygen for the paid product.  Bypassing the check does not help: the
// leak is the FORMULA, and a dead function is still in the binary.
//
// So calculateExpectedSerial, the masked constants and all licence-file I/O are
// gone from this fork entirely.  There is nothing here to extract.
//
// The machine-ID readers ARE kept.  They read a volume serial / platform UUID
// straight from the OS, contain no secret of ours, and cost nothing to leave in
// place — and the day Ballada wants an install count or a support identifier,
// the plumbing is already here.
//
// ── WHAT THE CLASS SHAPE IS FOR ─────────────────────────────────────────────
//
// The names and signatures are Grex's, unchanged.  Main.cpp still calls
// checkRegistration() and updateDemoMode(), MainComponent.cpp still reads
// isRegistered().  Keeping the shape means those call sites are a straight diff
// against Grex's, and a fix made in either tree applies to the other.
//==============================================================================
class RegistrationManager
{
public:
    static RegistrationManager& getInstance()
    {
        static RegistrationManager instance;
        return instance;
    }

    /** No-op.  Kept because Main.cpp calls it from the processor constructor. */
    void checkRegistration();

    /** Always true.  Ballada is free. */
    bool isRegistered() const { return true; }

    /** Always succeeds and writes nothing.  There is no serial to validate. */
    bool tryRegister (const juce::String& serialInput);

    /** The machine's own identifier.  Kept — it is the OS's number, not ours,
        and nothing in this build turns it into a serial. */
    juce::String getMachineIDString();
    int          getMachineIDNumber();

    /** Always false.  Read from the AUDIO thread, so it stays trivial and
        allocation-free — see updateDemoMode(). */
    bool isDemoSilenceActive() const { return false; }

    /** No-op.  Called from processBlock every block, so it must stay empty
        rather than merely cheap: this is the one method here that runs on the
        audio thread. */
    void updateDemoMode();

private:
    RegistrationManager() = default;
    ~RegistrationManager() = default;

    // STATIC, and it has to be.
    //
    // getMachineIDNumber caches its result in a function-local static, and the
    // lambda that initialises it takes no capture - a capture-less lambda has no
    // `this`, so it cannot call a non-static member.  MSVC says so in as many
    // words: C4573 "requires the compiler to capture 'this' but the current
    // default capture mode does not allow it", followed by C2352.
    //
    // Capturing `this` would compile and would be wrong: a function-local static
    // is initialised ONCE, by whichever call arrives first, so the cached value
    // would silently belong to that one instance forever.  Harmless while this
    // is a singleton and a trap the day it stops being one.
    //
    // Making it static is the honest fix rather than a workaround: it reads the
    // volume serial / platform UUID straight from the OS and touches no member
    // state at all, so it never needed an object.  Defined WITHOUT the `static`
    // keyword in the .cpp, as the language requires.
    static juce::String getSystemVolumeSerial();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RegistrationManager)
};
