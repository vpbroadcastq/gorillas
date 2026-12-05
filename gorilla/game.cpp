#include "game.h"

#include "private.h"
#include "terminal.h"
#include "utils.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>
#include <numbers>
#include <memory>



// TODO:  Shouldn't be global like this; should be passed around with the GameState object
//GameState GameState::shared_;
//std::mutex GameState::shared_gs_mtx_;
//std::condition_variable GameState::cv_;



//
// Main gamne loop
//
// TODO:  Probably this needs to subsume the initial setup of collectung usernames, gravity,
// number of turns, etc?  Should that be considered part of the core game or not?
void play_match(GameStatePublisher& gsp, IRandom& rand, UserInputRequest& user_input_request) {
    GameState gs = *(gsp.Get());  // Note: COPY

    gs.state = State::PromptNamesGravPts;
    gsp.Update(std::make_shared<GameState>(gs));
    NamesGravPts ngp = user_input_request.RequestAndWait<NamesGravPts>();
    gs.p1name = std::move(ngp.player1_name);
    gs.p2name = std::move(ngp.player2_name);
    gs.pts_to_win = *ngp.pts_to_win; // TODO:  Why optional?
    gs.gravity = *ngp.gravity; // TODO:  Why optional?
    gs.p1_score = 0;
    gs.p2_score = 0;

    while (gs.p1_score < gs.pts_to_win && gs.p2_score < gs.pts_to_win) {
        // TODO:  Super weird.  Because the ui thread is what sets w and h it does so into a not
        // properly constructed city on the GameState.
        gs.city = make_city(gs.city.w, gs.city.h, rand);
        gs.wind = make_wind(rand);
        std::pair<Point,Point> gorilla_positions = place_gorillas(gs, rand);
        gs.p1_pos = gorilla_positions.first;
        gs.p2_pos = gorilla_positions.second;
        gs.current_player = 1;
        gs.state = State::NewRound;
        gsp.Update(std::make_shared<GameState>(gs));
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
            gsp.Update(std::make_shared<GameState>(gs));
            {
                AngleVel av = user_input_request.RequestAndWait<AngleVel>();
                gs.current_angle = av.angle;
                gs.current_velocity = av.velocity;
            }
            // TODO:  Technically at this point the ui thread is probably displaying the correct angle and velocity
            //        but its gs object is out of date wrt these parameters.  This is a general problem with any user
            //        input that affects gs directly.

            gs.last_throw_result = throw_banana(gs);
            if (gs.last_throw_result->outcome == ThrowResult::Outcome::HitPlayer1) {
                gs.p2_score++;
                hit_player = true;
                //victory_dance(gs, 3 - *gs.current_player);
            } else if (gs.last_throw_result->outcome == ThrowResult::Outcome::HitPlayer2) {
                gs.p1_score++;
                hit_player = true;
                //victory_dance(gs, 1);
            }
            gs.state = State::ThrowResult;
            gsp.Update(std::make_shared<GameState>(gs));

            // TODO:  I don't think the game should sleep here; that is the job of the ui thread (if it wants
            // to linger on whatever display state is associated with ThrowResult).  What needs to happen though
            // is to ensure that the ui picks up the transition from throwing to ThrowResult.  I am not sure if a
            // rapid transition between ThrowResult and PromptAngleVelocity for the next round will always be
            // caught by the ui thread.  There needs to be some synchronization; the game thread needs to wait
            // for the ui thread to give the go ahead, not just sleep for 300 msec.
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }

    gs.state = State::GameOver;
    gsp.Update(std::make_shared<GameState>(gs));
    {
        char c = user_input_request.RequestAndWait<char>();
    }
}


