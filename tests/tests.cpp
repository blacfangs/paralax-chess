// Small self-contained harness so the project builds without test dependencies.
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <unistd.h>
#include <utility>

#include "parallax/app.hpp"

using namespace parallax;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static Position pos(const char* fen) {
    const auto p = Position::from_fen(fen);
    if (!p) {
        std::printf("bad FEN in test: %s\n", fen);
        std::exit(1);
    }
    return *p;
}

static bool play(Game& g, const char* uci) {
    const auto m = parse_uci(g.position(), uci);
    return m && g.play(*m);
}

static void line(Game& g, std::initializer_list<const char*> moves) {
    for (const char* m : moves) CHECK(play(g, m));
}

static bool legal(const Position& p, const char* uci) { return parse_uci(p, uci).has_value(); }

static void test_perft() {
    struct Case { const char* fen; int depth; std::uint64_t nodes; };
    const Position start = Position::start();
    CHECK(perft(start, 1) == 20);
    CHECK(perft(start, 2) == 400);
    CHECK(perft(start, 3) == 8902);
    CHECK(perft(start, 4) == 197281);
    // Published positions covering castling, en passant, promotion and pins.
    const Case cases[] = {
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862},
        {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4, 43238},
        {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 3, 9467},
        {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379},
    };
    for (const auto& c : cases) CHECK(perft(pos(c.fen), c.depth) == c.nodes);
}

