#include "EditorDelivery.h"

#include <iostream>

int main() {
    using nioh::icons::editor::resolveEditorDelivery;
    constexpr std::uintptr_t image = 0x140000000;
    constexpr auto symbolCaller = image + 0xBCF219;
    constexpr auto nameCaller = image + 0xBCF1B0;
    constexpr auto weakAttackRow = image + 0x1262E00;
    constexpr auto mediumStanceRow = image + 0x1262F48;

    const auto weak = resolveEditorDelivery(image, symbolCaller, weakAttackRow, 11);
    const auto stance = resolveEditorDelivery(image, symbolCaller, mediumStanceRow, 11);
    if (!weak || weak->group != 0 || weak->row != 0 || weak->assignmentOffset != 0xC84 ||
        !stance || stance->group != 2 || stance->row != 2 || stance->assignmentOffset != 0x11F4 ||
        resolveEditorDelivery(image, nameCaller, weakAttackRow, 11) ||
        resolveEditorDelivery(image, symbolCaller, weakAttackRow, 10) ||
        resolveEditorDelivery(0, symbolCaller, weakAttackRow, 11) ||
        resolveEditorDelivery(image, symbolCaller, weakAttackRow + 1, 11)) {
        std::cerr << "Unexpected editor delivery identity.\n";
        return 1;
    }

    unsigned counts[5]{};
    unsigned nonActions = 0;
    for (auto menu = weakAttackRow; menu < image + 0x1263200; menu += 8) {
        const auto delivery = resolveEditorDelivery(image, symbolCaller, menu, 11);
        if (!delivery) {
            ++nonActions;
        } else if (delivery->group >= 5 || delivery->row != counts[delivery->group]++) {
            std::cerr << "Unexpected action order.\n";
            return 1;
        }
    }
    // The six headings and two padding slots have no assignment records.
    if (nonActions != 8 || counts[0] != 22 || counts[1] != 14 || counts[2] != 19 ||
        counts[3] != 33 || counts[4] != 32 ||
        resolveEditorDelivery(image, symbolCaller, image + 0x1262EF0, 11) ||
        resolveEditorDelivery(image, symbolCaller, image + 0x1262F28, 11) ||
        resolveEditorDelivery(image, symbolCaller, image + 0x1263200, 11)) {
        std::cerr << "Expected exactly 120 action rows and eight non-action slots.\n";
        return 1;
    }

    // Gesture menu state-to-row routing and caption rewriting.
    using nioh::icons::editor::resolveGesturePromptAction;
    using nioh::icons::editor::rewriteGestureCaption;
    const auto modeSwitch = resolveGesturePromptAction(0, 1);
    const auto pickGesture = resolveGesturePromptAction(1, 1);
    const auto swapGesture = resolveGesturePromptAction(1, 0);
    if (!modeSwitch || modeSwitch->group != 4 || modeSwitch->row != 11 ||
        modeSwitch->token != u"^08~TRIANGLE~" ||
        !pickGesture || pickGesture->group != 4 || pickGesture->row != 19 ||
        pickGesture->token != u"^08~SQUARE~" ||
        !swapGesture || swapGesture->group != 4 || swapGesture->row != 27 ||
        swapGesture->token != u"^08~SQUARE~" ||
        resolveGesturePromptAction(0, 0) || resolveGesturePromptAction(2, 1)) {
        std::cerr << "Unexpected gesture menu action routing.\n";
        return 1;
    }

    const auto rewrittenMode = rewriteGestureCaption(
        u"^08~DECIDE~GESTO\n^08~TRIANGLE~Cambiar modo\n^08~GESTURE_MENU~^08~CANCEL~CERRAR",
        modeSwitch->token, u"^00~DII021~");
    if (!rewrittenMode ||
        *rewrittenMode !=
            u"^08~DECIDE~GESTO\n^08~DII021~Cambiar modo\n^08~GESTURE_MENU~^08~CANCEL~CERRAR") {
        std::cerr << "Unexpected rewritten mode-switch gesture caption.\n";
        return 1;
    }

    const auto rewrittenChord = rewriteGestureCaption(
        u"^08~DECIDE~Coger\n^08~SQUARE~GESTO\n^08~CANCEL~Atrás\n^08~GESTURE_MENU~CERRAR",
        pickGesture->token, u"^00~DII038~ + ^00~DII034~");
    if (!rewrittenChord ||
        *rewrittenChord !=
            u"^08~DECIDE~Coger\n^08~DII038~ + ^08~DII034~GESTO\n^08~CANCEL~Atrás\n^08~GESTURE_MENU~CERRAR") {
        std::cerr << "Unexpected rewritten chord gesture caption.\n";
        return 1;
    }

    if (rewriteGestureCaption(u"^08~DECIDE~GESTO\n^08~TRIANGLE~Cambiar modo", u"^08~TRIANGLE~", u" ") ||
        rewriteGestureCaption(u"^08~DECIDE~GESTO\n^08~TRIANGLE~Cambiar modo", u"^08~SQUARE~", u"^00~DII034~")) {
        std::cerr << "Blank or mismatched gesture captions should remain unchanged.\n";
        return 1;
    }

    // Compound ^08~ combat/skill/tutorial prompt disambiguation (hooked at CTextBoxPane::SetText 0x53D5C0).
    static_assert(nioh::icons::editor::textBoxSetTextRva == 0x53D5C0);
    using nioh::icons::editor::rewriteCompoundPrompts;
    const auto iai = rewriteCompoundPrompts(u"MANTENER ^08~STANCE_S~ + ^08~CIRCLE_S~");
    if (!iai || *iai != u"MANTENER ^08~STANCE_S~ + ^08~SHEATHE~") {
        std::cerr << "Expected Iai STANCE_S+CIRCLE_S to rewrite CIRCLE_S to SHEATHE.\n";
        return 1;
    }
    const auto iaiCompact = rewriteCompoundPrompts(u"MANTENER ^08~STANCE_S~+^08~CIRCLE_S~");
    if (!iaiCompact || *iaiCompact != u"MANTENER ^08~STANCE_S~+^08~SHEATHE~") {
        std::cerr << "Expected compact STANCE_S+CIRCLE_S to rewrite CIRCLE_S to SHEATHE.\n";
        return 1;
    }
    const auto heavenLearn = rewriteCompoundPrompts(
        u"^08~LEFT_STICK~^08~UP_ARROW_S~ + ^08~CROSS~ AL FINAL DE UN COMBO");
    if (!heavenLearn || *heavenLearn != u"^08~DII_MOVE_FORWARD~ + ^08~CROSS~ AL FINAL DE UN COMBO") {
        std::cerr << "Expected Heaven Flash learn command to rewrite LEFT_STICK+UP_ARROW_S.\n";
        return 1;
    }
    const auto heavenCustom = rewriteCompoundPrompts(
        u"^08~LEFT_STICK_S~^08~UP_ARROW_S~ + ^08~CROSS_S~ AL FINAL DE UN COMBO");
    if (!heavenCustom || *heavenCustom != u"^08~DII_MOVE_FORWARD~ + ^08~CROSS_S~ AL FINAL DE UN COMBO") {
        std::cerr << "Expected Heaven Flash custom command to rewrite LEFT_STICK_S+UP_ARROW_S.\n";
        return 1;
    }
    const auto stanceTut = rewriteCompoundPrompts(
        u"^08~STANCE~+^08~TRIANGLE~ / ^08~SQUARE~ / ^08~CROSS~ / ^08~CIRCLE~");
    if (!stanceTut ||
        *stanceTut != u"^08~STANCE~+^08~UPPER_STANCE~ / ^08~MIDDLE_STANCE~ / ^08~LOWER_STANCE~ / ^08~SHEATHE~") {
        std::cerr << "Expected STANCE tutorial tokens to rewrite to semantic stance/sheathe names.\n";
        return 1;
    }
    const auto lwAscii = rewriteCompoundPrompts(u"^08~CIRCLE~+^08~HARD_ATTACK~ con el indicador lleno");
    const auto lwSpaced = rewriteCompoundPrompts(u"Pulsa ^08~CIRCLE~ + ^08~HARD_ATTACK~");
    const auto lwFullwidth = rewriteCompoundPrompts(u"^08~CIRCLE~\uFF0B^08~HARD_ATTACK~");
    const auto lwMultiline = rewriteCompoundPrompts(
        u"^08~STANCE~ + ^08~CIRCLE~\n^08~CIRCLE~+^08~HARD_ATTACK~");
    if (!lwAscii || *lwAscii != u"^08~DII_LIVING_WEAPON~ con el indicador lleno" ||
        !lwSpaced || *lwSpaced != u"Pulsa ^08~DII_LIVING_WEAPON~" ||
        !lwFullwidth || *lwFullwidth != u"^08~DII_LIVING_WEAPON~" ||
        !lwMultiline || *lwMultiline != u"^08~STANCE~ + ^08~SHEATHE~\n^08~DII_LIVING_WEAPON~") {
        std::cerr << "Expected Living Weapon CIRCLE+HARD_ATTACK compounds to rewrite.\n";
        return 1;
    }
    if (rewriteCompoundPrompts(u"^08~LEFT_STICK_S~ MEDIO GIRO + ^08~HARD_ATTACK_S~") ||
        rewriteCompoundPrompts(u"MANTÉN ^08~CROSS~ EN PROTECCIÓN") ||
        rewriteCompoundPrompts(u"^00~STANCE~ + ^00~CIRCLE~")) {
        std::cerr << "Half-circle, plain CROSS, and code-0 prompts must remain unchanged.\n";
        return 1;
    }
}
