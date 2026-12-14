#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "teacup/detail/terminal.hpp"
#include "teacup/program.hpp"

using namespace teacup;

namespace
{

class TestTerminal : public detail::Terminal
{
public:
    bool is_tty() const override { return true; }
    Size size() const override { return { 120, 40 }; }
    void enter_raw_mode() override { }
    void leave_raw_mode() override { }
    void write(const std::string&) override { }
    void flush() override { }
    void set_alt_screen(bool) override { }
    void set_cursor_visible(bool) override { }
    void set_mouse_enabled(bool) override { }
    void set_bracketed_paste(bool) override { }

    std::pair<std::string, bool> read(int) override
    {
        std::this_thread::sleep_for(std::chrono::milliseconds{ 1 });
        if (!sent_key)
        {
            sent_key = true;
            return { "\x03", false };
        }
        return { {}, false };
    }

private:
    bool sent_key = false;
};

class SizeRecordingApp : public detail::AppBase
{
public:
    Cmd init() override
    {
        size_at_init = size;
        return Cmd::none();
    }

    Cmd update(const Message& message) override
    {
        if (message.is<StartEvent>())
        {
            events.push_back("start");
        }
        if (const auto* resize = msg_cast<ResizeEvent>(message))
        {
            size = resize->size;
            events.push_back("resize");
        }
        if (message.is<KeyEvent>())
        {
            return quit();
        }
        return Cmd::none();
    }

    void view(Canvas) const override { }

    Size size{};
    Size size_at_init{};
    std::vector<std::string> events;
};

}  // namespace

TEST_CASE("program delivers initial terminal size before initialization")
{
    TestTerminal terminal;
    SizeRecordingApp app;

    REQUIRE(detail::run_app(app, Options{}, terminal) == 0);
    CHECK(app.events == std::vector<std::string>{ "start", "resize" });
    CHECK(app.size_at_init == Size{ 120, 40 });
}
