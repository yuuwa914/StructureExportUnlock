/*
 * StructureExportUnlock - enables the structure block "Export" on Android.
 *
 * Background: on Android the structure block's Export is unsupported. Even if
 * the button is revealed (e.g. with a UI resource pack), the game asks the
 * platform object "does this platform support structure export?" (a virtual
 * call, vtable offset 0x2F0), and when the answer is false it shows
 * "structure_block.exportFailedUnsupportedPlatform.message".
 *
 * This mod rewrites the single instruction that stores that answer
 *     mov w22, w0      ->      mov w22, #1
 * so the game always takes the "supported" path.
 *
 * Safety: the site is found by byte signature (patched instruction and
 * relative branches are wildcarded, so it matches before and after patching),
 * the original instruction is verified, and nothing is written otherwise.
 *
 * Verified by signature on 1.26.60.4, 1.26.62.01, 1.26.70.03, 1.26.71.01.
 * NOT verified on a device: what the game does after the check passes
 * (file saving on Android) is outside this mod.
 */
#include <android/log.h>
#include <array>
#include <cstdint>
#include <cstring>

#include "pl/Mod.hpp"
#include "pl/memory/Patch.hpp"
#include "pl/memory/Signature.hpp"

namespace {

constexpr const char *kTag = "StructureExportUnlock";

constexpr uint32_t movzW(uint32_t rd, uint32_t imm) {
    return 0x52800000u | (imm << 5) | rd;
}
constexpr std::array<uint8_t, 4> le(uint32_t w) {
    return {static_cast<uint8_t>(w), static_cast<uint8_t>(w >> 8),
            static_cast<uint8_t>(w >> 16), static_cast<uint8_t>(w >> 24)};
}

constexpr uint32_t kOriginal = 0x2A0003F6u; /* mov w22, w0 */
static_assert(movzW(22, 1) == 0x52800036u);

/* ldr x8,[x0] ; ldr x8,[x8,#vtbl] ; blr x8 ; mov w22,w0 ; ... */
const char *const kSigSupportsExport =
    "08 00 40 F9 ?? ?? ?? ?? 00 01 3F D6 ?? ?? ?? ?? "
    "E8 43 04 91 1F 7D 01 A9 ?? ?? ?? ?? A1 22 00 91 "
    "00 00 80 92";;

constexpr size_t kPatchOffset = 0x0C;

} // namespace

class StructureExportUnlockMod {
public:
    bool load() {
        const uintptr_t base = pl::memory::resolveSignature(
            kSigSupportsExport, "libminecraftpe.so");
        if (base == 0) {
            __android_log_print(ANDROID_LOG_WARN, kTag,
                                "signature not found - different game build, "
                                "nothing was changed");
            return false;
        }
        const uintptr_t addr = base + kPatchOffset;
        const auto cur = pl::memory::readBytes(addr, 4);
        constexpr auto original = le(kOriginal);
        constexpr auto patched = le(movzW(22, 1));
        if (cur.size() != 4) return false;
        if (std::memcmp(cur.data(), patched.data(), 4) == 0) {
            __android_log_print(ANDROID_LOG_INFO, kTag, "already patched");
            return true;
        }
        if (std::memcmp(cur.data(), original.data(), 4) != 0) {
            __android_log_print(ANDROID_LOG_WARN, kTag,
                                "unexpected instruction at the site - nothing "
                                "was changed");
            return false;
        }
        const bool ok = pl::memory::writeBytes(addr, patched, "structure_export_gate");
        __android_log_print(ANDROID_LOG_INFO, kTag, "%s",
                            ok ? "patched: export gate opened"
                               : "write failed");
        return ok;
    }
};

static StructureExportUnlockMod mod;
PL_REGISTER_MOD(StructureExportUnlockMod, mod)
