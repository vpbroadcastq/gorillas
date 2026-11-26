// QBasic GORILLAS (1990) — Linux terminal (ANSI) adaptation.
// - No graphics libraries; draws an ASCII skyline + gorillas + banana.
// - Uses termios on Unix for “press any key” and animation.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -pedantic gorillas.cpp -o gorillas
// Run:   ./gorillas

#include <gorilla/terminal.h>
#include <gorilla/game.h>
#include <gorilla/utils.h>
#include <gorilla/terminal.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <thread>



void write_intro_screen(int w, IOut& out) {
    term::clear_screen(out);
    term::write_cenetered_text(3, w, "QBasic GORILLAS (terminal adaptation)", out);
    term::write_cenetered_text(5, w, "Hit your opponent with the banana by choosing angle and velocity.", out);
    term::write_cenetered_text(6, w, "Wind and gravity affect the shot; buildings block the path.", out);
    term::write_cenetered_text(8, w, "Each turn: enter Angle (degrees) and Velocity.", out);
    term::write_cenetered_text(10, w, "Press any key to continue.\n", out);
}


// Draws the full screen
void draw_frame(const GameState& gs, std::optional<Point> banana, std::string_view msg, IOut& out) {
    // TODO:  Could this be done with a single allocation?  mdspan?
    std::vector<std::string> buf(gs.h, std::string(gs.w, ' '));

    // Buildings
    for (int x = 0; x < gs.city.w; ++x) {
        int t = gs.city.building_top[x];
        for (int y = t; y <= gs.city.ground_y; ++y) {
            buf[y][x] = '#';
        }
    }

    // Gorillas
    // TODO:  Explicit captures
    auto draw_g = [&](const Player &p) {
        int x = p.pos.x, y = p.pos.y;
        if (y >= 0 && y < gs.h && x >= 0 && x < gs.w) {
            buf[y][x] = 'G';
        }
        if (y >= 0 && y < gs.h && x + 1 >= 0 && x + 1 < gs.w) {
            buf[y][x + 1] = 'G';
        }
        if (y + 1 >= 0 && y + 1 < gs.h && x >= 0 && x < gs.w) {
            buf[y + 1][x] = 'G';
        }
    };
    draw_g(gs.p1);
    draw_g(gs.p2);

    // Banana
    if (banana) {
        auto [bx, by] = *banana;
        if (by >= 0 && by < gs.h && bx >= 0 && bx < gs.w) {
            buf[by][bx] = 'o';
        }
    }

    // UI row
    // TODO:  std::format?
    std::string ui;
    ui += gs.p1.name + " " + std::to_string(gs.p1.score);
    ui += "  |  ";
    ui += gs.p2.name + " " + std::to_string(gs.p2.score);
    ui += "  |  wind=" + std::to_string((int)gs.wind);
    ui += "  |  g=" + std::to_string(gs.gravity);
    if (!msg.empty()) {
        ui += "  |  " + std::string(msg);
    }
    if ((int)ui.size() > gs.w) {  // TODO: Casting
        ui.resize(gs.w);
    }

    buf[gs.h - 1].assign(gs.w, ' ');
    std::copy(ui.begin(), ui.end(), buf[gs.h - 1].begin());

    // TODO:  Can this be done in a single write?
    for (const std::string& s : buf) {
        out << s;
        *out = '\n';
        ++out;
    }
    out << "\n";
}


// TODO:  This is writing to the terminal so needs to be done on the ui thread
static void victory_dance(GameState& gs, int winner) {
    Out out{std::ostreambuf_iterator<char>(std::cout)};
    for (int i = 0; i < 6; ++i) {
        term::clear_screen(out);
        draw_frame(gs, std::nullopt,
                   winner == 1 ? "P1 wins the round" : "P2 wins the round", out);
        std::cout.flush();
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
    }
}


