#include <catch2/catch_test_macros.hpp>

#include "teacup/event.hpp"
#include "teacup/focus.hpp"
#include "teacup/surface.hpp"
#include "teacup/widgets/text_edit.hpp"
#include "teacup/widgets/text_input.hpp"

using namespace teacup;

TEST_CASE("text input edits UTF-8 text and moves its cursor")
{
    widgets::TextInput::State state{ GlyphString::from_utf8("ab"), 2 };
    widgets::TextInput::View view;

    CHECK(view.update(state, KeyEvent{ Key::left }));
    CHECK(state.cursor == 1);
    CHECK(view.update(state, KeyEvent{ Key::character, "é" }));
    CHECK(state.value.to_utf8() == "aéb");
    CHECK(view.update(state, KeyEvent{ Key::space }));
    CHECK(state.value.to_utf8() == "aé b");
    CHECK(view.update(state, KeyEvent{ Key::backspace }));
    CHECK(state.value.to_utf8() == "aéb");
    CHECK(view.update(state, KeyEvent{ Key::del }));
    CHECK(state.value.to_utf8() == "aé");
}

TEST_CASE("text input treats grapheme clusters as single characters")
{
    widgets::TextInput::State state{ GlyphString::from_utf8("e"), 1 };
    widgets::TextInput::View view;

    CHECK(view.update(state, KeyEvent{ Key::character, "\xcc\x81" }));  // COMBINING ACUTE joins the 'e'
    CHECK(state.value.size() == 1);
    CHECK(state.cursor == 1);
    CHECK(view.update(state, KeyEvent{ Key::backspace }));
    CHECK(state.value.empty());
}

TEST_CASE("text input renders a horizontally clipped cursor")
{
    Surface s{ Size{ 5, 1 } };
    s.clear();
    Canvas c{ s };

    widgets::TextInput::State state{ GlyphString::from_utf8("abcdef"), 6 };
    widgets::TextInput::View view;
    view.render(state, c);

    CHECK(s.row_text(0) == "cdef ");
}

TEST_CASE("text input renders its current value")
{
    Surface s{ Size{ 12, 1 } };
    s.clear();
    Canvas c{ s };

    widgets::TextInput::State state{ GlyphString::from_utf8("edited"), 6 };
    widgets::TextInput::View view;
    view.render(state, c);

    CHECK(s.row_text(0) == "edited      ");
}

TEST_CASE("text edit visibly distinguishes focus and hides the cursor when unfocused")
{
    widgets::TextEdit::State state{ GlyphString::from_utf8("abc"), 1 };
    widgets::TextEdit::View edit;
    Surface surface{ Size{ 9, 1 } };
    edit.render(state, Canvas{ surface });
    CHECK(surface.row_text(0) == " [abc   ]");
    CHECK_FALSE(has(surface.at(Point{ 3, 0 }).style.attributes(), Attr::reverse));

    edit.focused(true).render(state, Canvas{ surface });
    CHECK(surface.row_text(0) == ">[abc   ]");
    CHECK(has(surface.at(Point{ 3, 0 }).style.attributes(), Attr::reverse));
    CHECK(surface.at(Point{ 1, 0 }).style.foreground() == palette::accent());
}

TEST_CASE("text edit forwards editing and translates mouse clicks inside the field")
{
    widgets::TextEdit::State state{ GlyphString::from_utf8("abcdef"), 6 };
    widgets::TextEdit::View edit;
    const Rect area{ 10, 4, 7, 1 };
    REQUIRE(edit.update(state, MouseEvent{ Point{ 12, 4 }, MouseButton::left, MouseAction::press }, area));
    CHECK(state.cursor == 3);
    REQUIRE(edit.update(state, KeyEvent{ Key::character, "X" }));
    REQUIRE(edit.update(state, PasteEvent{ "Y" }));
    CHECK(state.value.to_utf8() == "abcXYdef");
    CHECK_FALSE(edit.update(state, MouseEvent{ Point{ 9, 4 }, MouseButton::left, MouseAction::press }, area));
    CHECK_FALSE(edit.update(state, MouseEvent{ Point{ 12, 4 }, MouseButton::right, MouseAction::press }, area));
}

TEST_CASE("text edit focuses on left press and blurs on an outside left press")
{
    widgets::TextEdit::State state{ GlyphString::from_utf8("abc"), 0 };
    widgets::TextEdit::View edit;
    const Rect area{ 10, 4, 9, 1 };
    Surface surface{ Size{ 9, 1 } };

    CHECK_FALSE(edit.update(state, MouseEvent{ Point{ 12, 4 }, MouseButton::right, MouseAction::press }, area));
    CHECK_FALSE(state.focused);
    REQUIRE(edit.update(state, MouseEvent{ Point{ 13, 4 }, MouseButton::left, MouseAction::press }, area));
    CHECK(state.focused);
    CHECK(state.cursor == 1);
    edit.render(state, Canvas{ surface });
    CHECK(surface.row_text(0) == ">[abc   ]");
    CHECK(has(surface.at(Point{ 3, 0 }).style.attributes(), Attr::reverse));

    CHECK_FALSE(edit.update(state, MouseEvent{ Point{ 0, 0 }, MouseButton::left, MouseAction::release }, area));
    CHECK(state.focused);
    CHECK_FALSE(edit.update(state, MouseEvent{ Point{ 0, 0 }, MouseButton::left, MouseAction::press }, area));
    CHECK_FALSE(state.focused);
    edit.render(state, Canvas{ surface });
    CHECK(surface.row_text(0) == " [abc   ]");
    CHECK_FALSE(has(surface.at(Point{ 3, 0 }).style.attributes(), Attr::reverse));
    CHECK(state.cursor == 1);
}

TEST_CASE("text edit mouse focus cooperates with router keyboard focus")
{
    widgets::TextEdit::State first;
    widgets::TextEdit::State second;
    const widgets::TextEdit::View edit;
    Router router;
    router.add("first", route_keys(first, edit));
    router.add("first", route_mouse(first, edit, "first"));
    router.add("second", route_keys(second, edit));
    router.add("second", route_mouse(second, edit, "second"));
    const auto areas = layout::resolve(
        layout::row({ layout::fixed(9, layout::focusable("first")), layout::fixed(9, layout::focusable("second")) }),
        Rect{ 0, 0, 18, 1 });

    REQUIRE(router.route(Message{ MouseEvent{ Point{ 2, 0 }, MouseButton::left, MouseAction::press } }, areas));
    CHECK(first.focused);
    CHECK_FALSE(second.focused);
    REQUIRE(router.route(Message{ MouseEvent{ Point{ 11, 0 }, MouseButton::left, MouseAction::press } }, areas));
    CHECK_FALSE(first.focused);
    CHECK(second.focused);
    REQUIRE(router.route(Message{ KeyEvent{ Key::character, "x" } }, areas));
    CHECK(first.value.empty());
    CHECK(second.value.to_utf8() == "x");

    REQUIRE(router.route(Message{ KeyEvent{ Key::tab } }, areas));
    Surface surface{ Size{ 9, 1 } };
    widgets::TextEdit::View{}.focused(router.focus().is("first")).render(first, Canvas{ surface });
    CHECK(surface.row_text(0).front() == '>');
    widgets::TextEdit::View{}.focused(router.focus().is("second")).render(second, Canvas{ surface });
    CHECK(surface.row_text(0).front() == ' ');
}
