
#include "RegistrationManager.h"

#if JUCE_WINDOWS
 #include <windows.h>
#endif

#if JUCE_LINUX
 #include <fstream>
 #include <string>
#endif

#if JUCE_MAC
 #include <cstdio>
#endif

//==============================================================================
// GREX BALLADA — FREE BUILD.
//
// See RegistrationManager.h for why the serial formula and every licence-file
// path are absent from this file rather than merely unreachable.  Short version:
// Ballada is a free download, and a free download that carries Grex's serial
// arithmetic is a keygen for Grex.
//
// GlobalMacros.h is NOT included here any more.  Grex's copy pulled it in for
// Betel::GrexPaths, to locate grex_license.key.  There is no licence file, so
// there is nothing to locate, and dropping the include keeps this translation
// unit free of anything that could grow a path back.
//==============================================================================

//==============================================================================
void RegistrationManager::checkRegistration()
{
    // Nothing to check.  Kept as a real function rather than an inline no-op so
    // Main.cpp's call site is a straight diff against Grex's, and so a build
    // that somehow links an older object still resolves the symbol.
}

//==============================================================================
bool RegistrationManager::tryRegister (const juce::String& serialInput)
{
    // ALWAYS TRUE, AND NOTHING IS WRITTEN.
    //
    // No file is created: a licence file in a free product is a file that
    // outlives an uninstall and confuses the next support call.  The parameter
    // is consumed so the signature can stay Grex's without a warning.
    juce::ignoreUnused (serialInput);
    return true;
}

//==============================================================================
juce::String RegistrationManager::getMachineIDString()
{
    return juce::String (getMachineIDNumber());
}

int RegistrationManager::getMachineIDNumber()
{
    // ── CACHED, AND ON macOS THAT IS NOT AN OPTIMISATION ─────────────────────
    //
    // The Windows path is a single GetVolumeInformationW call and costs nothing.
    // The macOS path SHELLS OUT: popen() forks a process, runs ioreg, pipes it
    // through awk and tr, and waits.  That is tens of milliseconds.
    //
    // In Grex that cost was paid several times per launch, because the serial
    // check called this once per licence location.  BALLADA CALLS IT ZERO TIMES
    // in normal running - nothing here derives a serial any more - so the cache
    // is now insurance rather than a fix: if anything ever does ask for the
    // machine ID (an install count, a support identifier), it must not be able
    // to fork a shell during the host's startup scan by asking twice.
    //
    // The volume serial / platform UUID cannot change while the process lives,
    // so one read is all there ever was to do.  Function-local static, so it is
    // initialised exactly once and thread-safely (C++11 magic statics) even if
    // the SETTINGS page and the constructor ever raced.
    static const int cachedId = []
    {
        juce::String hex = getSystemVolumeSerial();

        if (hex.length() < 5)
            hex = hex.paddedRight ('0', 5);

        hex = hex.substring (0, 5);

        juce::String numericStr;

        for (int i = 0; i < hex.length(); ++i)
        {
            const juce::juce_wchar c = hex[i];
            char val = '0';

            switch (c)
            {
                case 'A': val = '1'; break;  case 'B': val = '2'; break;  case 'C': val = '3'; break;
                case 'D': val = '4'; break;  case 'E': val = '5'; break;  case 'F': val = '6'; break;
                case 'G': val = '7'; break;  case 'H': val = '8'; break;  case 'I': val = '9'; break;
                case 'J': val = '0'; break;  case 'K': val = '2'; break;  case 'L': val = '3'; break;
                case 'M': val = '4'; break;  case 'N': val = '5'; break;  case 'O': val = '6'; break;
                case 'P': val = '7'; break;  case '1': val = '8'; break;  case '2': val = '9'; break;
                case '3': val = '2'; break;  case '4': val = '1'; break;  case '5': val = '3'; break;
                case '6': val = '4'; break;  case '7': val = '5'; break;  case '8': val = '6'; break;
                case '9': val = '7'; break;  case '0': val = '8'; break;
                case 'Q': val = '8'; break;  case 'R': val = '9'; break;  case 'S': val = '2'; break;
                case 'T': val = '1'; break;  case 'U': val = '2'; break;  case 'V': val = '3'; break;
                case 'W': val = '4'; break;  case 'X': val = '5'; break;  case 'Y': val = '6'; break;
                case 'Z': val = '7'; break;
                default:  val = '0'; break;
            }

            numericStr += val;
        }

        if (numericStr.isEmpty())
            return 12345;

        return numericStr.getIntValue();
    }();

    // The substitution table above is deliberately NOT a hex conversion: it maps
    // every letter and digit onto a digit, so an ID stays five characters
    // whatever the platform hands back, and two different machines have to
    // collide on all five to share a key.
    return cachedId;
}

//==============================================================================
juce::String RegistrationManager::getSystemVolumeSerial()
{
#if JUCE_WINDOWS
    DWORD serialNum = 0;

    if (GetVolumeInformationW (L"C:\\", nullptr, 0, &serialNum, nullptr, nullptr, nullptr, 0))
        return juce::String::toHexString ((int) serialNum).toUpperCase();

    return "00000";

#elif JUCE_LINUX
    std::ifstream file ("/etc/machine-id");

    if (file.is_open())
    {
        std::string line;
        if (std::getline (file, line))
            return juce::String (line).substring (0, 8).toUpperCase();
    }

    return "LINUX01";

#else
    // macOS — IOPlatformUUID read directly rather than through a JUCE helper,
    // so it does not move when JUCE does.
    juce::String uuid;

    if (FILE* pipe = popen ("ioreg -rd1 -c IOPlatformExpertDevice"
                            " | awk '/IOPlatformUUID/{print $3}' | tr -d '\"'", "r"))
    {
        char buffer[256] = {};
        if (fgets (buffer, sizeof (buffer), pipe) != nullptr)
            uuid = juce::String (buffer).trim().removeCharacters ("-");
        pclose (pipe);
    }

    if (uuid.isEmpty())
        uuid = "MACOS001";

    return uuid.substring (0, 8).toUpperCase();
#endif
}

//==============================================================================
void RegistrationManager::updateDemoMode()
{
    // AUDIO THREAD, EVERY BLOCK, AND DELIBERATELY EMPTY.
    //
    // Grex runs an 18 s / 3 s mute cycle here until a licence is found.  Ballada
    // has no demo state to advance, so the honest implementation is nothing at
    // all — not a cheap check, not a flag read.  Main.cpp still calls it, and
    // still guards the silence path on isDemoSilenceActive(), which is a
    // constant false; the optimiser removes the whole branch.
}
