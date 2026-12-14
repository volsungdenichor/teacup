#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>

#include "teacup/canvas.hpp"
#include "teacup/event.hpp"
#include "teacup/style.hpp"
#include "teacup/widgets/text_edit.hpp"

namespace teacup
{
namespace widgets
{

struct ColorPicker
{
    struct State
    {
        Color color = Color::rgb(125, 86, 244);
        int selected_channel = 0;
        TextEdit::State hex_input;
        bool editing_hex = false;
    };

    class View
    {
    public:
        View& focused(bool value)
        {
            focused_ = value;
            return *this;
        }

        View& selected_style(const Style& value)
        {
            selected_style_ = value;
            return *this;
        }

        View& channel_style(const Style& value)
        {
            channel_style_ = value;
            return *this;
        }

        View& preview_style(const Style& value)
        {
            preview_style_ = value;
            return *this;
        }

        bool update(State& state, const KeyEvent& event) const
        {
            if (state.editing_hex)
            {
                if (event.code == Key::escape || event.code == Key::up)
                {
                    state.editing_hex = false;
                    state.hex_input.focused = false;
                    return true;
                }
                if (event.code == Key::enter)
                {
                    if (hex_color(state.hex_input).is_set())
                    {
                        state.editing_hex = false;
                        state.hex_input.focused = false;
                    }
                    return true;
                }
                if (TextEdit::View{}.update(state.hex_input, event))
                {
                    apply_hex(state);
                    return true;
                }
                return false;
            }
            clamp_channel(state);
            if (event.code == Key::up)
            {
                state.selected_channel = (std::max)(0, state.selected_channel - 1);
                return true;
            }
            if (event.code == Key::down)
            {
                if (state.selected_channel == 2)
                {
                    begin_hex_edit(state);
                }
                else
                {
                    ++state.selected_channel;
                }
                return true;
            }
            if (event.code == Key::left || event.code == Key::right || event.code == Key::home || event.code == Key::end)
            {
                const int step = has(event.modifiers, Modifier::shift) ? 16 : 1;
                const int value = component(state.color, state.selected_channel);
                const int updated = event.code == Key::home  ? 0
                                    : event.code == Key::end ? 255
                                                             : value + (event.code == Key::right ? step : -step);
                set_component(state, std::clamp(updated, 0, 255));
                return true;
            }
            return false;
        }

        bool update(State& state, const PasteEvent& event) const
        {
            if (!state.editing_hex)
            {
                return false;
            }
            TextEdit::View{}.update(state.hex_input, event);
            apply_hex(state);
            return true;
        }

        bool update(State& state, const MouseEvent& event, const Rect& area) const
        {
            if (event.action != MouseAction::press || event.button != MouseButton::left || !area.contains(event.position))
            {
                return false;
            }

            const int row = event.position.y - area.top();
            if (row == 3 && event.position.x - area.left() < hex_field_width)
            {
                if (!state.editing_hex)
                {
                    begin_hex_edit(state);
                }
                const Rect input_area{ area.left(), area.top() + 3, (std::min)(area.width(), hex_field_width), 1 };
                return TextEdit::View{}.update(state.hex_input, event, input_area);
            }
            if (row > 2)
            {
                return false;
            }
            state.editing_hex = false;
            state.hex_input.focused = false;
            state.selected_channel = row;
            const int slider_width = track_width(area.width());
            const int slider_x = event.position.x - area.left() - track_start;
            if (0 <= slider_x && slider_x < slider_width)
            {
                const int value = slider_width > 1 ? slider_x * 255 / (slider_width - 1) : 0;
                set_component(state, value);
            }
            return true;
        }

