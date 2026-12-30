#include "parallax/uci_engine.hpp"

#include <cerrno>
#include <algorithm>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace parallax {
namespace {

bool looks_like_move(const std::string& m) {
    auto file = [](char c) { return c >= 'a' && c <= 'h'; };
    auto rank = [](char c) { return c >= '1' && c <= '8'; };
    if (m.size() != 4 && m.size() != 5) return false;
    if (!file(m[0]) || !rank(m[1]) || !file(m[2]) || !rank(m[3])) return false;
    return m.size() == 4 || std::strchr("qrbn", m[4]) != nullptr;
}

void close_fd(int& fd) {
    if (fd >= 0) ::close(fd);
    fd = -1;
}

}  // namespace

Preset preset(Difficulty d) {
    switch (d) {
        case Difficulty::Beginner: return {"Beginner", 0, 50, 1};
        case Difficulty::Easy: return {"Easy", 3, 100, 4};
        case Difficulty::Medium: return {"Medium", 7, 300, 8};
        case Difficulty::Hard: return {"Hard", 12, 800, 0};
        case Difficulty::Expert: return {"Expert", 17, 2000, 0};
        case Difficulty::Impossible: return {"Impossible", 20, 5000, 0};
    }
    return {"Medium", 7, 300, 8};
}

bool UciEngine::start(const std::string& path, Difficulty difficulty) {
    shutdown();
    difficulty_ = difficulty;
    error_.clear();
    std::signal(SIGPIPE, SIG_IGN);  // a dead engine must not kill the application

    int to[2], from[2], status[2];
    if (::pipe2(to, O_CLOEXEC) != 0) { fail("cannot create pipe"); return false; }
    if (::pipe2(from, O_CLOEXEC) != 0) {
        ::close(to[0]); ::close(to[1]);
        fail("cannot create pipe");
        return false;
    }
    if (::pipe2(status, O_CLOEXEC) != 0) {
        ::close(to[0]); ::close(to[1]); ::close(from[0]); ::close(from[1]);
        fail("cannot create pipe");
        return false;
    }

    pid_ = ::fork();
    if (pid_ == 0) {
        ::dup2(to[0], STDIN_FILENO);
        ::dup2(from[1], STDOUT_FILENO);
        const int null = ::open("/dev/null", O_WRONLY);
        if (null >= 0) ::dup2(null, STDERR_FILENO);
        ::execlp(path.c_str(), path.c_str(), static_cast<char*>(nullptr));
        const int err = errno;
        [[maybe_unused]] auto n = ::write(status[1], &err, sizeof err);
        ::_exit(127);
    }
    ::close(to[0]); ::close(from[1]); ::close(status[1]);
    in_ = to[1];
    out_ = from[0];

    // The status pipe closes on a successful exec and carries errno otherwise.
    int err = 0;
    const auto n = ::read(status[0], &err, sizeof err);
    ::close(status[0]);
    if (pid_ < 0 || n > 0) {
        fail("cannot start engine '" + path + "': " + std::strerror(n > 0 ? err : errno));
        return false;
    }
    ::fcntl(in_, F_SETFL, O_NONBLOCK);
    ::fcntl(out_, F_SETFL, O_NONBLOCK);
    state_ = State::Handshake;
    arm(5000);
    return send("uci");
}

bool UciEngine::send(const std::string& line) {
    const std::string data = line + '\n';
    if (in_ < 0 || ::write(in_, data.data(), data.size()) != static_cast<ssize_t>(data.size())) {
        fail("engine stopped accepting input");
        return false;
    }
    return true;
}

bool UciEngine::search(const std::string& position) {
    if (state_ != State::Idle || position.find('\n') != std::string::npos) return false;
    best_.clear();
    const Preset p = preset(difficulty_);
    const int ms = p.movetime_ms;
    std::string go = "go movetime " + std::to_string(ms);
    if (p.depth > 0) go += " depth " + std::to_string(p.depth);
    if (!send(position) || !send(go)) return false;
    state_ = State::Searching;
    arm(ms + 5000);
    return true;
}