City make_city(int w, int h, IRandom& rand) {
    City city;
    city.w = w;
    city.h = h;
    city.ground_y = h - 2; // last row is UI.   TODO:  This infringes on exe responsibilities
    city.building_top.assign(w, city.ground_y + 1);

    // Approximate BASIC skyline: random widths/heights with a “trend”.
    const int min_w = std::max(3, w/28);
    const int max_w = std::max(min_w+1, w/12);
    const int min_h = std::max(3, h/8);
    const int max_h = std::max(min_h+1, h/2);

    const int slope = rand.irand(1, 6);
    int newHt = (slope == 1 || slope == 3 || slope == 4 || slope == 5) ? min_h : max_h;
    const int htInc = std::max(1, h/16);

    // Sets newHt.  The idea is that newHt varies systematically with x to bias the building heights to generate
    // some sort of "interesting" shape.
    auto slope_step = [&](int xcur) {
        switch (slope) {
        case 1:
            newHt += htInc;
            break; // upward
        case 2:
            newHt -= htInc;
            break; // downward
        case 3:
        case 5:
            newHt += (xcur < w/2 ? 2*htInc : -2*htInc);
            break; // V
        case 4:
            newHt += (xcur < w/2 ? -2*htInc : 2*htInc);
            break; // inverted V
        case 6:
            newHt -= htInc;
            break;
        default:
            break;
        }
        newHt = std::clamp(newHt, min_h, max_h);
    };

    int x = 0;
    while (x < w) {
        slope_step(x);  // Set newHt; always on [min_h, max_h]
        int bw = rand.irand( min_w, max_w);
        if (x + bw > w) {
            bw = w - x;  // Don't overflow the screen to the right
        }

        int bh = rand.irand(min_h, max_h);
        bh = std::clamp((bh+newHt)/2, min_h, max_h);

        int top = city.ground_y - bh + 1;
        for (int i = 0; i < bw; ++i) {
            city.building_top[x+i] = top;
        }
        x += bw;
    }

    return city;
}


int make_wind(IRandom& rand) {
    // BASIC-ish wind: [-5..5] with occasional extra gust.
    int wind = rand.irand(-5, 5);
    if (rand.irand(1, 3) == 1 && wind != 0) {
        int extra = rand.irand(1, 10);
        wind += (wind > 0 ? extra : -extra);
    }

    return wind;
}


// TODO:  Return gorilla positions?  Make it work like make_wind?
// TODO:  This should just return a pair of points and take GameState by const&
std::pair<Point,Point> place_gorillas(const GameState& gs, IRandom& rand) {
    int w = gs.city.w;
    int h = gs.city.h;
    // Find building segments (where top changes) and place near edges.
    struct Seg {
        int x0 {};
        int x1 {};
        int top {};
    };
    // segs is a vector of adjacent building position pairs where the height of the leftmost
    // building (located at x0) is different from that of the rightmost building (located at x1),
    // and where the height of the leftmost building is <= city.ground_y.  Note that this is not
    // the case if (segs.size() < 4); see the check below the loop.
    // All but if two indices in city.building_top are the same height then they correspond to the
    // same building... this loop is finding the boundaries between buildings.
    std::vector<Seg> segs;
    int x0 = 0;
    int top = gs.city.building_top[0];  // TODO:  Assumes !empty
    for (int x = 1; x < w; ++x) {  // TODO:  Assumes city.w == building_top.size()
        if (gs.city.building_top[x] != top) {  // TODO:  invert and continue;
            if (top <= gs.city.ground_y) {
                segs.push_back({x0, x, top});
            }
            x0 = x;
            top = gs.city.building_top[x];
        }
    }
    if (top <= gs.city.ground_y) {
        segs.push_back({x0, w, top});
    }
    if (segs.size() < 4) {
        segs = {{.x0=0, .x1=w/2, .top=gs.city.building_top[w/4]},
                {.x0=w/2, .x1=w, .top=gs.city.building_top[3*w/4]}};
    }

    // TODO:  Casting
    int left_idx = std::clamp(1 + rand.irand(0, 1), 0, (int)segs.size() - 1);
    int right_idx = std::clamp((int)segs.size()-2-rand.irand(0, 1), 0, (int)segs.size()-1);

    auto place = [&](int idx) -> Point {
        const auto& s = segs[idx];
        int cx = (s.x0 + s.x1) / 2;
        int gy = s.top - 2; // stand slightly above roof
        // gorilla sprite is 2x2-ish
        Point pos = {std::clamp(cx-1, 1, w-4), std::clamp(gy-1, 1, gs.city.ground_y-3)};
        return pos;
    };

    return std::pair{place(left_idx), place(right_idx)};
    //gs.p1_pos = 
    //gs.p2_pos = ;
}