// The thread proc for the thread that watches the GameState and writes our the corresponding ui.
// This is basically the core of this particular frontend implementation.  Other frontends have to
// do something similar to this.
void io_thread(UserInputRequest* user_input_request) {
    uint64_t last_version_seen {0};
    auto is_new_version = [&last_version_seen] {
        return GameState::shared_.version_ > last_version_seen;
    };
    while (true) {
        // Sleep until the gamestate changes.  Create a local copy and then work with the copy
        std::unique_lock<std::mutex> lk(GameState::shared_gs_mtx_);
        GameState::cv_.wait(lk, is_new_version);
        GameState gs = GameState::shared_;
        lk.unlock();
        last_version_seen = gs.version_;

        if (gs.state == State::Welcome) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::hide_cursor(out);
            write_intro_screen(gs.w, out);
            std::cout.flush();
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AnyKeyRq>(rq)) {
                std::abort();
            }
            term::wait_any_key();
            std::get<AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter
            term::show_cursor(out);
            std::cout.flush();            
        } else if (gs.state == State::PromptNamesGravPts) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<NamesGravPtsRq>(rq)) {
                std::abort();
            }

            term::prompt_line("Name of Player 1", "Player 1", out);
            std::cout.flush();
            std::string p1_name = term::get_or(std::cin, "Player 1");
            term::prompt_line("Name of Player 2", "Player 2", out);
            std::cout.flush();
            std::string p2_name = term::get_or(std::cin, "Player 2");

            std::optional<int> pts;
            while (!pts) {
                term::prompt_line("Play to how many total points", "3", out);
                std::cout.flush();
                pts = term::try_get_or(std::cin, 3);
            }

            std::optional<double> gravity;
            while (!gravity) {
                term::prompt_line("Gravity in meters/sec^2 (Earth=9.8)", "9.8", out);
                std::cout.flush();
                gravity = term::try_get_or(std::cin, 9.8);
            }

            NamesGravPts ngp{
                .player1_name = std::move(p1_name),
                .player2_name = std::move(p2_name),
                .gravity = *gravity,
                .pts_to_win = *pts
            };
            std::get<NamesGravPtsRq>(rq).p->set_value(std::move(ngp));
        } else if (gs.state == State::NewRound) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AnyKeyRq>(rq)) {
                std::abort();
            }
            
            term::clear_screen(out);
            draw_frame(gs, std::nullopt, "New round (press any key)", out);
            std::cout.flush();
            term::wait_any_key();
            std::get<AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter
        } else if (gs.state == State::PromptAngleVelocity) {
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AngleVelRq>(rq)) {
                std::abort();
            }

            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::show_cursor(out);
            out << "\n"
                << ((gs.current_player == 1) ? gs.p1.name : gs.p2.name)
                << "'s turn.\n";

            std::optional<double> angle {};
            while (!angle) {
                term::prompt_line("Angle (degrees 0-180)", "45.0", out);
                std::cout.flush();
                angle = term::try_get_or(std::cin, 45.0);
            }
            std::optional<double> velocity {};
            while (!velocity) {
                term::prompt_line("Velocity", "60.0", out);
                std::cout.flush();
                velocity = term::try_get_or(std::cin, 60.0);
            }

            AngleVel av{
                .angle = *angle,
                .velocity = *velocity
            };
            std::get<AngleVelRq>(rq).p->set_value(av);
        } else if (gs.state == State::PlayerThrowing) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            
            term::clear_screen(out);
            draw_frame(gs, *gs.banana_pos, gs.current_player == 1 ? "P1 throwing" : "P2 throwing", out);
            std::cout.flush();
        } else if (gs.state == State::ThrowResult) {

            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::clear_screen(out);
            if (gs.last_hit_result == HitResult::HitPlayer1 || gs.last_hit_result == HitResult::HitPlayer2) {
                const char* msg = (gs.player_hit == 1) ? "P1 hit!" : "P2 hit!";
                draw_frame(gs, std::nullopt, msg, out);
            } else if (gs.last_hit_result == HitResult::Offscreen) {
                draw_frame(gs, std::nullopt, "Miss (offscreen)", out);
            } else if (gs.last_hit_result == HitResult::HitBuilding) {
                draw_frame(gs, std::nullopt, "Hit building", out);
            } else {
                draw_frame(gs, std::nullopt, "????????", out);
            }
            std::cout.flush();
        } else if (gs.state == State::GameOver) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::clear_screen(out);
            std::cout << "GAME OVER!\n\n";
            std::cout << gs.p1.name << ": " << gs.p1.score << "\n";
            std::cout << gs.p2.name << ": " << gs.p2.score << "\n\n";
            std::cout << "Press Enter to exit.\n";
            std::cout.flush();
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AnyKeyRq>(rq)) {
                std::abort();
            }
            term::wait_any_key();
            std::get<AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter

            break;  // io thread exits
        }
    } // while (true)
}


int main() {
    UserInputRequest user_input_request;
    std::thread t(io_thread, &user_input_request);
    t.detach();

    Out out{std::ostreambuf_iterator<char>(std::cout)};
    Random rand;
    GameState gs;
    {
        auto [tw, th] = term::term_size();
        gs.w = std::min(120, tw);
        gs.h = std::min(40, th);
    }
    gs.SetState(State::Welcome);
    {
        char c = user_input_request.RequestAndWait<char>();
    }

    // TODO:  Should getting this info be considered part of the core game and moved into the play_match
    // and the library?
    gs.SetState(State::PromptNamesGravPts);
    NamesGravPts ngp = user_input_request.RequestAndWait<NamesGravPts>();
    gs.p1.name = std::move(ngp.player1_name);
    gs.p2.name = std::move(ngp.player2_name);
    gs.to_win = *ngp.pts_to_win; // TODO:  Why optional?
    gs.gravity = *ngp.gravity; // TODO:  Why optional?

    gs.p1.score = 0;
    gs.p2.score = 0;

    play_match(gs, rand, user_input_request);

    gs.SetState(State::GameOver);
    {
        char c = user_input_request.RequestAndWait<char>();
    }

    return 0;
}



