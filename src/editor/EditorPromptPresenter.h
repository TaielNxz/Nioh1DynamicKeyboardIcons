#pragma once

#include "assignment/AssignmentResolver.h"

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

}
