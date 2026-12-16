#include "game.h"

#include "private.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>
#include <numbers>
#include <memory>


namespace grla {

//
// Main gamne loop
//
void PlayMatch(GameStatePublisher& gsp, UserInputRequest& user_input_request) {
    // Local copy of GameState owned by the game thread.  This is updated and then copied into gsp
    GameState gs {};

    gs.state = State::Welcome;
    gsp.Update(gs);
    ArenaParams arena = user_input_request.RequestAndWait<ArenaParams>();

    gs.state = State::PromptNamesGravPts;
    gsp.Update(gs);
    NamesGravPts ngp = user_input_request.RequestAndWait<NamesGravPts>();
    gs.p1name = std::move(ngp.player1_name);
    gs.p2name = std::move(ngp.player2_name);
    gs.pts_to_win = ngp.pts_to_win;
    gs.gravity = ngp.gravity;
    gs.p1_score = 0;
    gs.p2_score = 0;

    Random rand {};
    while (gs.p1_score < gs.pts_to_win && gs.p2_score < gs.pts_to_win) {
        gs.city = MakeCity(arena.w, arena.h, rand);
        gs.wind = MakeWind(rand);
        std::pair<Point,Point> gorilla_positions = PlaceGorillas(gs, rand);
        gs.p1_pos = gorilla_positions.first;
        gs.p2_pos = gorilla_positions.second;
        gs.current_player = 1;
        gs.state = State::NewRound;
        gsp.Update(gs);
        {
            // Wait for the ui thread to give the ok to start
            char c = user_input_request.RequestAndWait<char>();
        }

        int curr_round {0};
        bool hit_player {false};
        while (!hit_player) {
            // On the first pass, don't flip the current_player.  current_player has to be set early
            // on because draw_frame might is called and it reports the current_player before
            // State::PromptAngleVelocity.
            // TODO:  Does it really make sense for current_player to be an optional?
            ++curr_round;
            if (curr_round > 1) {
                gs.current_player = (gs.current_player == 1) ? 2 : 1;
            }
            gs.last_throw_result.reset();
            gs.current_angle.reset();
            gs.current_velocity.reset();
            gs.state = State::PromptAngleVelocity;
            gsp.Update(gs);
            {
                AngleVel av = user_input_request.RequestAndWait<AngleVel>();
                gs.current_angle = av.angle;
                gs.current_velocity = av.velocity;
            }
            // TODO:  Technically at this point the ui thread is probably displaying the correct angle and velocity
            //        but its gs object is out of date wrt these parameters.  This is a general problem with any user
            //        input that affects gs directly.

            gs.last_throw_result = ThrowBanana(gs);
            if (gs.last_throw_result->outcome == ThrowResult::Outcome::HitPlayer1) {
                gs.p2_score++;
                hit_player = true;
            } else if (gs.last_throw_result->outcome == ThrowResult::Outcome::HitPlayer2) {
                gs.p1_score++;
                hit_player = true;
            }
            gs.state = State::ThrowResult;
            gsp.Update(gs);
            {
                // Wait for ui to ack the ThrowResult state
                [[maybe_unused]] char c = user_input_request.RequestAndWait<char>();
            }
        }
    }

    gs.state = State::GameOver;
    gsp.Update(gs);
    {
        [[maybe_unused]] char c = user_input_request.RequestAndWait<char>();
    }
}




bool RectHit(Point p, Point tl, int w, int h) {
    return p.x >= tl.x
        && p.x < (tl.x + w)
        && p.y >= tl.y
        && p.y < (tl.y + h);
}



//
// GameStatePublisher
//
void GameStatePublisher::Update(GameState next) {
    auto HasBeenObserved = [this]() -> bool {
        return !state_;
    };
    std::unique_lock lk(mtx_);
    cv_observed_.wait(lk, HasBeenObserved);
    state_ = std::move(next);
    lk.unlock();
    cv_updated_.notify_all();
}

GameState GameStatePublisher::Get() {
    auto HasValue = [this]() -> bool {
        return static_cast<bool>(state_);
    };
    std::unique_lock lk(mtx_);
    cv_updated_.wait(lk, HasValue);
    GameState state = std::move(*state_);
    state_.reset();
    lk.unlock();
    cv_observed_.notify_all();
    return std::move(state);
}

} // namespace grla

