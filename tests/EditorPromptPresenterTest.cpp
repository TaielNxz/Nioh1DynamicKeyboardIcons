#include "editor/EditorPromptPresenter.h"
#include "editor/EditorAtlas.h"
#include "editor/InterfaceIcons.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace nioh::icons;

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

EditorPromptRequest attackPrompt() {
    return {{Screen::AssignmentEditor, 0, 0, 1}, 11, u"^00~SQUARE~",
            {{0x24, NoKey}, {NoKey, NoKey}, NoKey, 4}};
}

void expectText(const EditorPromptRequest& request,
                std::u16string_view expected,
                const InputCapabilities& capabilities = {}) {
    const auto result = presentEditorPrompt(request, capabilities);
    require(result.has_value(), "Expected a replacement prompt");
    require(*result == expected, "Incorrect replacement prompt");
}

void testCapturedBindingAndReassignment() {
    auto request = attackPrompt();
    expectText(request, u"LMB");
    request.context.profile = 0;
    expectText(request, u"J");
    request.context.profile = 1;
    request.fields.keyboardPrimary[1] = 0x39;
    request.fields.mouseSelector = NoMouse;
    expectText(request, u"Space");
    request.fields = {};
    expectText(request, u" ");
}

void testActionKeyWithLiveSnapshots() {
    EditorActionPromptRequest request{0x46CC4F8, 1, 11, u"^00~SQUARE~",
        {0x24, NoKey, NoKey, NoKey, NoKey, 4}};
    require(presentEditorActionPrompt(request) == u"LMB", "Incorrect initial Weak Attack prompt");

    // The live editor added J while leaving the mouse slot intact.
    request.assignmentRecord[1] = 0x24;
    require(presentEditorActionPrompt(request) == u"J", "Incorrect reassigned Weak Attack prompt");

    request.actionKey = 0x4418DD7;
    request.assignmentRecord = {0x24, NoKey, NoKey, NoKey, NoKey, 6};
    require(!presentEditorActionPrompt(request), "Medium Stance must retain its original prompt");

    request.actionKey = 0x46CC4F8;
    request.control = 10;
    require(!presentEditorActionPrompt(request), "Keep the Weak Attack action name unchanged");
}

void testIndependentAlternatives() {
    auto request = attackPrompt();
    request.fields.keyboardPrimary[1] = 0x24;
    request.fields.keyboardRequired[1] = 0x1D;
    request.fields.mouseSelector = 6;
    request.fields.mouseRequired = 0x2A;
    expectText(request, u"Left Ctrl + J");
    request.fields.mouseSelector = NoMouse;
    expectText(request, u"Left Ctrl + J");
    request.fields.keyboardRequired[1] = NoKey;
    expectText(request, u"J");
}

void testLastAssignment() {
    EditorPromptHistory history;
    auto request = attackPrompt();
    const auto check = [&](std::u16string_view expected) {
        require(history.present(request) == expected, "Incorrect last assignment");
    };
    check(u"LMB");
    request.fields.keyboardPrimary[1] = 0x24;
    check(u"J");
    request.fields.mouseSelector = 5;
    check(u"RMB");
    request.context.row = 1;
    check(u"J");
    request.context.row = 0;
    request.context.profile = 0;
    check(u"J");
    request.context.profile = 1;
    check(u"RMB");
    request.fields.keyboardRequired[1] = 0x1D;
    check(u"Left Ctrl + J");
    request.fields.mouseRequired = 0x2A;
    check(u"Left Shift + RMB");
    request.fields.mouseSelector = NoMouse;
    check(u"Left Ctrl + J");
    request.fields = {};
    check(u" ");
    request.fields.mouseSelector = 5;
    check(u"RMB");
    request.fields.keyboardPrimary[1] = 0x24;
    check(u"J");
    request.fields.keyboardPrimary[1] = NoKey;
    check(u"RMB");
}

