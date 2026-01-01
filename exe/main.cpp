// QBasic GORILLAS (1990) — Linux terminal (ANSI) adaptation.
// - No graphics libraries; draws an ASCII skyline + gorillas + banana.
// - Uses termios on Unix for “press any key” and animation.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -pedantic gorillas.cpp -o gorillas
// Run:   ./gorillas

#include <gorilla/terminal.h>
#include <gorilla/game.h>
#include <gorilla/utils.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <thread>


static void prompt_line(std::string_view prompt, std::string_view def, IOut& out) {
    out << prompt;
    if (!def.empty()) {
        out << " [" << def << "]";
    }
    out << ": ";
}


static void victory_dance(GameState &gs, int winner) {
    Out out{std::ostreambuf_iterator<char>(std::cout)};
    for (int i = 0; i < 6; ++i) {
        term::clear_screen(out);
        draw_frame(gs, std::nullopt,
                   winner == 1 ? "P1 wins the round" : "P2 wins the round", out);
        std::cout.flush();
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
    }
}

//
// Main gamne loop
//
static void play_match(GameState& gs) {
    Out out{std::ostreambuf_iterator<char>(std::cout)};
    int tosser = 2; // so the first toggle picks P1
    while (gs.p1.score < gs.to_win && gs.p2.score < gs.to_win) {
        gs.wind = make_wind(gs);
        place_gorillas(gs);
        
        gs.state = State::NewRound;
        term::clear_screen(out);
        draw_frame(gs, std::nullopt, "New round (press any key)", out);
        std::cout.flush();
        term::wait_any_key();

        bool hit = false;
        while (!hit) {
            tosser = (tosser == 1) ? 2 : 1;

            gs.state = State::PlayerPromptAngle;
            term::show_cursor(out);
            std::cout << "\n"
                      << ((tosser == 1) ? gs.p1.name : gs.p2.name)
                      << "'s turn.\n";
            std::optional<double> angle;
            while (!angle) {
                prompt_line("Angle (degrees 0-180)", "45.0", out);
                angle = term::try_get_or(std::cin, 45.0);
            }
            gs.state = State::PlayerPromptVel;
            std::optional<double> vel;
            while (!vel) {
                prompt_line("Velocity", "60.0", out);
                vel = term::try_get_or(std::cin, 60.0);
            }
            term::hide_cursor(out);

            gs.state = State::PlayerThrowing;
            int result = plot_shot(gs, tosser, *angle, *vel);
            gs.state = State::ThrowResult;
            if (result == 0) {
                term::clear_screen(out);
                draw_frame(gs, std::nullopt, "Miss", out);
                std::cout.flush();
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                continue;
            }

            // Score update (BASIC: HITSELF gives point to opponent)
            if (result == 3) {
                if (tosser == 1) {
                    gs.p2.score++;
                } else {
                    gs.p1.score++;
                }
                victory_dance(gs, 3 - tosser);
            } else if (result == 1) {
                gs.p1.score++;
                victory_dance(gs, 1);
            } else if (result == 2) {
                gs.p2.score++;
                victory_dance(gs, 2);
            }

            hit = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
    gs.state = State::GameOver;
}

int main() {
    Out out{std::ostreambuf_iterator<char>(std::cout)};
    auto [tw, th] = term::term_size();

    GameState gs;
    gs.w = std::min(120, tw);
    gs.h = std::min(40, th);

    term::hide_cursor(out);
    term::write_intro_screen(gs.w, out);
    std::cout.flush();
    term::wait_any_key();

    term::show_cursor(out);
    gs.state = State::PromptPlayer1;
    prompt_line("Name of Player 1", "Player 1", out);
    std::cout.flush();
    gs.p1.name = term::get_or(std::cin, "Player 1");
    if (gs.p1.name.size() > 10) {
        gs.p1.name.resize(10);
    }
    gs.state = State::PromptPlayer2;
    prompt_line("Name of Player 2", "Player 2", out);
    std::cout.flush();
    gs.p2.name = term::get_or(std::cin, "Player 2");
    if (gs.p2.name.size() > 10) {
        gs.p2.name.resize(10);
    }

    gs.state = State::PromptPtsToWin;
    std::optional<int> pts_to_win;
    while (!pts_to_win) {
        prompt_line("Play to how many total points", "3", out);
        pts_to_win = term::try_get_or(std::cin, 3);
    }
    gs.to_win = *pts_to_win;

    gs.state = State::PromptGravity;
    std::optional<double> gravity;
    while (!gravity) {
        prompt_line("Gravity in meters/sec^2 (Earth=9.8)", "9.8", out);
        gravity = term::try_get_or(std::cin, 9.8);
    }
    gs.gravity = *gravity;

    gs.p1.score = 0;
    gs.p2.score = 0;

    term::hide_cursor(out);
    gs.city = make_city(gs);
    play_match(gs);

    term::show_cursor(out);
    term::clear_screen(out);
    std::cout << "GAME OVER!\n\n";
    std::cout << gs.p1.name << ": " << gs.p1.score << "\n";
    std::cout << gs.p2.name << ": " << gs.p2.score << "\n\n";
    std::cout << "Press Enter to exit.\n";
    std::cout.flush();
    std::string dummy;
    std::getline(std::cin, dummy);

    term::show_cursor(out);
    std::cout.flush();
    return 0;
}

