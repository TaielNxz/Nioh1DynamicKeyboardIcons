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

// Restricts the first text prototype to the documented attack row. An empty
// result tells the editor adapter to keep its original text unchanged.
std::optional<std::u16string> presentEditorPrompt(
    const EditorPromptRequest& request,
    const InputCapabilities& capabilities = {});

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