void testPersistentVariants() {
    const auto directory = std::filesystem::temp_directory_path() /
        ("nioh-icons-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    require(std::filesystem::create_directory(directory), "Could not isolate history test");
    const auto file = directory / "EditorIconHistory.txt";
    auto request = attackPrompt();
    request.context.row = 3;
    request.originalPrompt = u"^00~CROSS~";
    request.fields.keyboardPrimary[1] = 0x24;
    {
        EditorPromptHistory history;
        history.load(file);
        require(history.present(request) == u"J", "Initial keyboard choice");
        request.fields.mouseSelector = 5;
        require(history.present(request) == u"RMB", "Mouse reassignment");
        require(!history.save(directory / "missing" / "history"), "Missing directory");
        require(history.present(request) == u"RMB", "Keep preference after write failure");
        require(history.save(file), "Save mixed preference");
    }
    EditorPromptHistory restored;
    restored.load(file);
    require(restored.present(request) == u"RMB", "Restart must retain the mouse choice");
    auto second = request;
    second.context.row = 4;
    second.fields = {};
    auto read = [&](std::uint32_t row) -> std::optional<AssignmentFields> {
        if (row == 3) return request.fields;
        if (row == 4) return second.fields;
        throw std::runtime_error("Unexpected sibling");
    };
    require(restored.presentRow(second, read) == u"RMB", "Empty Dodge (2) mirrors Dodge");
    second.fields.keyboardPrimary[1] = 0x39;
    require(restored.presentRow(second, read) == u"Space", "Local assignment takes priority");
    request.fields = {};
    require(restored.presentRow(request, read) == u"Space", "Reverse fallback");
    second.fields = {};
    require(restored.presentRow(request, read) == u" ", "Empty family stays blank");
    require(restored.save(file), "Save cleared preference");
    EditorPromptHistory cleared;
    cleared.load(file);
    request.fields = {{NoKey, 0x24}, {NoKey, NoKey}, NoKey, 5};
    require(cleared.present(request) == u"J", "Removed preference must not return");
    std::ofstream(file) << "NiohIcons-v1\n0 3 36 255 5 255 1\n0 4";
    EditorPromptHistory invalid;
    invalid.load(file);
    require(invalid.present(request) == u"J", "Ignore incomplete file");
    std::filesystem::remove(file);
    std::filesystem::remove(directory);
}

void testAtlasBindings() {
    for (unsigned i = 0; i < 155; ++i) {
        const bool mouse = i >= atlas::keys.size();
        const auto symbol = atlas::symbol(mouse ? i - 144 : atlas::keys[i], mouse);
        require(symbol.size() == 11 && atlas::decode(symbol.substr(4, 6)) == static_cast<int>(i),
                "Each assignment must encode its own tile");
        const auto uv = atlas::quad(i);
        require(uv[0] == 8 + 2 * (i % 16) && uv[1] == 8 + 2 * (i / 16) &&
                uv[2] == uv[0] + 1 && uv[3] == uv[1] && uv[4] == uv[0] &&
                uv[5] == uv[1] + 1 && uv[6] == uv[2] && uv[7] == uv[5], "Invalid tile UVs");
    }
    for (auto other : {u"SQUARE", u"DII15", u"DII155", u"DII0X1", u"DII0000"})
        require(atlas::decode(other) < 0, "Invalid or ordinary markup must pass through");
    EditorPromptHistory history;
    history.enableIcons();
    auto request = attackPrompt();
    require(history.present(request) == u"^00~DII148~", "Left click atlas tile");
    request.fields.keyboardPrimary[1] = 0x24;
    require(history.present(request) == u"^00~DII034~", "Keyboard reassignment tile");
    request.fields.mouseSelector = 9;
    require(history.present(request) == u"^00~DII153~", "X1 reassignment tile");
    request.fields.mouseSelector = 10;
    request.fields.mouseRequired = 0x1D;
    require(history.present(request) == u"^00~DII027~ + ^00~DII154~", "Modified X2");
    request.fields = {};
    require(history.present(request) == u" ", "Blank graphical row");
    request.context.row = 4;
    require(history.presentRow(request, [](std::uint32_t row) {
        require(row == 3, "Dodge sibling");
        return AssignmentFields{{NoKey, 0x3B}, {NoKey, NoKey}, NoKey, NoMouse};
    }) == u"^00~DII085~", "Extended F1 sibling");
    request.originalPrompt = u"+ ^00~CROSS~ (Lightly)";
    request.fields.mouseSelector = 0;
    require(history.present(request) == u"+ ^00~DII144~ (Lightly)", "Keep decorations");
    request.fields.mouseSelector = 11;
    require(!history.present(request), "Unsupported selector should fall back");
}

void testContextGuards() {
    const auto original = attackPrompt();
    auto request = original;
    request.control = 10;
    require(!presentEditorPrompt(request), "Must not replace the action name");
    request = original;
    request.context.row = 40;
    require(!presentEditorPrompt(request), "Unknown action must keep the original");
    request = original;
    request.context.group = 1;
    request.context.row = 13;
    require(!presentEditorPrompt(request), "A row without a symbol must remain unchanged");
    request = original;
    request.context.screen = Screen::Unknown;
    require(!presentEditorPrompt(request), "Unknown screen must keep the original");
    request = original;
    request.context.profile = 2;
    require(!presentEditorPrompt(request), "Unknown profile must keep the original");
    request = original;
    request.originalPrompt = u"^00~SQUARE";
    require(!presentEditorPrompt(request), "Malformed symbol must keep the original");
    request = original;
    request.originalPrompt = u"";
    require(!presentEditorPrompt(request), "Absent symbol must keep the original");
}

void testAdditionalActions() {
    auto request = attackPrompt();
    request.context.row = 1;
    request.originalPrompt = u"^00~TRIANGLE~";
    request.fields = {{0x17, NoKey}, {NoKey, NoKey}, NoKey, 5};
    expectText(request, u"RMB");
    request.context.profile = 0;
    expectText(request, u"I");

    request.context = {Screen::AssignmentEditor, 2, 2, 1};
    request.originalPrompt = u" + ^00~SQUARE~";
    request.fields = {{0x24, NoKey}, {NoKey, NoKey}, NoKey, 6};
    expectText(request, u"+ MMB");

    request.context = {Screen::AssignmentEditor, 0, 19, 1};
    request.originalPrompt = u"^00~TRIANGLE~+^00~CIRCLE~";
    request.fields = {{NoKey, 0x24}, {NoKey, 0x1D}, NoKey, NoMouse};
    expectText(request, u"Left Ctrl + J");

    request.context.row = 11;
    request.originalPrompt = u"^00~LEFT_STICK~ (Lightly)";
    expectText(request, u"Left Ctrl + J (Lightly)");
    request.originalPrompt = u"^00~LEFT_STICK~ injected";
    require(!presentEditorPrompt(request), "An unsupported suffix must remain unchanged");

    request.context = {Screen::AssignmentEditor, 1, 1, 1};
    request.originalPrompt = u"^00~RIGHT_STICK_U~";
    request.fields = {{NoKey, NoKey}, {NoKey, NoKey}, NoKey, 0};
    expectText(request, u"Mouse Up");
}

void testVanillaInputLabels() {
    auto request = attackPrompt();
    request.fields.mouseSelector = NoMouse;
    InputCapabilities capabilities;
    for (std::uint32_t code = 0; code < NoKey; ++code) {
        request.fields.keyboardPrimary[1] = code;
        const auto result = presentEditorPrompt(request);
        require(result.has_value() == capabilities.supportsKeyboard(code),
                "Keyboard label coverage differs from the vanilla resolver");
        if (result) {
            require(!result->empty(), "Vanilla key label must not be empty");
            require(result->find(u'^') == std::u16string::npos &&
                    result->find(u'~') == std::u16string::npos,
                    "Key label must not introduce control-symbol markup");
        }
    }

    request.fields.keyboardPrimary[1] = NoKey;
    constexpr std::u16string_view expected[]{u"LMB", u"RMB", u"MMB", u"Wheel Up", u"Wheel Down"};
    for (std::uint32_t selector = 4; selector <= 8; ++selector) {
        request.fields.mouseSelector = selector;
        expectText(request, expected[selector - 4]);
    }
}

void testOptionalExtensions() {
    auto request = attackPrompt();
    request.fields.keyboardPrimary[1] = 0x29;
    request.fields.mouseSelector = 9;
    require(!presentEditorPrompt(request), "Extended inputs must be unavailable by default");

    InputCapabilities capabilities;
    capabilities.additionalKeyboardCodes.set(0x29);
    require(!presentEditorPrompt(request, capabilities), "An unsupported alternative must keep the original");
    capabilities.additionalMouseButtons.set(0);
    expectText(request, u"Grave", capabilities);

    request.fields.mouseSelector = 10;
    require(!presentEditorPrompt(request, capabilities), "Mouse X2 must require its own capability");
    capabilities.additionalMouseButtons.set(1);
    expectText(request, u"Grave", capabilities);

    request.fields.keyboardPrimary[1] = 0x80;
    capabilities.additionalKeyboardCodes.set(0x80);
    require(!presentEditorPrompt(request, capabilities), "A confirmed code without a label must keep the original");
}

}

