#include "assignment/AssignmentResolver.h"

#include <array>
#include <iostream>
#include <stdexcept>

using namespace nioh::icons;

namespace {

struct CapturedRow {
    std::uint32_t group;
    std::uint32_t row;
    PromptShape shape;
    AssignmentFields fields;
};

constexpr CapturedRow capturedRows[] = {
#include "fixtures/captured_assignments.inc"
};

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

ActionContext editor(std::uint32_t group, std::uint32_t row, std::uint32_t profile = 1) {
    return {Screen::AssignmentEditor, group, row, profile};
}

const CapturedRow& captured(std::uint32_t group, std::uint32_t row) {
    for (const auto& item : capturedRows) {
        if (item.group == group && item.row == row) return item;
    }
    throw std::runtime_error("Missing captured row");
}

void checkBinding(const std::optional<Binding>& binding,
                  std::uint32_t primary, std::uint32_t required, bool expected) {
    require(binding.has_value() == expected, "Unexpected alternative presence");
    if (!expected) return;
    require(binding->primary == primary, "Incorrect primary input");
    require(binding->requiredKeyboardKey.has_value() == (required != NoKey),
            "Incorrect modifier presence");
    if (required != NoKey) {
        require(binding->requiredKeyboardKey == required, "Incorrect modifier code");
    }
}

void testCapturedRows() {
    constexpr std::array<std::size_t, 5> expectedCounts{22, 14, 19, 33, 32};
    std::array<std::size_t, 5> counts{};
    std::array<std::array<bool, 33>, 5> seen{};
    for (const auto& item : capturedRows) {
        require(item.group < counts.size() && item.row < expectedCounts[item.group],
                "Invalid captured action identity");
        require(!seen[item.group][item.row], "Duplicate captured action");
        seen[item.group][item.row] = true;
        ++counts[item.group];
        for (std::uint32_t profile = 0; profile < 2; ++profile) {
            const auto result = resolveAssignment(editor(item.group, item.row, profile), item.fields);
            require(result.promptShape == item.shape, "Incorrect captured prompt shape");
            const bool keyboard = item.fields.keyboardPrimary[profile] != NoKey;
            const bool mouse = profile == 1 && item.fields.mouseSelector != NoMouse;
            const auto expected = item.shape == PromptShape::NoSymbol ? ResolutionStatus::NoSymbol :
                (keyboard || mouse ? ResolutionStatus::Resolved : ResolutionStatus::Unassigned);
            require(result.status == expected, "Incorrect captured resolution status");
            checkBinding(result.keyboard, item.fields.keyboardPrimary[profile],
                         item.fields.keyboardRequired[profile], expected == ResolutionStatus::Resolved && keyboard);
            checkBinding(result.mouse, item.fields.mouseSelector, item.fields.mouseRequired,
                         expected == ResolutionStatus::Resolved && mouse);
        }
    }
    require(counts == expectedCounts, "Incomplete captured action catalog");
}

void testContextAndReassignment() {
    auto attack = captured(0, 0).fields;
    const auto stance = captured(2, 2).fields;
    const auto subfunction = captured(3, 7).fields;
    checkBinding(resolveAssignment(editor(0, 0), attack).mouse, 4, NoKey, true);
    checkBinding(resolveAssignment(editor(2, 2), stance).mouse, 6, NoKey, true);
    checkBinding(resolveAssignment(editor(3, 7), subfunction).keyboard, 0x24, NoKey, true);
    attack.keyboardPrimary[1] = 0x39;
    attack.mouseSelector = NoMouse;
    const auto changed = resolveAssignment(editor(0, 0), attack);
    checkBinding(changed.keyboard, 0x39, NoKey, true);
    require(!changed.mouse, "Old mouse binding must disappear");
    checkBinding(resolveAssignment(editor(2, 2), stance).mouse, 6, NoKey, true);
    checkBinding(resolveAssignment(editor(3, 7), subfunction).keyboard, 0x24, NoKey, true);

    require(resolveAssignment({Screen::Unknown, 0, 0, 1}, attack).status ==
            ResolutionStatus::UnknownContext, "Unknown screens must preserve the original");
    require(resolveAssignment(editor(5, 0), attack).status ==
            ResolutionStatus::UnknownAction, "Invalid group must be rejected");
    require(resolveAssignment(editor(0, 22), attack).status ==
            ResolutionStatus::UnknownAction, "Invalid row must be rejected");
    require(resolveAssignment(editor(0, 0, 2), attack).status ==
            ResolutionStatus::UnknownProfile, "Invalid profile must be rejected");
}

void testAlternativesAndModifiers() {
    AssignmentFields fields{{0x11, 0x24}, {0x1D, 0x2A}, 0x38, 6};
    const auto first = resolveAssignment(editor(4, 19, 0), fields);
    checkBinding(first.keyboard, 0x11, 0x1D, true);
    require(!first.mouse, "Profile 0 must ignore profile-1 mouse fields");
    const auto second = resolveAssignment(editor(4, 19), fields);
    require(second.status == ResolutionStatus::Resolved, "Both alternatives must be valid");
    checkBinding(second.keyboard, 0x24, 0x2A, true);
    checkBinding(second.mouse, 6, 0x38, true);
    const auto otherGesture = resolveAssignment(editor(4, 27), captured(4, 27).fields);
    checkBinding(otherGesture.keyboard, 0x24, NoKey, true);
    checkBinding(otherGesture.mouse, 6, NoKey, true);
    require(resolveAssignment(editor(2, 13), captured(2, 13).fields).status ==
            ResolutionStatus::Unassigned, "An unassigned compound row must stay unassigned");
    require(resolveAssignment(editor(1, 13), captured(1, 13).fields).status ==
            ResolutionStatus::NoSymbol, "A row without a symbol must not replace any prompt");
}

void testOptionalCapabilities() {
    AssignmentFields fields{{NoKey, 0x29}, {NoKey, NoKey}, NoKey, 9};
    InputCapabilities capabilities;
    auto result = resolveAssignment(editor(0, 0), fields);
    require(result.status == ResolutionStatus::UnsupportedInput && !result.keyboard && !result.mouse,
            "Vanilla must preserve an unsupported binding");
    capabilities.additionalKeyboardCodes.set(0x29);
    require(resolveAssignment(editor(0, 0), fields, capabilities).status ==
            ResolutionStatus::UnsupportedInput, "Keyboard support must not activate extra mouse buttons");
    capabilities.additionalMouseButtons.set(0);
    result = resolveAssignment(editor(0, 0), fields, capabilities);
    require(result.status == ResolutionStatus::Resolved, "Confirmed capabilities must resolve");
    checkBinding(result.keyboard, 0x29, NoKey, true);
    checkBinding(result.mouse, 9, NoKey, true);
    fields.mouseSelector = 10;
    require(resolveAssignment(editor(0, 0), fields, capabilities).status ==
            ResolutionStatus::UnsupportedInput, "Mouse X1 capability must not activate Mouse X2");
    capabilities.additionalMouseButtons.set(1);
    result = resolveAssignment(editor(0, 0), fields, capabilities);
    checkBinding(result.mouse, 10, NoKey, true);
    fields.mouseRequired = 0x100;
    require(resolveAssignment(editor(0, 0), fields, capabilities).status ==
            ResolutionStatus::UnsupportedInput, "Invalid modifier must preserve the original");
    fields = {};
    fields.keyboardPrimary[1] = 0x11;
    require(resolveAssignment(editor(0, 0), fields).status == ResolutionStatus::Resolved,
            "Vanilla must work without ExtendedInput");
    fields.keyboardPrimary[1] = 0;
    require(resolveAssignment(editor(0, 0), fields, capabilities).status ==
            ResolutionStatus::UnsupportedInput, "Zero is not a recognized physical key");
}

}

int main() {
    try {
        testCapturedRows();
        testContextAndReassignment();
        testAlternativesAndModifiers();
        testOptionalCapabilities();
        std::cout << "Validated 120 action rows and both profiles, with context and capability cases.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