static void test_rules() {
    // Castling: allowed, through check, out of check, lost rights.
    CHECK(legal(pos("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"), "e1g1"));
    CHECK(legal(pos("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"), "e1c1"));
    CHECK(!legal(pos("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1g1"));
    CHECK(!legal(pos("4r1k1/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1c1"));
    CHECK(!legal(pos("4k3/8/8/8/8/8/8/R3K2R w - - 0 1"), "e1g1"));

    Game ep;
    line(ep, {"e2e4", "a7a6", "e4e5", "d7d5", "e5d6"});
    CHECK(ep.position().board[35] == ' ' && ep.san_moves().back() == "exd6");

    const Position promo = pos("8/P6k/8/8/8/8/7K/8 w - - 0 1");
    for (const char* m : {"a7a8q", "a7a8r", "a7a8b", "a7a8n"}) CHECK(legal(promo, m));
    CHECK(!legal(promo, "a7a8"));

    Game mate;
    line(mate, {"f2f3", "e7e5", "g2g4", "d8h4"});
    CHECK(mate.status() == Status::Checkmate && mate.result() == "0-1");
    CHECK(mate.san_moves().back() == "Qh4#" && !play(mate, "a2a3"));

    CHECK(Game(pos("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1")).status() == Status::Stalemate);
    CHECK(Game(pos("8/8/4k3/8/8/3BK3/8/8 w - - 0 1")).status() == Status::Insufficient);
    CHECK(Game(pos("8/8/4k3/8/8/3QK3/8/8 w - - 0 1")).status() == Status::Playing);

    Game rep;
    for (int i = 0; i < 2; ++i) line(rep, {"g1f3", "g8f6", "f3g1", "f6g8"});
    CHECK(rep.can_claim() && !rep.over());
    for (int i = 0; i < 2; ++i) line(rep, {"g1f3", "g8f6", "f3g1", "f6g8"});
    CHECK(rep.status() == Status::Fivefold);

    Game fifty(pos("4k3/8/8/8/8/8/8/R3K3 w - - 99 80"));
    CHECK(!fifty.can_claim());
    CHECK(play(fifty, "a1a2") && fifty.can_claim() && fifty.claim_draw());
    CHECK(fifty.result() == "1/2-1/2" && fifty.undo() && !fifty.over());

    Game long_game(pos("4k3/8/8/8/8/8/8/R3K3 w - - 149 90"));
    CHECK(play(long_game, "a1a2") && long_game.status() == Status::SeventyFive);
}

static void test_notation() {
    const char* fen = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    CHECK(pos(fen).fen() == fen);
    for (const char* bad : {"", "8/8/8/8/8/8/8/8 w - - 0 1", "4k3/8/8/8/8/8/8/4K3 x - - 0 1",
                            "4k3/9/8/8/8/8/8/4K3 w - - 0 1", "4k3/8/8/8/8/8/8/4K3 w K - 0 1"})
        CHECK(!Position::from_fen(bad));

    // Both knights can reach d2, so the file must disambiguate.
    const Position p = pos("4k3/8/8/8/8/5N2/8/1N2K3 w - - 0 1");
    CHECK(san(p, *parse_uci(p, "b1d2")) == "Nbd2" && parse_san(p, "Nfd2").has_value());

    Game g;
    line(g, {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "e1g1"});
    std::string error;
    const auto back = from_pgn(to_pgn(g, "A", "B"), error);
    CHECK(back && back->position().fen() == g.position().fen());

    const auto messy = from_pgn("[Event \"x\"]\n\n1. e4 {best} e5 (1... c5 2. Nf3) 2.Nf3 $1 Nc6 *\n", error);
    CHECK(messy && messy->moves().size() == 4);
    CHECK(!from_pgn("1. e4 e4 *", error) && !error.empty());

    Game custom(pos("4k3/8/8/8/8/8/4p3/K7 b - - 0 40"));
    CHECK(play(custom, "e2e1q"));
    const std::string pgn = to_pgn(custom, "A", "B");
    CHECK(pgn.find("[FEN ") != std::string::npos && pgn.find("40... e1=Q+") != std::string::npos);
    const auto loaded = from_pgn(pgn, error);
    CHECK(loaded && loaded->position().fen() == custom.position().fen());
}

static void test_history_and_premove() {
    Game g;
    line(g, {"e2e4", "e7e5"});
    const std::string fen = g.position().fen();
    CHECK(g.undo() && g.undo() && !g.undo());
    CHECK(g.position().fen() == Position::start().fen());
    CHECK(g.redo() && g.redo() && !g.redo() && g.position().fen() == fen);
    CHECK(g.undo() && play(g, "c7c5") && !g.redo());

    Session s;
    s.bot = true;
    CHECK(s.submit({12, 28}) == Session::Submit::Played);  // e2e4
    CHECK(s.submit({6, 21}) == Session::Submit::Queued);   // g1f3
    CHECK(s.engine_move(*parse_uci(s.game.position(), "e7e5")));
    CHECK(s.game.moves().size() == 3 && !s.premove && s.note == "Premove played");
    CHECK(s.submit({28, 36}) == Session::Submit::Queued);  // e4e5, blocked by ...e5
    CHECK(s.engine_move(*parse_uci(s.game.position(), "b8c6")));
    CHECK(s.game.moves().size() == 4 && !s.premove);
    CHECK(s.undo() && s.human_turn() && s.game.moves().size() == 2);
    CHECK(s.redo() && s.game.moves().size() == 4);
}

static void test_board() {
    for (const Layout layout : {Layout::Compact, Layout::Full}) {
        for (const bool flipped : {false, true}) {
            std::set<std::pair<int, int>> seen;
            for (int sq = 0; sq < 64; ++sq) {
                BoardState b;
                b.pieces.fill(' ');
                b.pieces[sq] = 'Q';
                b.flipped = flipped;
                Canvas c;
                draw_board(b, layout, c);
                const Point p = square_anchor(sq, flipped, layout);
                CHECK(c.cells[static_cast<std::size_t>(p.y * c.width + p.x)].ch == 'Q');
                seen.insert({p.x, p.y});
            }
            CHECK(seen.size() == 64);
            // White is nearest the viewer unless flipped, with files left to right.
            const Point a1 = square_anchor(0, flipped, layout), h8 = square_anchor(63, flipped, layout);
            CHECK(flipped ? (a1.y < h8.y && a1.x > h8.x) : (a1.y > h8.y && a1.x < h8.x));

            BoardState b;
            b.pieces = Position::start().board;
            b.flipped = flipped;
            Canvas c;
            draw_board(b, layout, c);
            for (int sq = 0; sq < 64; ++sq) {
                if (b.pieces[sq] == ' ') continue;
                const Point p = square_anchor(sq, flipped, layout);
                CHECK(c.cells[static_cast<std::size_t>(p.y * c.width + p.x)].ch == b.pieces[sq]);
            }
            CHECK(c.to_string().find('\x1b') == std::string::npos);
        }
    }
    CHECK(board_width(Layout::Compact) <= 64 && board_height(Layout::Compact) == 20);
}

static void type(App& a, const std::string& text) {
    for (const char c : text) a.key({Key::Type::Char, c});
    a.key({Key::Type::Enter});
}

static void run(App& a, std::size_t moves) {
    for (int i = 0; i < 600 && a.session().game.moves().size() < moves; ++i) {
        a.tick();
        ::usleep(5000);
    }
}

static void test_app() {
    App a;
    CHECK(a.render(40, 10).to_string().find("too small") != std::string::npos);
    a.key({Key::Type::Enter});  // two players
    for (const char* m : {"f2f3", "e7e5", "g2g4", "d8h4"}) type(a, m);
    CHECK(a.session().game.status() == Status::Checkmate);
    CHECK(a.render(80, 24).to_string().find("Checkmate: Black wins") != std::string::npos);
    a.key({Key::Type::Escape});  // close the game-over box
    const std::string large = a.render(120, 36).to_string();
    CHECK(large.find("Qh4#") != std::string::npos && large.find("/R\\") != std::string::npos);
    a.key({Key::Type::Char, 'u'});
    CHECK(!a.session().game.over());

    // Square selection with the cursor: e2, then two ranks up.
    App b;
    b.key({Key::Type::Enter});
    for (const auto k : {Key::Type::Enter, Key::Type::Up, Key::Type::Up, Key::Type::Enter}) b.key({k});
    CHECK(b.session().game.san_moves() == std::vector<std::string>{"e4"});

    // Promotion selector.
    type(b, ":fen 8/P6k/8/8/8/8/7K/8 w - - 0 1");
    type(b, "a7a8");
    b.key({Key::Type::Char, 'n'});
    CHECK(b.session().game.position().board[56] == 'N');

    // A whole game against the stand-in engine, with one premove.
    App c("tests/fake_match.sh");
    c.key({Key::Type::Down});
    c.key({Key::Type::Enter});
    c.key({Key::Type::Enter});  // Medium
    c.key({Key::Type::Enter});  // White
    type(c, "f2f3");
    type(c, "g2g4");  // queued while the engine has not answered
    CHECK(c.session().premove.has_value());
    run(c, 4);
    CHECK(c.session().game.status() == Status::Checkmate);

    App d("/no/such/engine");
    d.key({Key::Type::Down});
    for (int i = 0; i < 3; ++i) d.key({Key::Type::Enter});
    d.tick();
    CHECK(d.message().find("cannot start engine") != std::string::npos);
}

static UciEngine::Event wait(UciEngine& e) {
    for (int i = 0; i < 1000; ++i) {
        const auto ev = e.poll();
        if (ev != UciEngine::Event::None || e.state() == UciEngine::State::Failed) return ev;
        ::usleep(5000);
    }
    return UciEngine::Event::None;
}

static void test_engine() {
    using S = UciEngine::State;
    using E = UciEngine::Event;
    {
        UciEngine e;
        CHECK(!e.start("/no/such/engine", Difficulty::Easy));
        CHECK(e.state() == S::Failed && !e.error().empty());
    }
    {
        UciEngine e;
        CHECK(e.start("tests/fake_good.sh", Difficulty::Impossible));
        CHECK(wait(e) == E::Ready);
        CHECK(e.search("position startpos"));
        CHECK(!e.search("position startpos"));
        CHECK(wait(e) == E::BestMove && e.best_move() == "e2e4");
        CHECK(e.search("position startpos"));
        e.cancel();
        for (int i = 0; i < 200 && e.state() != S::Idle; ++i) {
            CHECK(e.poll() != E::BestMove);
            ::usleep(5000);
        }
        CHECK(e.state() == S::Idle);
        e.shutdown();
        CHECK(e.state() == S::Stopped);
    }
    for (const char* script : {"tests/fake_bad.sh", "tests/fake_crash.sh"}) {
        UciEngine e;
        CHECK(e.start(script, Difficulty::Hard));
        CHECK(wait(e) == E::Ready);
        CHECK(e.search("position startpos"));
        CHECK(wait(e) == E::None);
        CHECK(e.state() == S::Failed);
    }
}

int main() {
    test_perft();
    test_rules();
    test_notation();
    test_history_and_premove();
    test_board();
    test_app();
    test_engine();
    std::printf("%d failure(s)\n", failures);
    return failures != 0;
}
