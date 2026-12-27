#include "HookInstall.h"

#include <iostream>
#include <sstream>
#include <string>

namespace {

using Function = int (*)();

int trampolineFunction() { return 7; }

std::atomic<Function> original{};
MH_STATUS createResult = MH_OK;
MH_STATUS enableResult = MH_OK;
MH_STATUS removeResult = MH_OK;
int removeCalls = 0;
bool publishedBeforeActivation = false;

bool expect(bool condition, const char* message) {
    if (!condition) std::cerr << "HookInstallTest: " << message << '\n';
    return condition;
}

nioh::icons::hooks::InstallResult run(MH_STATUS create, MH_STATUS enable, MH_STATUS remove) {
    original = nullptr;
    createResult = create;
    enableResult = enable;
    removeResult = remove;
    removeCalls = 0;
    publishedBeforeActivation = false;
    int target = 0;
    int detour = 0;
    return nioh::icons::hooks::install(&target, &detour, original);
}

std::string describe(const nioh::icons::hooks::InstallResult& result) {
    std::ostringstream output;
    output << result;
    return output.str();
}

}

// These replace the MinHook library, which this test does not link.
extern "C" {
MH_STATUS WINAPI MH_CreateHook(LPVOID, LPVOID, LPVOID* trampoline) {
    if (createResult == MH_OK) *trampoline = reinterpret_cast<void*>(&trampolineFunction);
    return createResult;
}
MH_STATUS WINAPI MH_EnableHook(LPVOID) {
    publishedBeforeActivation = original.load() == &trampolineFunction;
    return enableResult;
}
MH_STATUS WINAPI MH_RemoveHook(LPVOID) {
    ++removeCalls;
    return removeResult;
}
const char* WINAPI MH_StatusToString(MH_STATUS status) {
    return status == MH_ERROR_MEMORY_PROTECT ? "protect" : "other";
}
}

int main() {
    bool passed = true;

    const auto active = run(MH_OK, MH_OK, MH_OK);
    passed &= expect(active && publishedBeforeActivation && original.load() == &trampolineFunction &&
                         removeCalls == 0 && describe(active) == "active",
                     "a successful hook must publish its trampoline before activation");

    const auto notCreated = run(MH_ERROR_UNSUPPORTED_FUNCTION, MH_OK, MH_OK);
    passed &= expect(!notCreated && !original.load() && removeCalls == 0 &&
                         describe(notCreated) == "hook creation failed (other)",
                     "a creation failure must leave nothing to recover");

    const auto recovered = run(MH_OK, MH_ERROR_MEMORY_PROTECT, MH_OK);
    passed &= expect(!recovered && !original.load() && removeCalls == 1 &&
                         describe(recovered) == "hook activation failed (protect)",
                     "a recovered activation failure must withdraw the trampoline");

    const auto uncertain = run(MH_OK, MH_ERROR_MEMORY_PROTECT, MH_ERROR_NOT_CREATED);
    passed &= expect(!uncertain && original.load() == &trampolineFunction && removeCalls == 1 &&
                         describe(uncertain) ==
                             "hook activation failed (protect), hook removal failed (other)",
                     "a failed recovery must be reported and keep the trampoline");

    return passed ? 0 : 1;
}
