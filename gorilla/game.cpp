#include "game.h"

#include "terminal.h"
#include "utils.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>



GameState GameState::shared_;
std::mutex GameState::shared_gs_mtx_;
std::condition_variable GameState::cv_;


void io_thread(UserInputRequest* user_input_request) {
    uint64_t last_version_seen {0};
    auto is_new_version = [&last_version_seen] {
        return GameState::shared_.version_ > last_version_seen;
    };
    while (true) {
        std::unique_lock<std::mutex> lk(GameState::shared_gs_mtx_);
        GameState::cv_.wait(lk, is_new_version);
        GameState gs = GameState::shared_;
        lk.unlock();
        last_version_seen = gs.version_;

        if (gs.state == State::Welcome) {
            std::unique_lock<std::mutex> term_lk(term::term_mtx);

            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::hide_cursor(out);
            term::write_intro_screen(gs.w, out);
            std::cout.flush();
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AnyKeyRq>(rq)) {
                std::abort();
            }
            term::wait_any_key();
            std::get<AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter
            term::show_cursor(out);
            std::cout.flush();            
            //term::input_data_cv.notify_all();
        } else if (gs.state == State::PromptNamesGravPts) {
            std::unique_lock<std::mutex> term_lk(term::term_mtx);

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
            std::unique_lock<std::mutex> term_lk(term::term_mtx);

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
            
            //term::wait_any_key();
            //term::input_data_cv.notify_all();
        } else if (gs.state == State::PromptAngleVelocity) {
            std::unique_lock<std::mutex> term_lk(term::term_mtx);

            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AngleVelRq>(rq)) {
                std::abort();
            }

            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::show_cursor(out);
            out << "\n"
                << ((gs.current_player == 1) ? gs.p1.name : gs.p2.name)
                << "'s turn.\n";
            /*std::unique_lock<std::mutex> input_lk(term::input_data_mtx);
            term::input_data_odb1.reset();
            term::input_data_odb2.reset();*/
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
            //term::hide_cursor(out);
            //std::cout.flush();
            //term::input_data_cv.notify_all();
        } else if (gs.state == State::PlayerThrowing) {
            std::unique_lock<std::mutex> term_lk(term::term_mtx);
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            
            term::clear_screen(out);
            draw_frame(gs, *gs.banana_pos, gs.current_player == 1 ? "P1 throwing" : "P2 throwing", out);
            std::cout.flush();
        } else if (gs.state == State::ThrowResult) {
            std::unique_lock<std::mutex> term_lk(term::term_mtx);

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
            std::unique_lock<std::mutex> term_lk(term::term_mtx);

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



City make_city(const GameState& gs, IRandom& rand) {
    City city;
    city.w = gs.w;
    city.h = gs.h;
    city.ground_y = gs.h - 2; // last row is UI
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

bool rect_hit(Point p, Point tl, int w, int h) {
    return p.x >= tl.x && p.x < tl.x + w && p.y >= tl.y && p.y < tl.y + h;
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
vec get_initial_scaled_velocity(double angle_deg, double velocity) {
    const double a = angle_deg * std::numbers::pi / 180.0;
    // Terminal-scale tuning.
    const double v = velocity * 0.35;
    const double vx0 = std::cos(a) * v;
    const double vy0 = std::sin(a) * v;

    return vec{.x=vx0, .y=vy0};
}

HitResult plot_shot(GameState& gs, int shooter, double angle_deg, double velocity) {
    if (shooter == 2) {
        angle_deg = 180.0 - angle_deg;
    }

    const double a = angle_deg * std::numbers::pi / 180.0;

    // Terminal-scale tuning.
    // TODO:  How should this be factored out?
    const vec init_v = get_initial_scaled_velocity(angle_deg, velocity);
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


