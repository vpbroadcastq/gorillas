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
static void play_match(GameState& gs, IRandom& rand) {
    Out out{std::ostreambuf_iterator<char>(std::cout)};

    while (gs.p1.score < gs.to_win && gs.p2.score < gs.to_win) {
        gs.wind = make_wind(gs, rand);
        place_gorillas(gs, rand);
        gs.SetState(State::NewRound);
        {
            std::unique_lock<std::mutex> term_data_lk(term::input_data_mtx);
            term::input_data_cv.wait(term_data_lk);
        }

        gs.player_hit.reset();
        while (!gs.player_hit) {
            // On the first pass, gs.current_player is empty, so player 1 is selected
            gs.current_player = (gs.current_player == 1) ? 2 : 1;
            gs.last_hit_result.reset();
            gs.current_angle.reset();
            gs.current_velocity.reset();
            gs.SetState(State::PromptAngleVelocity);
            {
                std::unique_lock<std::mutex> term_data_lk(term::input_data_mtx);
                term::input_data_cv.wait(term_data_lk);
                gs.current_angle = term::input_data_odb1;
                gs.current_velocity = term::input_data_odb2;
                term::input_data_odb1.reset();
                term::input_data_odb2.reset();
            }

            gs.last_hit_result = plot_shot(gs, *gs.current_player, *gs.current_angle, *gs.current_velocity);
            if (gs.last_hit_result == HitResult::HitPlayer1) {
                gs.player_hit = 1;
                gs.p2.score++;
                //victory_dance(gs, 3 - *gs.current_player);
            } else if (gs.last_hit_result == HitResult::HitPlayer2) {
                gs.player_hit = 2;
                gs.p1.score++;
                //victory_dance(gs, 1);
            }
            gs.SetState(State::ThrowResult);

            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
    gs.state = State::GameOver;
}

int main() {
    std::thread t(io_thread);
    t.detach();
    // The render thread has to make it to its cv.wait before gs sends the first notification.  Obviously
    // need a better fix for this.
    //std::this_thread::sleep_for(std::chrono::milliseconds(100));

    Out out{std::ostreambuf_iterator<char>(std::cout)};
    Random rand;
    GameState gs;
    {
        auto [tw, th] = term::term_size();
        gs.w = std::min(120, tw);
        gs.h = std::min(40, th);
    }
    gs.SetState(State::Welcome);

    // Wait for the UI thread to pass the user input back
    {
        std::unique_lock<std::mutex> term_data_lk(term::input_data_mtx);
        term::input_data_cv.wait(term_data_lk);
    }

    // TODO
    // The render thread should really collect all of this by itself (both names, pts2win, gravbity, etc)
    // in one shot and pass it all back.  A form on a GUI would work this way.  The main game state does
    // not need to intervene at all.
    gs.SetState(State::PromptPlayer1);
    {
        std::unique_lock<std::mutex> term_data_lk(term::input_data_mtx);
        term::input_data_cv.wait(term_data_lk);
        gs.p1.name = term::input_data;
        term::input_data.clear();
    }
    if (gs.p1.name.size() > 10) {
        gs.p1.name.resize(10);
    }

    gs.SetState(State::PromptPlayer2);
    {
        std::unique_lock<std::mutex> term_data_lk(term::input_data_mtx);
        term::input_data_cv.wait(term_data_lk);
        gs.p2.name = term::input_data;
        term::input_data.clear();
    }
    if (gs.p2.name.size() > 10) {
        gs.p2.name.resize(10);
    }

    gs.SetState(State::PromptPtsToWin);
    {
        std::unique_lock<std::mutex> term_data_lk(term::input_data_mtx);
        term::input_data_cv.wait(term_data_lk);
        gs.to_win = *term::input_data_oint;
        term::input_data.clear();
    }

    gs.SetState(State::PromptGravity);
    {
        std::unique_lock<std::mutex> term_data_lk(term::input_data_mtx);
        term::input_data_cv.wait(term_data_lk);
        gs.gravity = *term::input_data_odb1;
        term::input_data.clear();
    }

    gs.p1.score = 0;
    gs.p2.score = 0;

    gs.city = make_city(gs, rand);  // TODO:  I'm not making a new city each round???
    play_match(gs, rand);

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

