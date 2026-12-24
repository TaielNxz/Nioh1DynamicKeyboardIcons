#pragma once

#include "assignment/AssignmentResolver.h"

#include <array>
#include <filesystem>
#include <functional>
#include <map>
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

// nullopt preserves the original. A space clears a recognized unassigned row.
std::optional<std::u16string> presentEditorPrompt(
    const EditorPromptRequest& request,
    const InputCapabilities& capabilities = {});

// One instance per editor session. Only the mixed profile has alternatives.
class EditorPromptHistory {
public:
    void enableIcons() noexcept { icons = true; }
    using ReadRow = std::function<std::optional<AssignmentFields>(std::uint32_t)>;
    std::optional<std::u16string> presentRow(const EditorPromptRequest& request,
                                             const ReadRow& read);
    void load(const std::filesystem::path& file);
    bool save(const std::filesystem::path& file);
    std::optional<std::u16string> present(
        const EditorPromptRequest& request, const InputCapabilities& capabilities = {});
private:
    struct Entry {
        AssignmentFields fields;
        bool mouse = false;
    };
    std::map<std::pair<std::uint32_t, std::uint32_t>, Entry> rows;
    bool dirty = false;
    bool icons = false;
};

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
