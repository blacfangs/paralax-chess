#include "parallax/terminal.hpp"

#include <csignal>
#include <cstdio>
#include <poll.h>
#include <string>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include <vector>

namespace parallax {
namespace {

volatile std::sig_atomic_t stop_requested = 0;
void request_stop(int) { stop_requested = 1; }

void emit(const std::string& s) {
    std::size_t done = 0;
    while (done < s.size()) {
        const auto n = ::write(STDOUT_FILENO, s.data() + done, s.size() - done);
        if (n <= 0) return;
        done += static_cast<std::size_t>(n);
    }
}

// Raw mode and the alternate screen for the lifetime of the object.
class RawMode {
public:
    RawMode() {
        ok_ = ::tcgetattr(STDIN_FILENO, &saved_) == 0;
        if (!ok_) return;
        termios raw = saved_;
        raw.c_iflag &= ~static_cast<tcflag_t>(IXON | ICRNL);
        raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | ISIG | IEXTEN);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        ok_ = ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0;
        if (ok_) emit("\x1b[?1049h\x1b[?25l\x1b[?7l");
    }
    ~RawMode() {
        if (!ok_) return;
        emit("\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l");
        ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_);
    }
    RawMode(const RawMode&) = delete;
    RawMode& operator=(const RawMode&) = delete;
    [[nodiscard]] bool ok() const { return ok_; }

private:
    termios saved_{};
    bool ok_ = false;
};

void dispatch(App& app, const char* data, std::size_t size) {
    using Type = Key::Type;
    for (std::size_t i = 0; i < size && !app.quit(); ++i) {
        const char c = data[i];
        if (c == '\x1b') {
            if (i + 1 < size && (data[i + 1] == '[' || data[i + 1] == 'O')) {
                // Skip any parameters up to the final byte of the sequence.
                std::size_t end = i + 2;
                while (end < size && (data[end] < '@' || data[end] > '~')) ++end;
                const char last = end < size ? data[end] : 0;
                if (last == 'A') app.key({Type::Up});
                else if (last == 'B') app.key({Type::Down});
                else if (last == 'C') app.key({Type::Right});
                else if (last == 'D') app.key({Type::Left});
                i = end;
            } else {
                app.key({Type::Escape});
            }
        } else if (c == 3) {
            stop_requested = 1;
        } else if (c == '\r' || c == '\n') {
            app.key({Type::Enter});
        } else if (c == 127 || c == 8) {
            app.key({Type::Backspace});
        } else if (c >= 32 && c < 127) {
            app.key({Type::Char, c});
        }
    }
}

}  // namespace

int run_terminal(App& app, Colour colour) {
    if (!::isatty(STDIN_FILENO) || !::isatty(STDOUT_FILENO)) {
        std::fputs("parallax-chess needs an interactive terminal\n", stderr);
        return 1;
    }
    std::signal(SIGTERM, request_stop);
    std::signal(SIGHUP, request_stop);
    std::signal(SIGINT, request_stop);

    RawMode raw;
    if (!raw.ok()) {
        std::fputs("cannot configure the terminal\n", stderr);
        return 1;
    }
    std::vector<std::string> shown;
    int width = 0;
    while (!app.quit() && !stop_requested) {
        app.tick();

        winsize size{};
        if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) != 0 || size.ws_col == 0) size = {24, 80, 0, 0};
        const Canvas frame = app.render(size.ws_col, size.ws_row);
        std::string out;
        if (frame.width != width || frame.height != static_cast<int>(shown.size())) {
            width = frame.width;
            shown.assign(static_cast<std::size_t>(frame.height), {});
            out = "\x1b[0m\x1b[2J";
        }
        // Only changed rows are written.
        for (int y = 0; y < frame.height; ++y) {
            auto line = frame.row(y, colour);
            auto& old = shown[static_cast<std::size_t>(y)];
            if (line == old) continue;
            out += "\x1b[" + std::to_string(y + 1) + ";1H" + line;
            old = std::move(line);
        }
        if (!out.empty()) emit(out);

        pollfd input{STDIN_FILENO, POLLIN, 0};
        if (::poll(&input, 1, 30) > 0) {
            char data[256];
            const auto n = ::read(STDIN_FILENO, data, sizeof data);
            if (n > 0) dispatch(app, data, static_cast<std::size_t>(n));
            else if (input.revents & (POLLHUP | POLLERR)) break;
        }
    }
    return 0;
}

}  // namespace parallax
