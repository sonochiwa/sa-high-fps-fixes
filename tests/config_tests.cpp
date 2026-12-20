// Standalone Win32 checks using the plugin's actual INI resource and parser.
#include "core/config.h"
#include "core/module.h"
#include "core/timestep.h"
#include "game/addresses.h"

#include "framerate/auto_limit.h"
#include <cstdlib>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>

namespace hff {
HMODULE g_module = GetModuleHandleW(nullptr);
}

namespace {
using namespace hff;

std::string Read(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void Write(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
    assert(out.good());
}

void Load(const std::string& path) {
    const std::wstring wide(path.begin(), path.end());
    PrepareConfig(wide, wide + L".log");
    ConfigurePhysicsRates();
    ReportConfigWarnings();
}

void ExistingIni(const std::string& path) {
    const std::string legacy = "# High FPS Fixes v1.10.0\n[vehicles]\nsteerInputRate=0\n";
    Write(path, legacy);
    Load(path);
    assert(Read(path) == legacy);
    assert(ReadSetting("physics", "carSteering", false));
    assert(GetFileAttributesA((path + ".v1.bak").c_str()) == INVALID_FILE_ATTRIBUTES);

    const std::string partial =
        "\xef\xbb\xbf[GENERAL]\n enabled = FaLsE # off\ntargetFPS=360\n"
        "[framerate]\nproblematicMissions = OFF\n# schools = 30\nfpsLimit = 1000\n"
        "[physics]\nairborneRotation = inherit\nparachuteFlight = Inherit\ncarSteering = 60 # note\n";
    Write(path, partial);
    assert(SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_READONLY));
    Load(path);
    assert(!ReadSetting("general", "enabled", true));
    assert(ReadNumber("framerate", "problematicMissions", 60) == 0);
    assert(ReadNumber("framerate", "schools", 60) == 0);
    assert(ReadNumber("framerate", "fpsLimit", 0) == 1000);
    assert(TargetFPS(Mechanic::carSteering) == 60);
    assert(TargetFPS(Mechanic::airborneRotation) == 360);
    assert(TargetFPS(Mechanic::parachuteFlight) == 120);
    assert(Read(path) == partial);
    assert(SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL));
}

void Advanced(const std::string& path) {
    const std::string custom =
        "[general]\nLOG = TRUE\n[physics]\nboatHandling=off\nwheelFriction=off\n"
        "[tuning]\ngroundRotationStrength = 75% # note\nairborneRotationStrength=42\n"
        "aircraftTurnResistanceStrength=101%\nbikeTakeoffPitchStrength=0%\n"
        "[general]\ntargetFPS=77\nTargetFPS=100\nenabled=false\n"
        "[physics]\ncarSteering=60\nplaneSteering=90\nairborneRotation=0\n"
        "suspensionBodyLean=45\n[framerate]\nproblematicMissions=19\nschools=1001\npauseMenu=20\n"
        "[physics]\nunknownKey=true\n";
    Write(path, custom);
    Load(path);
    assert(Read(path) == custom);
    assert(!ReadSetting("general", "enabled", true));
    assert(!ReadSetting("physics", "boatHandling", true));
    assert(!ReadSetting("physics", "wheelFriction", true));
    assert(ReadStrength("groundRotationStrength") == 75);
    assert(ReadStrength("airborneRotationStrength") == 42);
    assert(ReadStrength("aircraftTurnResistanceStrength") == 100);
    assert(ReadStrength("bikeTakeoffPitchStrength") == 0);
    assert(ReadNumber("framerate", "problematicMissions", 0) == 60);
    assert(ReadNumber("framerate", "schools", 60) == 0);
    assert(ReadNumber("framerate", "pauseMenu", 0) == 20);
    assert(TargetFPS(Mechanic::carSteering) == 60);
    assert(TargetFPS(Mechanic::planeSteering) == 90);
    assert(TargetFPS(Mechanic::airborneRotation) == 30);
    assert(TargetFPS(Mechanic::suspensionBodyLean) == 45);
    assert(TargetFPS(Mechanic::suspensionDamping) == 100);
    const auto log = Read(path + ".log");
    assert(log.find("Duplicate setting general.targetfps, using the last occurrence.") != std::string::npos);
    assert(log.find(".ini - Invalid framerate.problematicmissions='19'") != std::string::npos);
    assert(log.find(".ini - Unknown setting physics.unknownkey") != std::string::npos);
    for (float fps : {144.0f, 60.0f, 144.0f}) {
        const float expected = fps > 100.0f ? 100.0f / fps : 1.0f;
        assert(std::fabs(ReferenceRatio(Mechanic::groundRotation, 50.0f / fps) - expected) < 1e-6f);
    }
    Write(path, "[general]\ntargetFPS=100\n");
    Load(path);
    assert(ReadSetting("physics", "carSteering", false));
    assert(ReadStrength("groundRotationStrength") == 100);
}

