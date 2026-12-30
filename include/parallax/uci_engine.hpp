#pragma once
#include <chrono>
#include <set>
#include <string>
#include <sys/types.h>

namespace parallax {

enum class Difficulty { Beginner, Easy, Medium, Hard, Expert, Impossible };

struct Preset {
    const char* name;
    int skill;
    int movetime_ms;
    int depth;  // 0 means no depth limit
};

// Search times are starting values and have not been calibrated against rated play.
[[nodiscard]] Preset preset(Difficulty d);

// Non-blocking UCI client. Call poll() from the UI loop; no threads are used.
class UciEngine {
public:
    enum class State { Stopped, Handshake, Configuring, Idle, Searching, Cancelling, Failed };
    enum class Event { None, Ready, BestMove };

    UciEngine() = default;
    ~UciEngine() { shutdown(); }
    UciEngine(const UciEngine&) = delete;
    UciEngine& operator=(const UciEngine&) = delete;

    bool start(const std::string& path, Difficulty difficulty);
    // position is a UCI command such as "position startpos moves e2e4".
    bool search(const std::string& position);
    void cancel();
    Event poll();
    void shutdown();

    [[nodiscard]] State state() const { return state_; }
    // The caller must still check this against the legal move list.
    [[nodiscard]] const std::string& best_move() const { return best_; }
    [[nodiscard]] const std::string& error() const { return error_; }

private:
    using Clock = std::chrono::steady_clock;

    bool send(const std::string& line);
    void fail(const std::string& why);
    void arm(int ms) { deadline_ = Clock::now() + std::chrono::milliseconds(ms); }
    Event handle(const std::string& line);
    void configure();

    pid_t pid_ = -1;
    int in_ = -1;   // engine stdin
    int out_ = -1;  // engine stdout
    State state_ = State::Stopped;
    Difficulty difficulty_ = Difficulty::Medium;
    std::set<std::string> options_;
    std::string buffer_, best_, error_;
    Clock::time_point deadline_{};
};

}  // namespace parallax
