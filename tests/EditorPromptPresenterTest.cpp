#include "editor/EditorPromptPresenter.h"

#include <iostream>
#include <stdexcept>

using namespace nioh::icons;

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

EditorPromptRequest attackPrompt() {
    return {{Screen::AssignmentEditor, 0, 0, 1}, 11, u"^00~SQUARE~",
            {{0x24, NoKey}, {NoKey, NoKey}, NoKey, 4}};
}

void expectText(const EditorPromptRequest& request,
                std::u16string_view expected,
                const InputCapabilities& capabilities = {}) {
    const auto result = presentEditorPrompt(request, capabilities);
    require(result.has_value(), "Expected a replacement prompt");
    require(*result == expected, "Incorrect replacement prompt");
}

void testCapturedBindingAndReassignment() {
    auto request = attackPrompt();
    expectText(request, u"LMB");
    request.context.profile = 0;
    expectText(request, u"J");
    request.context.profile = 1;
    request.fields.keyboardPrimary[1] = 0x39;
    request.fields.mouseSelector = NoMouse;
    expectText(request, u"Space");
    request.fields = {};
    require(!presentEditorPrompt(request), "Unassigned action must keep the original");
}

void testActionKeyWithLiveSnapshots() {
    EditorActionPromptRequest request{0x46CC4F8, 1, 11, u"^00~SQUARE~",
        {0x24, NoKey, NoKey, NoKey, NoKey, 4}};
    require(presentEditorActionPrompt(request) == u"LMB", "Incorrect initial Weak Attack prompt");

    // The live editor added J while leaving the mouse slot intact.
    request.assignmentRecord[1] = 0x24;
    require(presentEditorActionPrompt(request) == u"J / LMB", "Incorrect reassigned Weak Attack prompt");

    request.actionKey = 0x4418DD7;
    request.assignmentRecord = {0x24, NoKey, NoKey, NoKey, NoKey, 6};
    require(!presentEditorActionPrompt(request), "Medium Stance must retain its original prompt");

    request.actionKey = 0x46CC4F8;
    request.control = 10;
    require(!presentEditorActionPrompt(request), "Keep the Weak Attack action name unchanged");
}

void testIndependentAlternatives() {
    auto request = attackPrompt();
    request.fields.keyboardPrimary[1] = 0x24;
    request.fields.keyboardRequired[1] = 0x1D;
    request.fields.mouseSelector = 6;
    request.fields.mouseRequired = 0x2A;
    expectText(request, u"Left Ctrl + J / Left Shift + MMB");
    request.fields.mouseSelector = NoMouse;
    expectText(request, u"Left Ctrl + J");
    request.fields.keyboardRequired[1] = NoKey;
    expectText(request, u"J");
}

void testContextGuards() {
    const auto original = attackPrompt();
    auto request = original;
    request.control = 10;
    require(!presentEditorPrompt(request), "Must not replace the action name");
    request = original;
    request.context.row = 1;
    require(!presentEditorPrompt(request), "Must not replace a neighboring action");
    request = original;
    request.context.group = 2;
    request.context.row = 2;
    require(!presentEditorPrompt(request), "Must not replace another SQUARE action");
    request = original;
    request.context.screen = Screen::Unknown;
    require(!presentEditorPrompt(request), "Unknown screen must keep the original");
    request = original;
    request.context.profile = 2;
    require(!presentEditorPrompt(request), "Unknown profile must keep the original");
    request = original;
    request.originalPrompt = u"^00~TRIANGLE~";
    require(!presentEditorPrompt(request), "Unexpected symbol must keep the original");
    request = original;
    request.originalPrompt = u"";
    require(!presentEditorPrompt(request), "Absent symbol must keep the original");
}

void testVanillaInputLabels() {
    auto request = attackPrompt();
    request.fields.mouseSelector = NoMouse;
    InputCapabilities capabilities;
    for (std::uint32_t code = 0; code < NoKey; ++code) {
        request.fields.keyboardPrimary[1] = code;
        const auto result = presentEditorPrompt(request);
        require(result.has_value() == capabilities.supportsKeyboard(code),
                "Keyboard label coverage differs from the vanilla resolver");
        if (result) {
            require(!result->empty(), "Vanilla key label must not be empty");
            require(result->find(u'^') == std::u16string::npos &&
                    result->find(u'~') == std::u16string::npos,
                    "Key label must not introduce control-symbol markup");
        }
    }

    request.fields.keyboardPrimary[1] = NoKey;
    constexpr std::u16string_view expected[]{u"LMB", u"RMB", u"MMB", u"Wheel Up", u"Wheel Down"};
    for (std::uint32_t selector = 4; selector <= 8; ++selector) {
        request.fields.mouseSelector = selector;
        expectText(request, expected[selector - 4]);
    }
    for (std::uint32_t selector = 0; selector < 4; ++selector) {
        request.fields.mouseSelector = selector;
        require(!presentEditorPrompt(request), "Unverified mouse movement must keep the original");
    }
}

void testOptionalExtensions() {
    auto request = attackPrompt();
    request.fields.keyboardPrimary[1] = 0x29;
    request.fields.mouseSelector = 9;
    require(!presentEditorPrompt(request), "Extended inputs must be unavailable by default");

    InputCapabilities capabilities;
    capabilities.additionalKeyboardCodes.set(0x29);
    require(!presentEditorPrompt(request, capabilities), "An unsupported alternative must keep the original");
    capabilities.additionalMouseButtons.set(0);
    expectText(request, u"Grave / Mouse X1", capabilities);

    request.fields.mouseSelector = 10;
    require(!presentEditorPrompt(request, capabilities), "Mouse X2 must require its own capability");
    capabilities.additionalMouseButtons.set(1);
    expectText(request, u"Grave / Mouse X2", capabilities);

    request.fields.keyboardPrimary[1] = 0x80;
    capabilities.additionalKeyboardCodes.set(0x80);
    require(!presentEditorPrompt(request, capabilities), "A confirmed code without a label must keep the original");
}

}

int main() {
    try {
        testCapturedBindingAndReassignment();
        testActionKeyWithLiveSnapshots();
        testIndependentAlternatives();
        testContextGuards();
        testVanillaInputLabels();
        testOptionalExtensions();
        std::cout << "Verified the single-row editor prompt and vanilla/optional input label coverage.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