void Switches(const std::string& path) {
    Write(path, "[general]\nlog=TRUE\n[stability]\nroofRocking=False\n");
    Load(path);
    assert(ReadSetting("general", "log", false));
    assert(!ReadSetting("stability", "roofRocking", true));

    for (const std::string value : {"yes", "no", "on", "off", "1", "0"}) {
        Write(path, "[general]\nlog=true\n[stability]\nroofRocking=" + value + "\n");
        Load(path);
        assert(ReadSetting("stability", "roofRocking", false));
        assert(Read(path + ".log").find("Invalid stability.roofrocking='" + value +
            "', expected true or false, using true.") != std::string::npos);
        Write(path, "[general]\nlog=" + value + "\n");
        Load(path);
        assert(!ReadSetting("general", "log", true));
    }
}

void Keywords(const std::string& path) {
    Write(path, "[response]\nwheelSettleMs=10\nboatPropellerCoastMs=10000\nengineRevsMs=off\n");
    Load(path);
    assert(ReadNumber("response", "wheelSettleMs", 0) == 10);
    assert(ReadNumber("response", "boatPropellerCoastMs", 0) == 10000);
    assert(!ReadSetting("response", "engineRevsMs", true));
    Write(path, "[response]\nwheelSettleMs=9\nboatPropellerCoastMs=10001\nengineRevsMs=true\n");
    Load(path);
    assert(ReadNumber("response", "wheelSettleMs", 0) == 55);
    assert(ReadNumber("response", "boatPropellerCoastMs", 0) == 1947);
    assert(ReadNumber("response", "engineRevsMs", 0) == 370);
    Write(path, "[framerate]\nfpsLimit=off\nschools=off\nproblematicMissions=off\n"
                "minigames=off\ncutscenes=off\nscriptedCutscenes=off\npauseMenu=off\n");
    Load(path);
    for (auto key : {"fpsLimit", "schools", "problematicMissions", "minigames",
                     "cutscenes", "scriptedCutscenes", "pauseMenu"}) {
        assert(ReadNumber("framerate", key, -1) == 0);
    }

    Write(path, "[general]\nlog=true\ntargetFPS=100\n"
                "[framerate]\ncutscenes=inherit\npauseMenu=off\n"
                "[physics]\nairborneRotation=false\ncarSteering=inherit\n"
                "[stability]\nroofRocking=off\n[tuning]\ngroundRotationStrength=inherit\n");
    Load(path);
    assert(ReadNumber("framerate", "cutscenes", -1) == 60);
    assert(ReadNumber("framerate", "pauseMenu", -1) == 0);
    assert(TargetFPS(Mechanic::airborneRotation) == 30);
    assert(TargetFPS(Mechanic::parachuteFlight) == 30);
    assert(TargetFPS(Mechanic::carSteering) == 100);
    assert(ReadSetting("stability", "roofRocking", false));
    assert(ReadStrength("groundRotationStrength") == 100);
    const auto log = Read(path + ".log");
    assert(log.find("Invalid framerate.cutscenes='inherit'") != std::string::npos);
    assert(log.find("Invalid physics.airbornerotation='false'") != std::string::npos);
    assert(log.find("Invalid stability.roofrocking='off'") != std::string::npos);
    assert(log.find("Invalid tuning.groundrotationstrength='inherit'") != std::string::npos);
}

