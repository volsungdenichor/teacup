#include <catch2/catch_test_macros.hpp>

#include "teacup/surface.hpp"
#include "teacup/widgets/color_picker.hpp"

using namespace teacup;

TEST_CASE("color picker adjusts RGB channels from the keyboard")
{
    widgets::ColorPicker::State state{ Color::rgb(10, 20, 30), 1 };
    widgets::ColorPicker::View view;

    REQUIRE(view.update(state, KeyEvent{ Key::right }));
    CHECK(state.color == Color::rgb(10, 21, 30));
    REQUIRE(view.update(state, KeyEvent{ Key::up }));
    CHECK(state.selected_channel == 0);
    REQUIRE(view.update(state, KeyEvent{ Key::end }));
    CHECK(state.color == Color::rgb(255, 21, 30));
}

TEST_CASE("color picker clamps values and supports shifted channel steps")
{
    widgets::ColorPicker::State state{ Color::rgb(0, 250, 30), 1 };
    widgets::ColorPicker::View view;

    REQUIRE(view.update(state, KeyEvent{ Key::right, {}, Modifier::shift }));
    CHECK(state.color == Color::rgb(0, 255, 30));
    REQUIRE(view.update(state, KeyEvent{ Key::left, {}, Modifier::shift }));
    CHECK(state.color == Color::rgb(0, 239, 30));
}

TEST_CASE("color picker mouse selects and adjusts a channel")
{
    widgets::ColorPicker::State state{ Color::rgb(10, 20, 30), 0 };
    widgets::ColorPicker::View view;
    const Rect area{ 2, 3, 24, 4 };

    REQUIRE(view.update(state, MouseEvent{ Point{ 11, 4 }, MouseButton::left, MouseAction::press }, area));
    CHECK(state.selected_channel == 1);
    CHECK(state.color == Color::rgb(10, 92, 30));
    CHECK_FALSE(view.update(state, MouseEvent{ Point{ 1, 4 }, MouseButton::left, MouseAction::press }, area));
    CHECK_FALSE(view.update(state, MouseEvent{ Point{ 11, 4 }, MouseButton::right, MouseAction::press }, area));
}

TEST_CASE("color picker renders its selected color preview")
{
    Surface surface{ Size{ 24, 4 } };
    surface.clear();
    widgets::ColorPicker::State state{ Color::rgb(125, 86, 244), 2 };

    widgets::ColorPicker::View{}.render(state, Canvas{ surface });

    CHECK(surface.row_text(0).substr(0, 5) == "  R [");
    CHECK(surface.row_text(2).substr(0, 5) == "> B [");
    CHECK(surface.row_text(3).substr(0, 11) == " [#7d56f4 ]");
}

TEST_CASE("color picker edits hexadecimal text and keeps sliders synchronized")
{
    widgets::ColorPicker::State state{ Color::rgb(10, 20, 30), 2 };
    widgets::ColorPicker::View view;
    REQUIRE(view.update(state, KeyEvent{ Key::down }));
    REQUIRE(state.editing_hex);
    CHECK(state.hex_input.focused);

    for (int i = 0; i < 7; ++i)
    {
        REQUIRE(view.update(state, KeyEvent{ Key::backspace }));
    }
    REQUIRE(view.update(state, PasteEvent{ "#12ab" }));
    CHECK(state.color == Color::rgb(10, 20, 30));
    REQUIRE(view.update(state, KeyEvent{ Key::enter }));
    CHECK(state.editing_hex);
    REQUIRE(view.update(state, KeyEvent{ Key::character, "cd" }));
    CHECK(state.color == Color::rgb(0x12, 0xab, 0xcd));

    Surface surface{ Size{ 24, 4 } };
    surface.clear();
    view.render(state, Canvas{ surface });
    CHECK(surface.row_text(0).find("18") != std::string::npos);
    CHECK(surface.row_text(1).find("171") != std::string::npos);
    CHECK(surface.at(Point{ 12, 3 }).style.background() == state.color);
    CHECK(surface.row_text(3).substr(0, 11) == ">[#12abcd ]");
    REQUIRE(view.update(state, KeyEvent{ Key::enter }));
    CHECK_FALSE(state.editing_hex);
    CHECK_FALSE(state.hex_input.focused);
    REQUIRE(view.update(state, KeyEvent{ Key::right }));
    view.render(state, Canvas{ surface });
    CHECK(state.color == Color::rgb(0x12, 0xab, 0xce));
    CHECK(surface.row_text(3).substr(0, 11) == " [#12abce ]");
}

TEST_CASE("color picker hex input handles clicks invalid values and cancellation")
{
    widgets::ColorPicker::State state{ Color::rgb(1, 2, 3), 0 };
    widgets::ColorPicker::View view;
    const Rect area{ 2, 3, 24, 4 };
    REQUIRE(view.update(state, MouseEvent{ Point{ 2, 6 }, MouseButton::left, MouseAction::press }, area));
    REQUIRE(state.editing_hex);
    CHECK(state.hex_input.focused);
    CHECK(state.hex_input.cursor == 0);
    REQUIRE(view.update(state, MouseEvent{ Point{ 7, 6 }, MouseButton::left, MouseAction::press }, area));
    CHECK(state.hex_input.cursor == 3);
    REQUIRE(view.update(state, PasteEvent{ "invalid" }));
    CHECK(state.color == Color::rgb(1, 2, 3));
    Surface surface{ Size{ 24, 4 } };
    surface.clear();
    view.render(state, Canvas{ surface });
    CHECK(surface.at(Point{ 2, 3 }).style.foreground() == palette::danger());
    REQUIRE(view.update(state, KeyEvent{ Key::escape }));
    CHECK_FALSE(state.editing_hex);
    CHECK_FALSE(state.hex_input.focused);
    CHECK(state.color == Color::rgb(1, 2, 3));
    CHECK_FALSE(view.update(state, PasteEvent{ "abcdef" }));

    REQUIRE(view.update(state, MouseEvent{ Point{ 2, 6 }, MouseButton::left, MouseAction::press }, area));
    CHECK(state.hex_input.value.to_utf8() == "#010203");
    REQUIRE(view.update(state, MouseEvent{ Point{ 7, 4 }, MouseButton::left, MouseAction::press }, area));
    CHECK_FALSE(state.editing_hex);
    CHECK(state.selected_channel == 1);
}

TEST_CASE("color picker field reflects parent focus without losing the edit")
{
    widgets::ColorPicker::State state{ Color::rgb(1, 2, 3), 2 };
    widgets::ColorPicker::View view;
    REQUIRE(view.update(state, KeyEvent{ Key::down }));
    Surface surface{ Size{ 24, 4 } };

    view.render(state, Canvas{ surface });
    CHECK(surface.row_text(3).substr(0, 2) == ">[");
    CHECK(has(surface.at(Point{ 9, 3 }).style.attributes(), Attr::reverse));
    view.focused(false).render(state, Canvas{ surface });
    CHECK(surface.row_text(3).substr(0, 2) == " [");
    CHECK_FALSE(has(surface.at(Point{ 9, 3 }).style.attributes(), Attr::reverse));
    CHECK(state.editing_hex);
}
