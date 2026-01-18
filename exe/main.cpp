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


//
// TODO:  Finish transition to UserInputRequest
// TODO:  Something better for the io thread than just some random free function
//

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

//
// Main gamne loop
//
static void play_match(GameState& gs, IRandom& rand, UserInputRequest& user_input_request) {
    Out out{std::ostreambuf_iterator<char>(std::cout)};

    while (gs.p1.score < gs.to_win && gs.p2.score < gs.to_win) {
        gs.wind = make_wind(gs, rand);
        place_gorillas(gs, rand);
        gs.SetState(State::NewRound);
        {
            char c = user_input_request.RequestAndWait<char>();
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
                AngleVel av = user_input_request.RequestAndWait<AngleVel>();
                gs.current_angle = av.angle;
                gs.current_velocity = av.velocity;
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

    gs.SetState(State::PromptNamesGravPts);
    NamesGravPts ngp = user_input_request.RequestAndWait<NamesGravPts>();
    gs.p1.name = std::move(ngp.player1_name);
    gs.p2.name = std::move(ngp.player2_name);
    gs.to_win = *ngp.pts_to_win; // TODO:  Why optional?
    gs.gravity = *ngp.gravity; // TODO:  Why optional?

    gs.p1.score = 0;
    gs.p2.score = 0;

    gs.city = make_city(gs, rand);  // TODO:  I'm not making a new city each round???
    play_match(gs, rand, user_input_request);

    gs.SetState(State::GameOver);
    {
        char c = user_input_request.RequestAndWait<char>();
    }

    return 0;
}



