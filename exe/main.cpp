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



static void victory_dance(GameState &gs, const City &city, int winner) {
    for (int i = 0; i < 6; ++i) {
        draw_frame(gs, city, std::nullopt,
                   winner == 1 ? "P1 wins the round" : "P2 wins the round");
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
    }
}

static void play_match(GameState& gs) {
    int tosser = 2; // so the first toggle picks P1
    while (gs.p1.score < gs.to_win && gs.p2.score < gs.to_win) {
        City city = make_city(gs);
        place_gorillas(gs, city);

        draw_frame(gs, city, std::nullopt, "New round (press any key)");
        term::wait_any_key();

        bool hit = false;
        while (!hit) {
            tosser = (tosser == 1) ? 2 : 1;

            term::show_cursor();
            std::cout << "\n"
                      << ((tosser == 1) ? gs.p1.name : gs.p2.name)
                      << "'s turn.\n";
            double angle = term::prompt_double_or("Angle (degrees 0-180)", 45.0);
            double vel = term::prompt_double_or("Velocity", 60.0);
            term::hide_cursor();

            int result = plot_shot(gs, city, tosser, angle, vel);
            if (result == 0) {
                draw_frame(gs, city, std::nullopt, "Miss");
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
                victory_dance(gs, city, 3 - tosser);
            } else if (result == 1) {
                gs.p1.score++;
                victory_dance(gs, city, 1);
            } else if (result == 2) {
                gs.p2.score++;
                victory_dance(gs, city, 2);
            }

            hit = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
}

int main() {
    Out out{std::ostreambuf_iterator<char>(std::cout)};
    auto [tw, th] = term::term_size();

    GameState gs;
    gs.w = std::min(120, tw);
    gs.h = std::min(40, th);

    term::hide_cursor();
    term::write_intro_screen_and_wait_for_input(gs.w, out);

    term::show_cursor();
    gs.p1.name = term::prompt_line("Name of Player 1", "Player 1", out);
    if (gs.p1.name.size() > 10) {
        gs.p1.name.resize(10);
    }
    gs.p2.name = term::prompt_line("Name of Player 2", "Player 2", out);
    if (gs.p2.name.size() > 10) {
        gs.p2.name.resize(10);
    }

    gs.to_win = term::prompt_int_or("Play to how many total points", 3, 1, 99);
    gs.gravity = term::prompt_double_or("Gravity in meters/sec^2 (Earth=9.8)", 9.8);

    gs.p1.score = 0;
    gs.p2.score = 0;

    term::hide_cursor();
    play_match(gs);

    term::show_cursor();
    term::clear_screen();
    std::cout << "GAME OVER!\n\n";
    std::cout << gs.p1.name << ": " << gs.p1.score << "\n";
    std::cout << gs.p2.name << ": " << gs.p2.score << "\n\n";
    std::cout << "Press Enter to exit.\n";
    std::string dummy;
    std::getline(std::cin, dummy);

    term::show_cursor();
    return 0;
}