bool rect_hit(Point p, Point tl, int w, int h) {
    return p.x >= tl.x
        && p.x < (tl.x + w)
        && p.y >= tl.y
        && p.y < (tl.y + h);
}


// TODO:  Terminal scaling factors should be constants somewhere
// TODO:  Seperate scaling from conversion between vector & algne-magnitude rpresentations
Vec get_initial_scaled_velocity(double angle_deg, double velocity) {
    const double a = angle_deg * std::numbers::pi / 180.0;
    // Terminal-scale tuning.
    const double v = velocity * 0.35;
    const double vx0 = std::cos(a) * v;
    const double vy0 = std::sin(a) * v;

    return Vec{.x=vx0, .y=vy0};
}


// TODO:  shooter, angle_deg, velocity are all data on GameState.  Why the duplicate parameters?
ThrowResult throw_banana(const GameState& gs) {
    //GameState gs = *(gsp.Get());
    int shooter = *gs.current_player;
    double angle_deg = *gs.current_angle;
    double velocity = *gs.current_velocity;

    if (shooter == 2) {
        angle_deg = 180.0 - angle_deg;
    }

    const double a = angle_deg * std::numbers::pi / 180.0;

    // Terminal-scale tuning.
    // TODO:  How should this be factored out?
    const Vec init_v = get_initial_scaled_velocity(angle_deg, velocity);
    const double wind_ax = (gs.wind/5.0) * 0.02;
    const double g = (gs.gravity/9.8) * 0.06;

    Point init_pos {};
    if (shooter == 1) {
        double x0 = gs.p1_pos.x + 1;  // TODO:  Why +1?
        double y0 = gs.p1_pos.y - 1;  // TODO:  Why -1?
        init_pos = Point{.x=static_cast<int>(std::lround(x0)), .y=static_cast<int>(std::lround(y0))};  // TODO:  lround()??
    } else {
        double x0 = gs.p2_pos.x + 1;  // TODO:  Why +1?
        double y0 = gs.p2_pos.y - 1;  // TODO:  Why -1?
        init_pos = Point{.x=static_cast<int>(std::lround(x0)), .y=static_cast<int>(std::lround(y0))};
    }

    BananaTrajectory traj(init_pos, init_v.x, init_v.y, wind_ax, g);

    const double dt = 0.12;
    Point banana_pos {};
    for (int steps = 0; steps < 2000; ++steps) {
        banana_pos = traj.Step(dt);

        if (banana_pos.x < 0 || banana_pos.x >= gs.city.w
            || banana_pos.y < 0 || banana_pos.y >= gs.city.h - 1) {
            return ThrowResult {.traj=traj, .outcome=ThrowResult::Outcome::Offscreen, .impact=banana_pos};
        }

        if (gs.city.is_solid(banana_pos.x, banana_pos.y)) {
            return ThrowResult {.traj=traj, .outcome=ThrowResult::Outcome::HitBuilding, .impact=banana_pos};
        }

        if (rect_hit(banana_pos, gs.p1_pos, 2, 2)) {
            return ThrowResult {.traj=traj, .outcome=ThrowResult::Outcome::HitPlayer1, .impact=banana_pos};
        }
        if (rect_hit(banana_pos, gs.p2_pos, 2, 2)) {
            return ThrowResult {.traj=traj, .outcome=ThrowResult::Outcome::HitPlayer2, .impact=banana_pos};
        }
    }

    return ThrowResult {.traj=traj, .outcome=ThrowResult::Outcome::Offscreen, .impact=banana_pos};
}


