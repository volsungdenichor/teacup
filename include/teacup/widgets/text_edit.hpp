#pragma once

#include <algorithm>
#include <optional>
#include <utility>

#include "teacup/widgets/text_input.hpp"

namespace teacup
{
namespace widgets
{

struct TextEdit
{
    struct State : TextInput::State
    {
        State() = default;
        State(GlyphString value, std::size_t cursor = 0) : TextInput::State{ std::move(value), cursor } { }

        bool focused = false;
    };

    class View
    {
    public:
        View& focused(bool value)
        {
            focused_ = value;
            return *this;
        }

        View& text_style(const Style& value)
        {
            text_style_ = value;
            return *this;
        }

        View& border_style(const Style& value)
        {
            border_style_ = value;
            return *this;
        }

        View& focused_border_style(const Style& value)
        {
            focused_border_style_ = value;
            return *this;
        }

        View& cursor_style(const Style& value)
        {
            cursor_style_ = value;
            return *this;
        }

        bool update(State& state, const KeyEvent& event) const { return TextInput::View{}.update(state, event); }

        bool update(State& state, const PasteEvent& event) const { return TextInput::View{}.update(state, event); }

        bool update(State& state, const MouseEvent& event, const Rect& area) const
        {
            if (event.action != MouseAction::press || event.button != MouseButton::left)
            {
                return false;
            }
            state.focused = area.contains(event.position) && event.position.y == area.top();
            if (!state.focused)
            {
                return false;
            }
            if (area.width() < 4)
            {
                return true;
            }
            MouseEvent inside = event;
            inside.position.x = std::clamp(inside.position.x, area.left() + 2, area.right() - 2);
            return TextInput::View{}.update(state, inside, Rect{ area.left() + 2, area.top(), area.width() - 3, 1 });
        }

        void render(const State& state, Canvas target) const
        {
            if (!target.valid())
            {
                return;
            }
            const int width = target.size().width;
            const bool focused = focused_.value_or(state.focused);
            const Style& border = focused ? focused_border_style_ : border_style_;
            target.text(Point{ 0, 0 }, focused ? ">" : " ", border);
            if (width > 1)
            {
                target.text(Point{ 1, 0 }, "[", border);
            }
            if (width > 2)
            {
                target.text(Point{ width - 1, 0 }, "]", border);
            }
            if (width > 3)
            {
                TextInput::View{}
                    .text_style(text_style_)
                    .cursor_style(focused ? cursor_style_ : text_style_)
                    .render(state, target.sub(Rect{ 2, 0, width - 3, 1 }));
            }
        }

    private:
        std::optional<bool> focused_;
        Style text_style_ = Style{}.fg(palette::text());
        Style border_style_ = Style{}.fg(palette::subtle());
        Style focused_border_style_ = Style{}.fg(palette::accent()).bold();
        Style cursor_style_ = Style{}.reverse();
    };
};

}  // namespace widgets
}  // namespace teacup