        void render(const State& state, Canvas target) const
        {
            if (!target.valid())
            {
                return;
            }

            const int selected = std::clamp(state.selected_channel, 0, 2);
            const int width = track_width(target.size().width);
            for (int channel = 0; channel < 3 && channel < target.size().height; ++channel)
            {
                const bool active = focused_ && !state.editing_hex && channel == selected;
                const Style& style = active ? selected_style_ : channel_style_;
                const int y = channel;
                target.text(Point{ 0, y }, active ? "> " : "  ", style);
                target.text(Point{ 2, y }, channel_label(channel), style);
                target.text(Point{ track_start - 1, y }, "[", style);

                const int value = component(state.color, channel);
                const int filled = (value * width + 127) / 255;
                for (int x = 0; x < width; ++x)
                {
                    target.text(Point{ track_start + x, y }, x < filled ? "=" : "-", style);
                }
                target.text(Point{ track_start + width, y }, "]", style);
                target.text(Point{ track_start + width + 2, y }, std::to_string(value), style);
            }

            if (target.size().height > 3)
            {
                const bool valid = !state.editing_hex || hex_color(state.hex_input).is_set();
                const Style input_style = valid ? preview_style_ : Style{}.fg(palette::danger());
                const TextEdit::State input = state.editing_hex
                                                  ? state.hex_input
                                                  : TextEdit::State{ GlyphString::from_utf8(color_hex(state.color)), 0 };
                TextEdit::View{}
                    .focused(focused_ && state.editing_hex)
                    .text_style(input_style)
                    .cursor_style(input_style.merged(Style{}.reverse()))
                    .render(input, target.sub(Rect{ 0, 3, hex_field_width, 1 }));
                target.fill(Rect{ hex_field_width + 1, 3, 2, 1 }, Glyph{ " " }, Style{}.bg(as_rgb(state.color)));
            }
        }

    private:
        static constexpr int track_start = 5;
        static constexpr int max_track_width = 12;
        static constexpr int hex_field_width = 11;

        static void begin_hex_edit(State& state)
        {
            state.hex_input.value = GlyphString::from_utf8(color_hex(state.color));
            state.hex_input.cursor = state.hex_input.value.size();
            state.hex_input.focused = true;
            state.editing_hex = true;
        }

        static Color hex_color(const TextEdit::State& input)
        {
            const std::string text = input.value.to_utf8();
            if (text.size() != 6 && !(text.size() == 7 && text.front() == '#'))
            {
                return Color::unset();
            }
            return Color::hex(text);
        }

        static void apply_hex(State& state)
        {
            const Color parsed = hex_color(state.hex_input);
            if (parsed.is_set())
            {
                state.color = parsed;
            }
        }

        static int track_width(int available_width)
        {
            return (std::min)(max_track_width, (std::max)(0, available_width - track_start - 1));
        }

        static void clamp_channel(State& state) { state.selected_channel = std::clamp(state.selected_channel, 0, 2); }

        static Color as_rgb(const Color& color) { return color.type() == Color::Kind::rgb ? color : Color::rgb(0, 0, 0); }

        static int component(const Color& color, int channel)
        {
            const Color rgb = as_rgb(color);
            switch (channel)
            {
                case 0: return rgb.red();
                case 1: return rgb.green();
                default: return rgb.blue();
            }
        }

        static void set_component(State& state, int value)
        {
            const Color rgb = as_rgb(state.color);
            const auto red = static_cast<std::uint8_t>(state.selected_channel == 0 ? value : rgb.red());
            const auto green = static_cast<std::uint8_t>(state.selected_channel == 1 ? value : rgb.green());
            const auto blue = static_cast<std::uint8_t>(state.selected_channel == 2 ? value : rgb.blue());
            state.color = Color::rgb(red, green, blue);
        }

        static std::string channel_label(int channel)
        {
            switch (channel)
            {
                case 0: return "R";
                case 1: return "G";
                default: return "B";
            }
        }

        static std::string color_hex(const Color& color)
        {
            static constexpr char digits[] = "0123456789abcdef";
            const Color rgb = as_rgb(color);
            std::string result{ "#" };
            for (const std::uint8_t value : { rgb.red(), rgb.green(), rgb.blue() })
            {
                result.push_back(digits[value >> 4]);
                result.push_back(digits[value & 0x0f]);
            }
            return result;
        }

        bool focused_ = true;
        Style selected_style_ = Style{}.fg(palette::accent()).bold();
        Style channel_style_ = Style{}.fg(palette::subtle());
        Style preview_style_ = Style{}.fg(palette::text()).bold();
    };
};

}  // namespace widgets
}  // namespace teacup