void PhysicsSettings(const std::string& path) {
    const char* names[] = {
#define HFF_MECHANIC(name) #name,
#include "core/mechanics.inc"
#undef HFF_MECHANIC
    };
    for (const auto* key : names) {
        for (const std::string value : {"off", "inherit", "90"}) {
            Write(path, std::string("[general]\ntargetFPS=60\n[physics]\n") + key + "=" + value + "\n");
            Load(path);
            assert(ReadSetting("physics", key, false) == (value != "off"));
            const int expected = value == "off" ? 0 : value == "inherit" ? kInheritFPS : 90;
            assert(ReadNumber("physics", key, -2) == expected);
        }
    }
}

void Duplicates(const std::string& path) {
    Write(path, "[stability]\nroofRocking=true\n[physics]\nairborneRotation=45\n"
                "[general]\ntargetFPS=100\n[STABILITY]\nRoofRocking=false\n# roofRocking=true\n"
                "[physics]\nairborneRotation=inherit\n"
                "[framerate]\ncutscenes=90\nCUTSCENES=off\nschools=70\nschools=1001\n");
    Load(path);
    assert(!ReadSetting("stability", "roofRocking", true));
    assert(TargetFPS(Mechanic::airborneRotation) == 100);
    assert(ReadNumber("framerate", "cutscenes", -1) == 0);
    assert(ReadNumber("framerate", "schools", -1) == 0);
}

void Rates(const std::string& path) {
    Write(path, "[general]\ntargetFPS=1000\n[physics]\nparachuteFlight=0\n"
                "airborneRotation=1001\ncarSteering=oops\n[tuning]\ngroundRotationStrength=-2\n");
    Load(path);
    assert(TargetFPS(Mechanic::carSteering) == 1000);
    assert(ReferenceRatio(Mechanic::groundRotation, 50.0f / 144.0f) == 1.0f);
    assert(TargetFPS(Mechanic::airborneRotation) == 30);
    assert(TargetFPS(Mechanic::parachuteFlight) == 30);
    assert(ReadStrength("groundRotationStrength") == 100);
    Write(path, "[general]\ntargetFPS=1001\n[physics]\ncarSteering=1000\n"
                "airborneRotation=241\nplaneSteering=1001\n");
    Load(path);
    assert(TargetFPS(Mechanic::carSteering) == 1000);
    assert(TargetFPS(Mechanic::groundRotation) == 30);
    assert(std::fabs(ReferenceRatio(Mechanic::groundRotation, 50.0f / 144.0f)
                     - 30.0f / 144.0f) < 1e-6f);
    assert(TargetFPS(Mechanic::airborneRotation) == 241);
    assert(TargetFPS(Mechanic::planeSteering) == 30);
    for (int target : {30, 240, 300, 360, 500, 999, 1000}) {
        Write(path, "[general]\ntargetFPS=" + std::to_string(target) + "\n");
        Load(path);
        assert(TargetFPS(Mechanic::groundRotation) == target);
        assert(ReferenceRatio(Mechanic::groundRotation, 50.0f / 30.0f) == 1.0f);
        const float ratio = ReferenceRatio(Mechanic::groundRotation, 50.0f / 2000.0f);
        assert(std::fabs(ratio - target / 2000.0f) < 1e-6f);
    }
    Write(path, "[general]\ntargetFPS=2147483648\nenabled=false\n");
    Load(path);
    assert(!ReadSetting("general", "enabled", true));
    assert(TargetFPS(Mechanic::groundRotation) == 30);
}
} // namespace

