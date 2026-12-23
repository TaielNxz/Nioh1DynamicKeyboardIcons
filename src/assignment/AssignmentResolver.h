#pragma once

#include <bitset>
#include <cstdint>
#include <optional>

namespace nioh::icons {

inline constexpr std::uint32_t NoKey = 0xFF;
inline constexpr std::uint32_t NoMouse = 0xFFFFFFFF;

enum class Screen { Unknown, AssignmentEditor };

struct ActionContext {
    Screen screen;
    std::uint32_t group;
    std::uint32_t row;
    std::uint32_t profile;
};

struct AssignmentFields {
    std::uint32_t keyboardPrimary[2]{NoKey, NoKey};
    std::uint32_t keyboardRequired[2]{NoKey, NoKey};
    std::uint32_t mouseRequired = NoKey;
    std::uint32_t mouseSelector = NoMouse;
};

// An optional integration can supply individual confirmed capabilities.
// The default represents the original game without any external mod.
struct InputCapabilities {
    std::bitset<255> additionalKeyboardCodes;
    std::bitset<2> additionalMouseButtons; // selectors 9 and 10

    bool supportsKeyboard(std::uint32_t code) const noexcept;
    bool supportsMouse(std::uint32_t selector) const noexcept;
};

enum class PromptShape { Unknown, NoSymbol, SingleSymbol, Composite };
enum class ResolutionStatus {
    Resolved,
    UnknownContext,
    UnknownAction,
    UnknownProfile,
    NoSymbol,
    Unassigned,
    UnsupportedInput
};

struct Binding {
    std::uint32_t primary;
    std::optional<std::uint32_t> requiredKeyboardKey;
};

struct Resolution {
    ResolutionStatus status;
    PromptShape promptShape = PromptShape::Unknown;
    std::optional<Binding> keyboard;
    std::optional<Binding> mouse;
};

// Resolves the six fields for an identified editor row. A compound prompt
// still requires context-specific interpretation before it can be rendered.
Resolution resolveAssignment(const ActionContext& context,
                             const AssignmentFields& fields,
                             const InputCapabilities& capabilities = {}) noexcept;

}
