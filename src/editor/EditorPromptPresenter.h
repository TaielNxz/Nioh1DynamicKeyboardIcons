#pragma once

#include "assignment/AssignmentResolver.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace nioh::icons {

struct EditorPromptRequest {
    ActionContext context;
    std::uint32_t control;
    std::u16string_view originalPrompt;
    AssignmentFields fields;
};

// An empty result keeps the original text for an unrecognized or unassigned row.
std::optional<std::u16string> presentEditorPrompt(
    const EditorPromptRequest& request,
    const InputCapabilities& capabilities = {});

inline AssignmentFields decodeEditorAssignment(
    const std::array<std::uint32_t, 6>& record) noexcept {
    const auto& [keyboard0, keyboard1, keyboardModifier0, keyboardModifier1, mouseModifier, mouse] = record;
    return {{keyboard0, keyboard1}, {keyboardModifier0, keyboardModifier1}, mouseModifier, mouse};
}

// Use the key of the action being drawn, from the editor's menu record.
// The assignment record follows the live settings table's six-field order.
struct EditorActionPromptRequest {
    std::uint32_t actionKey;
    std::uint32_t profile;
    std::uint32_t control;
    std::u16string_view originalPrompt;
    std::array<std::uint32_t, 6> assignmentRecord;
};

std::optional<std::u16string> presentEditorActionPrompt(
    const EditorActionPromptRequest& request,
    const InputCapabilities& capabilities = {});

}
