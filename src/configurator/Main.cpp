#include "assignment/AssignmentResolver.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace nioh::icons;
using ActionId = std::pair<std::uint32_t, std::uint32_t>;

struct Action {
    std::string label;
    AssignmentFields fields;
    std::array<bool, 2> present{};
};

struct Configuration {
    std::map<ActionId, Action> actions;
    std::optional<std::uint32_t> selectedProfile;
};

constexpr std::string_view Help =
    "Usage: Nioh1IconConfigurator [--import FILE] [--set GROUP ROW PROFILE KEY KEY_MOD MOUSE MOUSE_MOD]...\n"
    "Import a decoded controls CSV and/or set an assignment. Import must precede edits.\n"
    "Use decimal or 0x-prefixed codes, or - for an empty binding or modifier.\n"
    "Profile 0 is keyboard only. Profile 1 accepts keyboard and mouse.\n"
    "Writes icon configuration JSON to standard output.\n";

std::uint32_t number(std::string_view value) {
    const bool hex = value.substr(0, 2) == "0x" || value.substr(0, 2) == "0X";
    if (hex) value.remove_prefix(2);
    if (value.empty()) throw std::runtime_error("missing numeric field");
    std::uint32_t result{};
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result, hex ? 16 : 10);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        throw std::runtime_error("expected a decimal or hexadecimal number");
    }
    return result;
}

std::uint32_t keyCode(std::string_view value) {
    const auto code = value == "-" ? NoKey : number(value);
    if (code == 0 || code > NoKey) throw std::runtime_error("keyboard code out of range");
    return code;
}

std::uint32_t mouseCode(std::string_view value) {
    const auto code = value == "-" ? NoMouse : number(value);
    if (code > 10 && code != NoMouse) throw std::runtime_error("mouse selector out of range");
    return code;
}

void validateContext(ActionId id, std::uint32_t profile) {
    const auto result = resolveAssignment({Screen::AssignmentEditor, id.first, id.second, profile}, {});
    if (result.status == ResolutionStatus::UnknownAction) throw std::runtime_error("unknown action row");
    if (result.status == ResolutionStatus::UnknownProfile) throw std::runtime_error("unknown profile");
}

std::vector<std::string> csvFields(std::string_view line) {
    std::vector<std::string> fields(1);
    bool quoted = false;
    bool closed = false;
    for (std::size_t index = 0; index < line.size(); ++index) {
        const char character = line[index];
        if (quoted && character == '"') {
            if (index + 1 < line.size() && line[index + 1] == '"') {
                fields.back() += '"';
                ++index;
            } else {
                quoted = false;
                closed = true;
            }
        } else if (!quoted && character == ',') {
            fields.emplace_back();
            closed = false;
        } else if (closed) {
            throw std::runtime_error("unexpected character after a quoted CSV field");
        } else if (!quoted && character == '"') {
            if (!fields.back().empty()) throw std::runtime_error("unexpected quote in CSV field");
            quoted = true;
        } else {
            fields.back() += character;
        }
    }
    if (quoted) throw std::runtime_error("unterminated quoted CSV field");
    return fields;
}