int main(int argc, char** argv) {
    _set_error_mode(_OUT_TO_STDERR);
    using namespace hff::framerate;
    static_assert(LowerActiveLimit(30, 60) == 30 && LowerActiveLimit(60, 30) == 30);
    static_assert(LowerActiveLimit(0, 60) == 60 && LowerActiveLimit(60, 0) == 60);
    static_assert(MenuFrameLimit(60, 45, true, false) == 45);
    static_assert(MenuFrameLimit(60, 90, true, false) == 60);
    static_assert(MenuFrameLimit(60, 30, false, false) == 60);
    static_assert(MenuFrameLimit(144, 30, true, true) == 144);
    static_assert(MenuFrameLimit(60, 25, true, true) == 60);
    static_assert(MenuFrameLimit(60, -1, true, false) == 60);
    assert(argc == 4);
    const std::string path = "profile-" + std::to_string(GetCurrentProcessId()) + ".ini";
    const auto defaults = Read(argv[1]);
    assert(!defaults.empty());
    Load(path);
    assert(Read(path) == defaults);
    for (auto key : {"groundRotationStrength", "airborneRotationStrength",
                     "aircraftTurnResistanceStrength", "bikeTakeoffPitchStrength"}) {
        assert(hff::ReadNumber("tuning", key, -1) == 100);
        assert(hff::ReadStrength(key) == 100);
    }
    assert(GetFileAttributesA((path + ".advanced.ini").c_str()) == INVALID_FILE_ATTRIBUTES);
    assert(!hff::ReadSetting("general", "log", true));
    assert(hff::ReadSetting("equipment", "chassisSwing", false));
    assert(hff::ReadSetting("interface", "hudFlashing", false));
    assert(hff::ReadNumber("framerate", "fpsLimit", 123) == 0);
    assert(hff::ReadNumber("framerate", "pauseMenu", 0) == 100);
    for (auto key : {"problematicMissions", "cutscenes", "scriptedCutscenes"}) {
        assert(hff::ReadNumber("framerate", key, 0) == 60);
    }
    for (int i = 2; i < argc; ++i) {
        auto localized = Read(argv[i]);
        const auto key = localized.find("log = false");
        assert(key != std::string::npos);
        localized.replace(key, 11, "log = true");
        Write(path, localized);
        Load(path);
        assert(Read(path) == localized);
        assert(hff::ReadSetting("general", "log", false));
        assert(hff::ReadNumber("framerate", "problematicMissions", 0) == 60);
        assert(hff::ReadNumber("framerate", "pauseMenu", 0) == 100);
        assert(hff::TargetFPS(hff::Mechanic::airborneRotation) == 30);
        const auto log = Read(path + ".log");
        assert(log.find("Invalid ") == std::string::npos);
        assert(log.find("Unknown setting") == std::string::npos);
        assert(log.find("Expected [section]") == std::string::npos);
    }
    const std::wstring local = L"\u0442\u0435\u0441\u0442-\u65e5-" + std::to_wstring(GetCurrentProcessId());
    const auto unicodeIni = local + L".ini";
    const auto unicodeLog = local + L".log";
    hff::PrepareConfig(unicodeIni, unicodeLog);
    assert(GetFileAttributesW(unicodeIni.c_str()) != INVALID_FILE_ATTRIBUTES);
    std::ofstream(unicodeIni.c_str()) << "[general]\nlog=true\ntargetFPS=87\n";
    hff::PrepareConfig(unicodeIni, unicodeLog);
    assert(hff::ReadNumber("general", "targetFPS", 0) == 87);
    assert(DeleteFileW(unicodeIni.c_str()));
    hff::testStep = hff::kOriginalTimeStep / 2;
    for (int pass = 0; pass < 2; ++pass) {
        hff::ResetFrameTicks();
        for (int i = 0; i < hff::kFrameTickSlots; ++i) {
            assert(hff::FrameTickCount(i) == 0);
            hff::testFrame = 17;
            assert(hff::FrameTick(i) == 0);
            assert(hff::FrameTick(i) == 0);
            hff::testFrame = 18;
            assert(hff::FrameTick(i) == 1);
            assert(hff::FrameTick(i) == 1);
            assert(hff::FrameTickCount(i) == 1);
            hff::testFrame = 19;
            assert(hff::FrameTick(i) == 0);
        }
    }
    ExistingIni(path);
    assert(DeleteFileW(unicodeLog.c_str()));
    Advanced(path);
    Switches(path);
    Keywords(path);
    Duplicates(path);
    PhysicsSettings(path);
    Rates(path);
    DeleteFileA(path.c_str());
    DeleteFileA((path + ".log").c_str());
    std::cout << "INI preservation and physics rates passed.\n";
}
