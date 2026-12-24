#include "DiagnosticReport.h"

#include "editor/EditorPromptPresenter.h"

#include <ostream>
#include <string>

namespace nioh::icons {

namespace {

std::string reportLabel(const std::optional<std::u16string>& text) {
    if (!text) return "original";
    std::string result;
    for (const char16_t character : *text) {
        result += character <= 0x7F ? static_cast<char>(character) : '?';
    }
    return result;
}

bool checkFixture(std::ostream& output, const char* name,
                  const EditorPromptRequest& request,
                  std::optional<std::u16string_view> expected) {
    const auto actual = presentEditorPrompt(request);
    const bool passed = expected ? actual && *actual == *expected : !actual;
    output << name << ": " << reportLabel(actual)
           << (passed ? " [PASS]\n" : " [FAIL]\n");
    return passed;
}

}

bool writeDiagnosticFixtures(std::ostream& output) {
    output << "Fixture data only; live editor state is not observed.\n";

    EditorPromptRequest request{{Screen::AssignmentEditor, 0, 0, 0}, 11,
        u"^00~SQUARE~", {{0x24, NoKey}, {NoKey, NoKey}, NoKey, 4}};
    bool passed = checkFixture(output, "captured keyboard profile", request, u"J");

    request.context.profile = 1;
    passed &= checkFixture(output, "captured keyboard/mouse profile", request, u"LMB");

    request.fields.keyboardPrimary[1] = 0x39;
    request.fields.mouseSelector = NoMouse;
    passed &= checkFixture(output, "reassigned attack", request, u"Space");

    request.context.group = 2;
    request.context.row = 2;
    passed &= checkFixture(output, "another SQUARE action", request, std::nullopt);

    output << "Fixture result: " << (passed ? "PASS\n" : "FAIL\n");
    return passed && static_cast<bool>(output);
}

}