void testInterfaceIcons() {
    EditorPromptHistory history;
    history.enableIcons();
    auto mixed = attackPrompt().fields;
    mixed.keyboardPrimary[1] = 0x24;
    auto fields = mixed;
    fields.keyboardPrimary[1] = 0x21;
    auto key = [](std::uint32_t k1, std::uint32_t k0 = NoKey) {
        AssignmentFields f{};
        f.keyboardPrimary[0] = k0;
        f.keyboardPrimary[1] = k1;
        return f;
    };
    auto lookup = [&](unsigned group, unsigned row) -> std::optional<AssignmentFields> {
        if (group == 0 && row == 0) return key(0x10); // Q
        if (group == 0 && row == 1) return key(0x12); // E
        if (group == 0 && row == 2) return AssignmentFields{}; // DASH unassigned -> fallback to 0/3
        if (group == 0 && row == 3) return key(0x39); // Space
        if (group == 0 && row == 5) return AssignmentFields{};
        if (group == 0 && row == 6) return fields;
        if (group == 0 && row == 7) return key(0x11); // W (Avanzar / DII_MOVE_FORWARD)
        if (group == 0 && row == 18) return key(0x2A); // LShift
        if (group == 0 && row == 19) return key(0x14); // T (Arma viva / DII_LIVING_WEAPON)
        if (group == 0 && row == 20) return key(0x01); // Esc (STATUS_MENU / SUPPORT)
        if (group == 1 && row == 3) return key(0x23); // H
        if (group == 1 && row == 4) return key(0x27); // ;
        if (group == 1 && row == 7) return key(0x2E); // C (TPS)
        if (group == 1 && row == 8) return key(0x13); // R (SHOT)
        if (group == 1 && row == 10) return key(0x14); // T (Zoom R3)
        if (group == 2 && row == 0) return key(0x10); // Q (STANCE)
        if (group == 2 && row == 2) return mixed;
        if (group == 2 && row == 7) { AssignmentFields f{}; f.mouseSelector = 8; return f; } // Wheel Down
        if (group == 2 && row == 8) return AssignmentFields{}; // sibling fallback to 2/7 -> deduplicate!
        if (group == 2 && row == 9) return key(0x02); // 1
        if (group == 2 && row == 10) return key(0x05); // 4
        if (group == 3 && row == 0) return fields; // DECIDE (code 0 menu)
        if (group == 3 && row == 6) return key(0x17); // I (Subfunction A / TRIANGLE)
        if (group == 3 && row == 8) return key(0xC8); // Up
        if (group == 3 && row == 9) return key(0xD0); // Down
        if (group == 3 && row == 10) return key(0xCB); // Left
        if (group == 3 && row == 11) return key(0xCD); // Right
        if (group == 3 && row == 16) return key(0x14); // T (Scroll Up)
        if (group == 3 && row == 17) return key(0x30); // B (Scroll Down)
        if (group == 3 && row == 18) return key(0x22); // G (Sort / R3)
        if (group == 3 && row == 19) return key(0x23); // H (Help)
        if (group == 3 && row == 20) return key(0x02, 0x2A);
        if (group == 3 && row == 21) return key(0x03, 0x39);
        if (group == 3 && row == 22) return key(0x2C, 0x1D);
        if (group == 3 && row == 23) return key(0x2D, 0x1C);
        if (group == 3 && row == 24) return key(0x2E); // C (L3 Storage)
        if (group == 3 && row == 25) return key(0x11); // W
        if (group == 3 && row == 26) return key(0x1F); // S
        if (group == 4 && (row == 8 || row == 16)) return mixed;
        if (group == 4 && row == 24) return fields;
        return std::nullopt;
    };
    auto tile = [&](std::u16string_view name, unsigned profile = 1, unsigned code = 0) {
        return interfaceTile(history, name, profile, lookup, code);
    };
    auto tiles = [&](std::u16string_view name, unsigned profile = 1, unsigned code = 0) {
        return interfaceTiles(history, name, profile, lookup, code);
    };
    auto keyTile = [](unsigned code) {
        return atlas::decode(atlas::symbol(code, false).substr(4, 6));
    };

    require(tile(u"INTERACT") == keyTile(0x21),
            "Interaction should use its assigned sibling");
    require(tile(u"MIDDLE_STANCE") == 34 && tile(u"SQUARE", 1, 8) == -1 && tile(u"SQUARE", 1, 0) == -1,
            "Literal buttons must not inherit stance mappings");
    // Code-0 DECIDE resolves menu 3/0 directly; code-8 DECIDE requires group-4 agreement (4/8, 4/16, 4/24).
    require(tile(u"DECIDE", 1, 0) == keyTile(0x21) &&
            tile(u"DECIDE", 1, 8) == -1 && tile(u"DECIDE", 0, 8) == 34,
            "Code-0 DECIDE uses menu 3/0 while code-8 requires group-4 agreement");
    fields.keyboardPrimary[1] = 0x24;
    require(tile(u"DECIDE", 1, 8) == 34 && tile(u"INTERACT", 2) == -1,
            "Refresh bindings and reject invalid profiles");
    fields.keyboardRequired[1] = 0x1D;
    require(tile(u"INTERACT") == -1, "Never omit a required modifier");
    fields.keyboardPrimary[1] = NoKey;
    fields.keyboardRequired[1] = NoKey;
    require(tile(u"INTERACT") == 148, "Mouse-only interactions use the mouse tile");

    // Menu actions: HELP, R3 (Sort), L3 (Storage), SUPPORT, TRIANGLE, UP/DOWN/LEFT/RIGHT, L1/R1/L2/R2.
    require(tile(u"HELP", 1, 0) == keyTile(0x23) && tile(u"HELP", 1, 8) == -1,
            "HELP resolves menu 3/19 on code 0");
    require(tile(u"R3", 1, 0) == keyTile(0x22) && tile(u"R3", 1, 8) == keyTile(0x14),
            "R3 maps to Sort (3/18) on code 0 and Zoom (1/10) on code 8");
    require(tile(u"L3", 1, 0) == keyTile(0x2E) && tile(u"L3", 1, 8) == -1,
            "L3 maps to Storage switch (3/24) on code 0");
    require(tile(u"SUPPORT", 1, 0) == keyTile(0x01) && tile(u"SUPPORT", 1, 8) == -1,
            "SUPPORT maps to Status Menu / Subfunction (0/20) on code 0");
    require(tile(u"TRIANGLE", 1, 0) == keyTile(0x17) && tile(u"TRIANGLE", 1, 8) == -1,
            "Code-0 TRIANGLE resolves menu Subfunction A (3/6) without touching code-8");
    require(tile(u"UP", 1, 0) == keyTile(0xC8) && tile(u"DOWN", 1, 0) == keyTile(0xD0) &&
            tile(u"LEFT", 1, 0) == keyTile(0xCB) && tile(u"RIGHT", 1, 0) == keyTile(0xCD) &&
            tile(u"UP", 1, 8) == -1,
            "Code-0 single directional arrows resolve menu cursor rows");

    // Menu tab/page tokens (code 0) vs combat tutorial tokens (code 8).
    require(tile(u"L1", 1, 0) == keyTile(0x02) && tile(u"R1", 1, 0) == keyTile(0x03) &&
            tile(u"L2", 1, 0) == keyTile(0x2C) && tile(u"R2", 1, 0) == keyTile(0x2D),
            "Code-0 L1/R1/L2/R2 must resolve to menu tab and page bindings");
    require(tile(u"L1", 0, 0) == keyTile(0x2A) && tile(u"R1", 0, 0) == keyTile(0x39),
            "Code-0 L1/R1 must follow active profile");
    require(tile(u"L1", 1, 8) == -1 && tile(u"R1", 1, 8) == keyTile(0x10) &&
            tile(u"L2", 1, 8) == keyTile(0x2E) && tile(u"R2", 1, 8) == keyTile(0x13),
            "Code-8 R1/L2/R2 resolve to Stance, TPS, and Shot");

    // Skill-list _S tokens (code 8 only), code-8 CROSS, and DASH/CROSS fallback from 0/2 to 0/3.
    require(tile(u"LIGHT_ATTACK_S", 1, 8) == keyTile(0x10) &&
            tile(u"HARD_ATTACK_S", 1, 8) == keyTile(0x12) &&
            tile(u"STANCE_S", 1, 8) == keyTile(0x10) &&
            tile(u"GUARD_S", 1, 8) == keyTile(0x2A) &&
            tile(u"CROSS_S", 1, 8) == keyTile(0x39) &&
            tile(u"CROSS", 1, 8) == keyTile(0x39) &&
            tile(u"CROSS", 1, 0) == -1 &&
            tile(u"DASH", 1, 8) == keyTile(0x39) &&
            tile(u"DII_MOVE_FORWARD", 1, 8) == keyTile(0x11) &&
            tile(u"DII_LIVING_WEAPON", 1, 8) == keyTile(0x14) &&
            tile(u"LIGHT_ATTACK_S", 1, 0) == -1,
            "Skill-list tokens, code-8 CROSS, Move Forward, and Living Weapon resolve cleanly");

    // Paired directional tokens emit 2 tiles (or 1 when deduplicated).
    const auto udMenu = tiles(u"UP_DOWN", 1, 0);
    const auto lrMenu = tiles(u"LEFT_RIGHT", 1, 0);
    const auto rsUd = tiles(u"RIGHT_STICK_UD", 1, 0);
    const auto lsUd = tiles(u"LEFT_STICK_UD", 1, 0);
    const auto udWeapon = tiles(u"UP_DOWN", 1, 8);
    const auto lrWeapon = tiles(u"LEFT_RIGHT", 1, 8);
    const auto rsLr = tiles(u"RIGHT_STICK_LR", 1, 8);
    require(udMenu.count == 2 && udMenu.tiles[0] == keyTile(0xC8) && udMenu.tiles[1] == keyTile(0xD0),
            "Code-0 UP_DOWN emits cursor up and down tiles");
    require(lrMenu.count == 2 && lrMenu.tiles[0] == keyTile(0xCB) && lrMenu.tiles[1] == keyTile(0xCD),
            "Code-0 LEFT_RIGHT emits cursor left and right tiles");
    require(rsUd.count == 2 && rsUd.tiles[0] == keyTile(0x14) && rsUd.tiles[1] == keyTile(0x30),
            "Code-0 RIGHT_STICK_UD emits scroll up and down tiles");
    require(lsUd.count == 2 && lsUd.tiles[0] == keyTile(0x11) && lsUd.tiles[1] == keyTile(0x1F),
            "Code-0 LEFT_STICK_UD emits left-stick menu up and down tiles");
    require(udWeapon.count == 2 && udWeapon.tiles[0] == keyTile(0x02) && udWeapon.tiles[1] == keyTile(0x05),
            "Code-8 UP_DOWN emits ranged weapon swap pair");
    require(lrWeapon.count == 1 && lrWeapon.tiles[0] == 152,
            "Code-8 LEFT_RIGHT deduplicates identical sibling fallback (Wheel Down)");
    require(rsLr.count == 2 && rsLr.tiles[0] == keyTile(0x23) && rsLr.tiles[1] == keyTile(0x27),
            "Code-8 RIGHT_STICK_LR emits lock-on target switch pair");
}

