#include "EditorPromptPresenter.h"
#include "EditorAtlas.h"

#include <algorithm>
#include <fstream>
#include <iterator>

namespace nioh::icons {

namespace {

// Numbered variants in acciones.csv. Rows are local to their editor section.
// A new heading can repeat a name without sharing its assignments.
struct Family {
    std::uint32_t group;
    std::array<int, 4> members;
    constexpr Family(std::uint32_t g, int a, int b, int c = -1, int d = -1)
        : group(g), members{a, b, c, d} {}
};
constexpr Family families[] = {
    {0,3,4}, {0,5,6}, {0,16,17},
    {1,3,5}, {1,4,6}, {1,8,9},
    {2,1,12}, {2,2,13}, {2,3,4,5,14}, {2,6,15}, {2,7,8,16},
    {2,9,10,17}, {2,11,18},
    {3,0,1,2}, {3,3,4,5}, {3,8,12}, {3,9,13}, {3,10,14}, {3,11,15},
    {3,29,30}, {3,31,32},
    {4,0,4}, {4,1,5}, {4,2,6}, {4,3,7}, {4,8,9,10}, {4,12,13,14},
    {4,16,17,18}, {4,20,21,22}, {4,24,25,26}, {4,28,29,30}
};

struct KeyLabel {
    std::uint32_t code;
    std::u16string_view text;
};

// Plain labels for the original editor catalog and the verified Grave
// extension. The assignment resolver still controls whether a code is usable.
constexpr KeyLabel keyboardLabels[] = {
    {0x01, u"Esc"}, {0x02, u"1"}, {0x03, u"2"}, {0x04, u"3"},
    {0x05, u"4"}, {0x06, u"5"}, {0x07, u"6"}, {0x08, u"7"},
    {0x09, u"8"}, {0x0A, u"9"}, {0x0B, u"0"}, {0x0C, u"-"},
    {0x0E, u"Backspace"}, {0x0F, u"Tab"}, {0x10, u"Q"}, {0x11, u"W"},
    {0x12, u"E"}, {0x13, u"R"}, {0x14, u"T"}, {0x15, u"Y"},
    {0x16, u"U"}, {0x17, u"I"}, {0x18, u"O"}, {0x19, u"P"},
    {0x1A, u"["}, {0x1B, u"]"}, {0x1C, u"Enter"}, {0x1D, u"Left Ctrl"},
    {0x1E, u"A"}, {0x1F, u"S"}, {0x20, u"D"}, {0x21, u"F"},
    {0x22, u"G"}, {0x23, u"H"}, {0x24, u"J"}, {0x25, u"K"},
    {0x26, u"L"}, {0x27, u";"}, {0x29, u"Grave"}, {0x2A, u"Left Shift"},
    {0x2B, u"Backslash"}, {0x2C, u"Z"}, {0x2D, u"X"}, {0x2E, u"C"},
    {0x2F, u"V"}, {0x30, u"B"}, {0x31, u"N"}, {0x32, u"M"},
    {0x33, u","}, {0x34, u"."}, {0x35, u"Slash"}, {0x36, u"Right Shift"},
    {0x38, u"Left Alt"}, {0x39, u"Space"}, {0x47, u"Num 7"}, {0x48, u"Num 8"},
    {0x49, u"Num 9"}, {0x4B, u"Num 4"}, {0x4C, u"Num 5"}, {0x4D, u"Num 6"},
    {0x4F, u"Num 1"}, {0x50, u"Num 2"}, {0x51, u"Num 3"}, {0x52, u"Num 0"},
    {0x53, u"Num Decimal"}, {0x56, u"OEM 102"}, {0x90, u"Caret"}, {0x91, u"@"},
    {0x92, u":"}, {0x9D, u"Right Ctrl"}, {0xB8, u"Right Alt"}, {0xC7, u"Home"},
    {0xC8, u"Up"}, {0xC9, u"Page Up"}, {0xCB, u"Left"}, {0xCD, u"Right"},
    {0xCF, u"End"}, {0xD0, u"Down"}, {0xD1, u"Page Down"}, {0xD2, u"Insert"},
    {0xD3, u"Delete"}
};

std::u16string_view keyboardLabel(std::uint32_t code) noexcept {
    const auto match = std::lower_bound(
        std::begin(keyboardLabels), std::end(keyboardLabels), code,
        [](const KeyLabel& label, std::uint32_t value) { return label.code < value; });
    return match != std::end(keyboardLabels) && match->code == code
        ? match->text : std::u16string_view{};
}

std::u16string_view mouseLabel(std::uint32_t selector) noexcept {
    switch (selector) {
    case 0: return u"Mouse Up";
    case 1: return u"Mouse Down";
    case 2: return u"Mouse Left";
    case 3: return u"Mouse Right";
    case 4: return u"LMB";
    case 5: return u"RMB";
    case 6: return u"MMB";
    case 7: return u"Wheel Up";
    case 8: return u"Wheel Down";
    case 9: return u"Mouse X1";
    case 10: return u"Mouse X2";
    default: return {};
    }
}

struct PromptDecoration {
    bool continuation;
    std::u16string_view qualifier;
};

void skipSpaces(std::u16string_view& text) noexcept {
    while (!text.empty() && text.front() == u' ') text.remove_prefix(1);
}

std::optional<PromptDecoration> parseOriginalPrompt(std::u16string_view text) noexcept {
    skipSpaces(text);
    const bool continuation = !text.empty() && text.front() == u'+';
    if (continuation) text.remove_prefix(1);
    constexpr std::u16string_view prefix = u"^00~";
    for (;;) {
        skipSpaces(text);
        if (text.substr(0, prefix.size()) != prefix) return std::nullopt;
        text.remove_prefix(prefix.size());
        const auto end = text.find(u'~');
        if (end == std::u16string_view::npos || end == 0 ||
            !std::all_of(text.begin(), text.begin() + end, [](char16_t c) {
                return (c >= u'A' && c <= u'Z') || (c >= u'0' && c <= u'9') || c == u'_';
            })) return std::nullopt;
        text.remove_prefix(end + 1);
        skipSpaces(text);
        if (text.empty() || text.front() != u'+') break;
        text.remove_prefix(1);
    }
    while (!text.empty() && text.back() == u' ') text.remove_suffix(1);
    if (!text.empty()) {
        const bool parenthetical = (text.front() == u'(' && text.back() == u')') ||
            (text.front() == u'（' && text.back() == u'）');
        if (!parenthetical || text.find_first_of(u"^~") != std::u16string_view::npos) {
            return std::nullopt;
        }
    }
    return PromptDecoration{continuation, text};
}

bool appendBinding(std::u16string& text, const Binding& binding,
                   std::u16string_view primaryLabel) {
    if (primaryLabel.empty()) return false;

    std::u16string_view requiredLabel;
    if (binding.requiredKeyboardKey) {
        requiredLabel = keyboardLabel(*binding.requiredKeyboardKey);
        if (requiredLabel.empty()) return false;
    }

    if (!requiredLabel.empty()) {
        text += requiredLabel;
        text += u" + ";
    }
    text += primaryLabel;
    return true;
}

}

std::optional<std::u16string> presentEditorPrompt(
    const EditorPromptRequest& request, const InputCapabilities& capabilities) {
    return EditorPromptHistory{}.present(request, capabilities);
}

std::optional<std::u16string> EditorPromptHistory::presentRow(
    const EditorPromptRequest& request, const ReadRow& read) {
    const auto local = present(request);
    if (local != u" ") return local;
    const auto& context = request.context;
    for (const auto& family : families) {
        const auto& members = family.members;
        if (family.group != context.group ||
            std::find(members.begin(), members.end(), static_cast<int>(context.row)) == members.end())
            continue;
        for (int member : members) {
            if (member < 0 || static_cast<unsigned>(member) == context.row) continue;
            auto sibling = request;
            sibling.context.row = static_cast<std::uint32_t>(member);
            const auto fields = read(sibling.context.row);
            if (!fields) continue;
            sibling.fields = *fields;
            const auto label = present(sibling);
            if (label && *label != u" ") return label;
        }
        break;
    }
    return local;
}

// Only mixed rows need a preference. Stored values are comparison baselines,
// never the source of displayed labels or writes to the game's settings.
void EditorPromptHistory::load(const std::filesystem::path& file) {
    std::ifstream input(file, std::ios::binary);
    std::string header;
    if (!(input >> header) || header != "NiohIcons-v1") return;
    decltype(rows) loaded;
    while (input >> std::ws && !input.eof()) {
        std::uint32_t group{}, row{};
        Entry entry{};
        auto& fields = entry.fields;
        if (!(input >> group >> row >> fields.keyboardPrimary[1] >> fields.keyboardRequired[1]
                    >> fields.mouseSelector >> fields.mouseRequired >> entry.mouse)) return;
        const auto resolved = resolveAssignment({Screen::AssignmentEditor, group, row, 1}, fields,
                                                icons ? atlas::supported() : InputCapabilities{});
        if (!resolved.keyboard || !resolved.mouse ||
            !loaded.emplace(std::make_pair(group, row), entry).second) return;
    }
    if (!input.eof() || input.bad()) return;
    rows.swap(loaded);
    dirty = false;
}

bool EditorPromptHistory::save(const std::filesystem::path& file) {
    if (!dirty) return true;
    auto temp = file;
    temp += ".tmp";
    std::ofstream output(temp, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    output << "NiohIcons-v1\n";
    for (const auto& [row, entry] : rows) {
        const auto& f = entry.fields;
        if (f.keyboardPrimary[1] == NoKey || f.mouseSelector == NoMouse) continue;
        output << row.first << ' ' << row.second << ' ' << f.keyboardPrimary[1] << ' '
               << f.keyboardRequired[1] << ' ' << f.mouseSelector << ' ' << f.mouseRequired
               << ' ' << entry.mouse << '\n';
    }
    output.close();
    if (!output) return false;
    std::error_code error;
    std::filesystem::rename(temp, file, error);
    if (error) return false;
    dirty = false;
    return true;
}

std::optional<std::u16string> EditorPromptHistory::present(
    const EditorPromptRequest& request, const InputCapabilities& capabilities) {
    if (request.control != 11) return std::nullopt;
    const auto decoration = parseOriginalPrompt(request.originalPrompt);
    if (!decoration) return std::nullopt;

    const auto resolution = resolveAssignment(request.context, request.fields,
                                              icons ? atlas::supported() : capabilities);
    const auto row = std::make_pair(request.context.group, request.context.row);
    if (resolution.status == ResolutionStatus::Unassigned) {
        if (request.context.profile == 1 && rows.erase(row)) dirty = true;
        // Keep a nonzero text length even when clearing a recycled control.
        return u" ";
    }
    if (resolution.status != ResolutionStatus::Resolved) return std::nullopt;

    std::u16string keyboard, mouse;
    if (!icons && resolution.keyboard &&
        !appendBinding(keyboard, *resolution.keyboard, keyboardLabel(resolution.keyboard->primary))) {
        return std::nullopt;
    }
    if (!icons && resolution.mouse &&
        !appendBinding(mouse, *resolution.mouse, mouseLabel(resolution.mouse->primary))) {
        return std::nullopt;
    }
    bool useMouse = !resolution.keyboard;
    if (request.context.profile == 1) {
        const auto& current = request.fields;
        auto& previous = rows[row];
        const bool wasMixed = previous.fields.keyboardPrimary[1] != NoKey &&
                              previous.fields.mouseSelector != NoMouse;
        if (resolution.keyboard && resolution.mouse) {
            const auto& old = previous.fields;
            const bool keyChanged = current.keyboardPrimary[1] != old.keyboardPrimary[1] ||
                current.keyboardRequired[1] != old.keyboardRequired[1];
            const bool mouseChanged = current.mouseSelector != old.mouseSelector ||
                current.mouseRequired != old.mouseRequired;
            // No ordering evidence on first sight or after a simultaneous reset.
            useMouse = keyChanged == mouseChanged ? previous.mouse : mouseChanged;
            if (keyChanged || mouseChanged) dirty = true;
        } else if (wasMixed) {
            dirty = true;
        }
        previous = {current, useMouse};
    }
    auto text = useMouse ? std::move(mouse) : std::move(keyboard);
    if (icons) {
        const auto& binding = useMouse ? *resolution.mouse : *resolution.keyboard;
        if (binding.requiredKeyboardKey)
            text = atlas::symbol(*binding.requiredKeyboardKey, false) + u" + ";
        text += atlas::symbol(binding.primary, useMouse);
    }
    if (decoration->continuation) text.insert(0, u"+ ");
    if (!decoration->qualifier.empty()) {
        text += u' ';
        text += decoration->qualifier;
    }
    return text;
}

std::optional<std::u16string> presentEditorActionPrompt(
    const EditorActionPromptRequest& request, const InputCapabilities& capabilities) {
    constexpr std::uint32_t weakAttackActionKey = 0x46CC4F8;
    if (request.actionKey != weakAttackActionKey || request.originalPrompt != u"^00~SQUARE~") {
        return std::nullopt;
    }

    return presentEditorPrompt(
        {{Screen::AssignmentEditor, 0, 0, request.profile},
         request.control, request.originalPrompt, decodeEditorAssignment(request.assignmentRecord)},
        capabilities);
}

}