bool readLine(std::istream& input, std::string& line) {
    if (!std::getline(input, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

Configuration importCsv(const std::filesystem::path& path) {
    constexpr std::string_view header =
        "grupo,fila,etiqueta,perfil_guardado,tecla0,tecla1,adicional0,adicional1,adicional_mouse,mouse";
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("could not open the input CSV");
    std::string line;
    readLine(file, line);
    if (line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0, 3);
    if (line != header) throw std::runtime_error("unexpected controls CSV header");

    Configuration config;
    std::size_t lineNumber = 1;
    while (readLine(file, line)) {
        ++lineNumber;
        if (line.empty()) continue;
        try {
            const auto columns = csvFields(line);
            if (columns.size() != 10) throw std::runtime_error("expected ten fields");
            const ActionId id{number(columns[0]), number(columns[1])};
            const auto profile = number(columns[3]);
            validateContext(id, profile);
            if (config.selectedProfile && *config.selectedProfile != profile) {
                throw std::runtime_error("inconsistent selected profile");
            }
            const AssignmentFields fields{{keyCode(columns[4]), keyCode(columns[5])},
                {keyCode(columns[6]), keyCode(columns[7])}, keyCode(columns[8]), mouseCode(columns[9])};
            if (!config.actions.emplace(id, Action{columns[2], fields, {true, true}}).second) {
                throw std::runtime_error("duplicate action row");
            }
            config.selectedProfile = profile;
        } catch (const std::runtime_error& error) {
            throw std::runtime_error("CSV line " + std::to_string(lineNumber) + ": " + error.what());
        }
    }
    if (file.bad()) throw std::runtime_error("failed to read the input CSV");
    if (config.actions.empty()) throw std::runtime_error("no assignment rows in the input CSV");
    return config;
}

void setAssignment(Configuration& config, const std::array<std::string, 7>& values) {
    const ActionId id{number(values[0]), number(values[1])};
    const auto profile = number(values[2]);
    validateContext(id, profile);
    const auto key = keyCode(values[3]);
    const auto keyModifier = keyCode(values[4]);
    const auto mouse = mouseCode(values[5]);
    const auto mouseModifier = keyCode(values[6]);
    if (profile == 0 && mouse != NoMouse) throw std::runtime_error("profile 0 has no mouse bindings");
    if ((key == NoKey && keyModifier != NoKey) || (mouse == NoMouse && mouseModifier != NoKey)) {
        throw std::runtime_error("a modifier requires a primary binding");
    }
    auto& action = config.actions[id];
    action.fields.keyboardPrimary[profile] = key;
    action.fields.keyboardRequired[profile] = keyModifier;
    if (profile == 1) {
        action.fields.mouseSelector = mouse;
        action.fields.mouseRequired = mouseModifier;
    }
    action.present[profile] = true;
}

std::string hexByte(unsigned value) {
    constexpr std::string_view digits = "0123456789abcdef";
    return {digits[(value >> 4) & 15], digits[value & 15]};
}

void writeString(std::ostream& output, std::string_view value) {
    output << '"';
    for (const unsigned char character : value) {
        if (character == '"' || character == '\\') output << '\\';
        if (character < 32) {
            output << "\\u00" << hexByte(character);
        } else {
            output << static_cast<char>(character);
        }
    }
    output << '"';
}

void writeBinding(std::ostream& output, bool mouse, std::uint32_t code, std::uint32_t modifier) {
    if (code == (mouse ? NoMouse : NoKey)) {
        output << "null";
        return;
    }
    const InputCapabilities vanilla;
    const bool supported = mouse ? vanilla.supportsMouse(code) : vanilla.supportsKeyboard(code);
    const bool extended = !supported || (modifier != NoKey && !vanilla.supportsKeyboard(modifier));
    output << "{\"code\":" << code << ",\"modifier\":";
    if (modifier == NoKey) output << "null";
    else output << modifier;
    output << ",\"icon\":\"" << (mouse ? "mouse-" : "key-") << hexByte(code)
           << "\",\"requiresExtendedInput\":" << (extended ? "true" : "false") << "}";
}

void exportConfig(std::ostream& output, const Configuration& config) {
    output << "{\n  \"schemaVersion\":1,\n  \"selectedProfile\":";
    if (config.selectedProfile) output << *config.selectedProfile;
    else output << "null";
    output << ",\n  \"actions\":[";
    bool first = true;
    for (const auto& [id, action] : config.actions) {
        for (std::uint32_t profile = 0; profile < action.present.size(); ++profile) {
            if (!action.present[profile]) continue;
            output << (first ? "\n" : ",\n") << "    {\"group\":" << id.first
                   << ",\"row\":" << id.second << ",\"profile\":" << profile << ",\"label\":";
            if (action.label.empty()) output << "null";
            else writeString(output, action.label);
            output << ",\"keyboard\":";
            writeBinding(output, false, action.fields.keyboardPrimary[profile],
                         action.fields.keyboardRequired[profile]);
            output << ",\"mouse\":";
            writeBinding(output, true, profile == 1 ? action.fields.mouseSelector : NoMouse,
                         action.fields.mouseRequired);
            output << '}';
            first = false;
        }
    }
    output << "\n  ]\n}\n";
}

}

#ifdef _MSC_VER
int wmain(int argc, wchar_t** argv) {
    const auto argument = [argv](int index) { return std::filesystem::path(argv[index]).u8string(); };
#else
int main(int argc, char** argv) {
    const auto argument = [argv](int index) { return std::string(argv[index]); };
#endif
    try {
        if (argc == 2 && argument(1) == "--help") {
            std::cout << Help;
            return 0;
        }
        Configuration config;
        int index = 1;
        if (argc > 2 && argument(index) == "--import") {
            config = importCsv(std::filesystem::path(argv[index + 1]));
            index += 2;
        }
        while (index < argc) {
            if (argument(index) != "--set" || argc - index < 8) {
                throw std::runtime_error("expected --import FILE or --set with seven fields");
            }
            std::array<std::string, 7> values;
            for (auto& value : values) value = argument(++index);
            setAssignment(config, values);
            ++index;
        }
        if (config.actions.empty()) throw std::runtime_error("provide an input CSV or a manual assignment");
        exportConfig(std::cout, config);
        if (!std::cout) throw std::runtime_error("failed to write the icon configuration");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Nioh1IconConfigurator: " << error.what() << '\n';
        return 1;
    }
}