void testHudBindings() {
    EditorPromptHistory history;
    history.enableIcons();
    AssignmentFields rows[4][25]{};
    auto read = [&](unsigned group, unsigned row) { return std::optional{rows[group][row]}; };
    rows[0][5].keyboardPrimary[1] = 0x21; // F -> tile 31 (1-based: 32)
    rows[1][11].keyboardPrimary[1] = 0x16;
    rows[1][12].keyboardPrimary[1] = 0x17;
    rows[2][2].mouseSelector = 6;
    rows[2][1].mouseSelector = 5;
    rows[2][3].mouseSelector = 4;
    rows[2][6].mouseSelector = 10;
    rows[3][0].mouseSelector = 5; // RMB -> tile 149 (1-based: 150)
    rows[3][7].keyboardPrimary[1] = 0x24;
    rows[3][6].mouseSelector = 6;
    rows[3][20].keyboardPrimary[1] = 0x02; // 1 -> tile 1 (1-based: 2)
    rows[3][21].keyboardPrimary[1] = 0x03; // 2 -> tile 2 (1-based: 3)
    rows[3][22].keyboardPrimary[1] = 0x2C; // Z -> tile 40 (1-based: 41)
    rows[3][23].keyboardPrimary[1] = 0x2D; // X -> tile 41 (1-based: 42)
    rows[3][24].keyboardPrimary[1] = 0x2E; // C -> tile 42 (1-based: 43)
    auto expected = HudTiles{21,22,151,150,149,155,35,151,2,3,41,42,150,32,43,0,0};
    require(hudTiles(history, 1, read) == expected, "Seventeen captured HUD/menu/world bindings");

    // Controller diagram visibility suppresses slots 6..11 (X/Y/LB/RB/LT/RT).
    auto suppressed = expected;
    for (unsigned i = 6; i <= 11; ++i) suppressed[i] = 0;
    require(hudTiles(history, 1, read, HudVisibility{true, false, false}) == suppressed,
            "Controls diagram screen suppresses menu X/Y/LB/RB/LT/RT replacements");

    // Talk balloon visibility activates slot 15 (KajiTop / TeaTop Y speech balloon).
    auto talkBalloon = expected;
    talkBalloon[15] = 151;
    require(hudTiles(history, 1, read, HudVisibility{false, true, false}) == talkBalloon,
            "KajiTop/TeaTop visibility enables slot 15 Y replacement");

    // NPC dialogue visibility activates slot 16 (KajiTalkTop / TeaTalkTop 48x48 A/B advance).
    auto npcDialogue = expected;
    npcDialogue[16] = 150;
    require(hudTiles(history, 1, read, HudVisibility{false, false, true}) == npcDialogue,
            "KajiTalkTop/TeaTalkTop dialogue enables slot 16 DECIDE replacement");

    rows[1][11].keyboardPrimary[1] = 0x24;
    expected[0] = 35;
    require(hudTiles(history, 1, read) == expected, "Ammo changes independently of stance and menu");
    rows[3][20].keyboardPrimary[1] = 0x04;
    rows[3][22].keyboardPrimary[1] = 0x2E;
    rows[3][0].mouseSelector = 4;
    expected[8] = 4;
    expected[10] = 43;
    expected[12] = 149;
    require(hudTiles(history, 1, read) == expected, "Menu LB/LT and loading DECIDE update independently");
    rows[2][2] = {};
    rows[2][13].mouseSelector = 9;
    rows[3][6] = {};
    rows[0][5] = {};
    rows[0][6].keyboardPrimary[1] = 0x12; // E -> tile 16 (1-based: 17)
    expected[2] = 154;
    expected[7] = 0;
    expected[13] = 17;
    require(hudTiles(history, 1, read) == expected, "Sibling fallback and missing binding");
    rows[3][7].keyboardPrimary[0] = 0x16;
    rows[3][20].keyboardPrimary[0] = 0x2A;
    rows[3][21].keyboardPrimary[0] = 0x39;
    rows[3][0].keyboardPrimary[0] = 0x12;
    rows[3][24].keyboardPrimary[0] = 0x2E;
    require(hudTiles(history, 0, read) == HudTiles{0,0,0,0,0,0,21,0,39,53,0,0,17,0,43,0,0}, "Keyboard profile");
}

int main() {
    try {
        testHudBindings();
        testInterfaceIcons();
        testActionKeyWithLiveSnapshots();
        testCapturedBindingAndReassignment();
        testIndependentAlternatives();
        testLastAssignment();
        testAtlasBindings();
        testPersistentVariants();
        testContextGuards();
        testAdditionalActions();
        testVanillaInputLabels();
        testOptionalExtensions();
        std::cout << "Verified the single-row editor prompt and vanilla/optional input label coverage.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
