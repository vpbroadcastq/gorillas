#include "game.h"

#include "private.h"
#include "terminal.h"
#include "utils.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>
#include <numbers>



// TODO:  Shouldn't be global like this; should be passed around with the GameState object
GameState GameState::shared_;
std::mutex GameState::shared_gs_mtx_;
std::condition_variable GameState::cv_;



//
// Main gamne loop
//
// TODO:  Probably this needs to subsume the initial setup of collectung usernames, gravity,
// number of turns, etc?  Should that be considered part of the core game or not?
void play_match(GameState& gs, IRandom& rand, UserInputRequest& user_input_request) {
    Out out{std::ostreambuf_iterator<char>(std::cout)};

    while (gs.p1.score < gs.to_win && gs.p2.score < gs.to_win) {
        gs.city = make_city(gs, rand);
        gs.wind = make_wind(gs, rand);
        place_gorillas(gs, rand);
        gs.current_player = 1;
        gs.SetState(State::NewRound);  // TODO:  This is really "New game" not "New round"
        {
            // Wait for the ui thread to give the ok to start
            char c = user_input_request.RequestAndWait<char>();
        }

        gs.player_hit.reset();
        int curr_round {0};
        while (!gs.player_hit) {
            // On the first pass, don't flip the current_player.  current_player has to be set early
            // on because draw_frame might is called and it reports the current_player before
            // State::PromptAngleVelocity.
            // TODO:  Does it really make sense for current_player to be an optional?
            ++curr_round;
            if (curr_round > 1) {
                gs.current_player = (gs.current_player == 1) ? 2 : 1;
            }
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

            // TODO:  I don't think the game should sleep here; that is the job of the ui thread (if it wants
            // to linger on whatever display state is associated with ThrowResult).  Whet needs to happen though
            // is to ensure that the ui picks up the transition from throwing to ThrowResult.  I am not if sure a
            // rapid transition between ThrowResult and PromptAngleVelocity for the next round will always be
            // caught by the ui thread.  There needs to be some synchronization; the game thread needs to wait
            // for the ui thread to give the go ahead, not just sleep for 300 msec.
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
}

City make_city(const GameState& gs, IRandom& rand) {
    City city;
    city.w = gs.w;
    city.h = gs.h;
    city.ground_y = gs.h - 2; // last row is UI.   TODO:  This infringes on exe responsibilities
    city.building_top.assign(gs.w, city.ground_y + 1);

    // Approximate BASIC skyline: random widths/heights with a “trend”.
    const int min_w = std::max(3, gs.w / 28);
    const int max_w = std::max(min_w + 1, gs.w / 12);
    const int min_h = std::max(3, gs.h / 8);
    const int max_h = std::max(min_h + 1, gs.h / 2);

    const int slope = rand.irand(1, 6);
    int newHt =
        (slope == 1 || slope == 3 || slope == 4 || slope == 5) ? min_h : max_h;
    const int htInc = std::max(1, gs.h / 16);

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
            newHt += (xcur < gs.w / 2 ? 2 * htInc : -2 * htInc);
            break; // V
        case 4:
            newHt += (xcur < gs.w / 2 ? -2 * htInc : 2 * htInc);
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
    while (x < gs.w) {
        slope_step(x);  // Set newHt; always on [min_h, max_h]
        int bw = rand.irand( min_w, max_w);
        if (x + bw > gs.w) {
            bw = gs.w - x;  // Don't overflow the screen to the right
        }

        int bh = rand.irand(min_h, max_h);
        bh = std::clamp((bh + newHt) / 2, min_h, max_h);

        int top = city.ground_y - bh + 1;
        for (int i = 0; i < bw; ++i) {
            city.building_top[x + i] = top;
        }
        x += bw;
    }

    return city;
}

int make_wind(const GameState& gs, IRandom& rand) {
    // BASIC-ish wind: [-5..5] with occasional extra gust.
    int wind = rand.irand(-5, 5);
    if (rand.irand(1, 3) == 1 && wind != 0) {
        int extra = rand.irand(1, 10);
        wind += (wind > 0 ? extra : -extra);
    }

    return wind;
}

// TODO:  Return gorilla positions?  Make it work like make_wind?
void place_gorillas(GameState& gs, IRandom& rand) {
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
    for (int x = 1; x < gs.city.w; ++x) {  // TODO:  Assumes city.w == building_top.size()
        if (gs.city.building_top[x] != top) {  // TODO:  invert and continue;
            if (top <= gs.city.ground_y) {
                segs.push_back({x0, x, top});
            }
            x0 = x;
            top = gs.city.building_top[x];
        }
    }
    if (top <= gs.city.ground_y) {
        segs.push_back({x0, gs.city.w, top});
    }
    if (segs.size() < 4) {
        segs = {{.x0=0, .x1=gs.city.w / 2, .top=gs.city.building_top[gs.city.w / 4]},
                {.x0=gs.city.w / 2, .x1=gs.city.w, .top=gs.city.building_top[3 * gs.city.w / 4]}};
    }

    // TODO:  Casting
    int left_idx = std::clamp(1 + rand.irand(0, 1), 0, (int)segs.size() - 1);
    int right_idx = std::clamp((int)segs.size() - 2 - rand.irand(0, 1), 0,
                               (int)segs.size() - 1);

    auto place = [&](Player &p, int idx) {
        const auto &s = segs[idx];
        int cx = (s.x0 + s.x1) / 2;
        int gy = s.top - 2; // stand slightly above roof
        // gorilla sprite is 2x2-ish
        p.pos = {std::clamp(cx - 1, 1, gs.city.w - 4),
                 std::clamp(gy - 1, 1, gs.city.ground_y - 3)};
    };

    place(gs.p1, left_idx);
    place(gs.p2, right_idx);
}


bool rect_hit(Point p, Point tl, int w, int h) {
    return p.x >= tl.x
        && p.x < (tl.x + w)
        && p.y >= tl.y
        && p.y < (tl.y + h);
}


class banana_trajectory {
    // Initial
    double x0_ {}; // m
    double y0_ {}; // m
    double vx0_ {}; // m/s
    double vy0_ {}; // m/s
    double wind_ {};
    double g_ {};
    // Current
    double x_ {}; // m
    double y_ {}; // m
    double t_ {}; // s
public:
    banana_trajectory(Point p, double vx, double vy, double wind_v, double g) :
        x0_{static_cast<double>(p.x)},
        y0_{static_cast<double>(p.y)},
        vx0_{vx},
        vy0_{vy},
        wind_{wind_v},
        g_{g}
        {}

    // TODO:  Really the user shouldn't be able to specify dt.  User should just ask for a time.
    // dt should be some static constant or something.
    Point step(double dt) {
        t_ += dt;
        x_ = x0_ + vx0_*t_ + 0.5*wind_*t_*t_;
        y_ = y0_ - vy0_*t_ + 0.5*g_*t_*t_;

        return get();
    }

    Point get() const {
        int x = static_cast<int>(std::lround(x_));
        int y = static_cast<int>(std::lround(y_));
        return Point{.x=x, .y=y};
    }
};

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

HitResult plot_shot(GameState& gs, int shooter, double angle_deg, double velocity) {
    if (shooter == 2) {
        angle_deg = 180.0 - angle_deg;
    }

    const double a = angle_deg * std::numbers::pi / 180.0;

    // Terminal-scale tuning.
    // TODO:  How should this be factored out?
    const Vec init_v = get_initial_scaled_velocity(angle_deg, velocity);
    const double wind_ax = (gs.wind / 5.0) * 0.02;
    const double g = (gs.gravity / 9.8) * 0.06;

    const Player &sp = (shooter == 1) ? gs.p1 : gs.p2;
    double x0 = sp.pos.x + 1;  // TODO:  Why +1?
    double y0 = sp.pos.y - 1;  // TODO:  Why -1?
    Point init_pos{.x=static_cast<int>(std::lround(x0)),
                    .y=static_cast<int>(std::lround(y0))};

    banana_trajectory traj(init_pos, init_v.x, init_v.y, wind_ax, g);

    const double dt = 0.12;

    for (int steps = 0; steps < 2000; ++steps) {
        gs.banana_pos = traj.step(dt);
        gs.SetState(State::PlayerThrowing);  // TODO:  Very wasteful; lots of copying here

        if (gs.banana_pos->x < 0 || gs.banana_pos->x >= gs.w || gs.banana_pos->y < 0 || gs.banana_pos->y >= gs.h - 1) {
            return HitResult::Offscreen;
        }

        if (gs.city.is_solid(gs.banana_pos->x, gs.banana_pos->y)) {
            return HitResult::HitBuilding;
        }

        if (rect_hit(*gs.banana_pos, gs.p1.pos, 2, 2)) {
            return HitResult::HitPlayer1;
        }
        if (rect_hit(*gs.banana_pos, gs.p2.pos, 2, 2)) {
            return HitResult::HitPlayer2;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    return HitResult::Offscreen;
}