void UciEngine::cancel() {
    if (state_ != State::Searching || !send("stop")) return;
    state_ = State::Cancelling;
    arm(2000);
}

void UciEngine::configure() {
    // Only options the engine advertised are set.
    if (options_.count("Skill Level"))
        send("setoption name Skill Level value " + std::to_string(preset(difficulty_).skill));
    // The top level also gets the machine's cores and a larger hash table.
    if (difficulty_ == Difficulty::Impossible) {
        const unsigned threads = std::max(1u, std::thread::hardware_concurrency());
        if (options_.count("Threads")) send("setoption name Threads value " + std::to_string(threads));
        if (options_.count("Hash")) send("setoption name Hash value 256");
    }
    if (state_ != State::Failed && send("isready")) state_ = State::Configuring;
}

UciEngine::Event UciEngine::handle(const std::string& line) {
    if (state_ == State::Handshake) {
        const auto type = line.find(" type ");
        if (line.rfind("option name ", 0) == 0 && type != std::string::npos)
            options_.insert(line.substr(12, type - 12));
        else if (line == "uciok") configure();
    } else if (state_ == State::Configuring && line == "readyok") {
        state_ = State::Idle;
        return Event::Ready;
    } else if (line.rfind("bestmove ", 0) == 0) {
        if (state_ == State::Cancelling) {
            state_ = State::Idle;
        } else if (state_ == State::Searching) {
            const auto end = line.find(' ', 9);
            const std::string move = line.substr(9, end == std::string::npos ? end : end - 9);
            if (!looks_like_move(move)) {
                fail("engine sent an invalid move");
                return Event::None;
            }
            best_ = move;
            state_ = State::Idle;
            return Event::BestMove;
        }
    }
    return Event::None;
}

UciEngine::Event UciEngine::poll() {
    if (state_ == State::Stopped || state_ == State::Failed) return Event::None;
    char chunk[4096];
    bool closed = false;
    // Bounded so a flooding engine cannot stall the UI.
    for (int i = 0; i < 16; ++i) {
        const auto n = ::read(out_, chunk, sizeof chunk);
        if (n > 0) { buffer_.append(chunk, static_cast<std::size_t>(n)); continue; }
        closed = n == 0 || (errno != EAGAIN && errno != EINTR);
        break;
    }
    std::size_t pos;
    while ((pos = buffer_.find('\n')) != std::string::npos) {
        std::string line = buffer_.substr(0, pos);
        buffer_.erase(0, pos + 1);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const Event event = handle(line);
        if (state_ == State::Failed) return Event::None;
        if (event != Event::None) return event;
    }
    if (closed) fail("engine exited unexpectedly");
    else if (buffer_.size() > 65536) fail("engine sent an oversized line");
    else if (state_ != State::Idle && Clock::now() > deadline_) fail("engine timed out");
    return Event::None;
}

void UciEngine::fail(const std::string& why) {
    shutdown();
    error_ = why;
    state_ = State::Failed;
}

void UciEngine::shutdown() {
    if (in_ >= 0) {
        [[maybe_unused]] auto n = ::write(in_, "quit\n", 5);
    }
    close_fd(in_);
    close_fd(out_);
    if (pid_ > 0) {
        bool reaped = false;
        for (int i = 0; i < 20 && !reaped; ++i) {
            reaped = ::waitpid(pid_, nullptr, WNOHANG) != 0;
            if (!reaped) ::usleep(5000);
        }
        if (!reaped) {
            ::kill(pid_, SIGKILL);
            ::waitpid(pid_, nullptr, 0);
        }
        pid_ = -1;
    }
    buffer_.clear();
    options_.clear();
    state_ = State::Stopped;
}

}  // namespace parallax
