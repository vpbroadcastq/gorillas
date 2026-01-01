#include "game.h"

#include "terminal.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>

// Generate a random int on [lo, hi]
static int irand(std::mt19937 &rng, int lo, int hi) {
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(rng);
}

// Why does it need to modify GameState?
// Because of the rng and the wind value.  Why is the wind value part of make_city?
City make_city(GameState &gs) {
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

    int slope = irand(gs.rng, 1, 6);
    int newHt =
        (slope == 1 || slope == 3 || slope == 4 || slope == 5) ? min_h : max_h;
    int htInc = std::max(1, gs.h / 16);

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
        slope_step(x);
        int bw = irand(gs.rng, min_w, max_w);
        if (x + bw > gs.w) {
            bw = gs.w - x;
        }

        int bh = irand(gs.rng, min_h, max_h);
        bh = std::clamp((bh + newHt) / 2, min_h, max_h);

        int top = city.ground_y - bh + 1;
        for (int i = 0; i < bw; ++i) {
            city.building_top[x + i] = top;
        }
        x += bw;
    }

    // BASIC-ish wind: [-5..5] with occasional extra gust.
    int wind = irand(gs.rng, -5, 5);
    if (irand(gs.rng, 1, 3) == 1 && wind != 0) {
        int extra = irand(gs.rng, 1, 10);
        wind += (wind > 0 ? extra : -extra);
    }
    gs.wind = static_cast<double>(wind);

    return city;
}

void place_gorillas(GameState& gs, const City &city) {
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
    int top = city.building_top[0];  // TODO:  Assumes !empty
    for (int x = 1; x < city.w; ++x) {  // TODO:  Assumes city.w == building_top.size()
        if (city.building_top[x] != top) {  // TODO:  invert and continue;
            if (top <= city.ground_y) {
                segs.push_back({x0, x, top});
            }
            x0 = x;
            top = city.building_top[x];
        }
    }
    if (top <= city.ground_y) {
        segs.push_back({x0, city.w, top});
    }
    if (segs.size() < 4) {
        segs = {{.x0=0, .x1=city.w / 2, .top=city.building_top[city.w / 4]},
                {.x0=city.w / 2, .x1=city.w, .top=city.building_top[3 * city.w / 4]}};
    }

    // TODO:  Casting
    int left_idx = std::clamp(1 + irand(gs.rng, 0, 1), 0, (int)segs.size() - 1);
    int right_idx = std::clamp((int)segs.size() - 2 - irand(gs.rng, 0, 1), 0,
                               (int)segs.size() - 1);

    auto place = [&](Player &p, int idx) {
        const auto &s = segs[idx];
        int cx = (s.x0 + s.x1) / 2;
        int gy = s.top - 2; // stand slightly above roof
        // gorilla sprite is 2x2-ish
        p.pos = {std::clamp(cx - 1, 1, city.w - 4),
                 std::clamp(gy - 1, 1, city.ground_y - 3)};
    };

    place(gs.p1, left_idx);
    place(gs.p2, right_idx);
}

// Draws the full screen
void draw_frame(const GameState& gs, const City& city, std::optional<Point> banana, std::string_view msg, IOut& out) {
    // TODO:  Could this be done with a single allocation?  mdspan?
    std::vector<std::string> buf(gs.h, std::string(gs.w, ' '));

    // Buildings
    for (int x = 0; x < city.w; ++x) {
        int t = city.building_top[x];
        for (int y = t; y <= city.ground_y; ++y) {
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

int plot_shot_new(GameState& gs, const City& city, int shooter, double angle_deg, double velocity) {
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

    Out out{std::ostreambuf_iterator<char>(std::cout)};
    for (int steps = 0; steps < 2000; ++steps) {
        Point p = traj.step(dt);

        if (p.x < 0 || p.x >= gs.w || p.y < 0 || p.y >= gs.h - 1) {
            term::clear_screen(out);
            draw_frame(gs, city, std::nullopt, "Miss (offscreen)", out);
            std::cout.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            return 0;
        }

        if (city.is_solid(p.x, p.y)) {
            term::clear_screen(out);
            draw_frame(gs, city, p, "Hit building", out);
            std::cout.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            return 0;
        }

        if (rect_hit(p, gs.p1.pos, 2, 2)) {
            return 1;
        }
        if (rect_hit(p, gs.p2.pos, 2, 2)) {
            return 2;
        }
        term::clear_screen(out);
        draw_frame(gs, city, p, shooter == 1 ? "P1 throwing" : "P2 throwing", out);
        std::cout.flush();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    return 0;
}



// Computes banana trajectory and draws it.
// TODO:  Separate out the drawing from the physics.  This should just return the trajectory and perhaps
// the hit result.
// Returns: 0 miss, 1 hit P1, 2 hit P2, 3 hit self
// TODO:  This is too coupled to gamestate/city/shooter
/*int plot_shot_old(GameState& gs, const City& city, int shooter, double angle_deg, double velocity) {
    if (shooter == 2) {
        angle_deg = 180.0 - angle_deg;
    }

    if (velocity < 2.0) {
        return 3; // too slow -> self hit
    }

    const double pi = 3.14159265358979323846;  // TODO:  std::numbers
    const double a = angle_deg * pi / 180.0;

    // Terminal-scale tuning.
    const double v = velocity * 0.35;
    const double vx0 = std::cos(a) * v;
    const double vy0 = std::sin(a) * v;

    const double wind_ax = (gs.wind / 5.0) * 0.02;
    const double g = (gs.gravity / 9.8) * 0.06;

    const Player &sp = (shooter == 1) ? gs.p1 : gs.p2;
    double x0 = sp.pos.x + 1;  // TODO:  Why +1?
    double y0 = sp.pos.y - 1;  // TODO:  Why -1?

    const double dt = 0.12;
    double t = 0.0;

    Out out{std::ostreambuf_iterator<char>(std::cout)};
    for (int steps = 0; steps < 2000; ++steps) {
        t += dt;
        const double xf = x0 + vx0 * t + 0.5 * wind_ax * t * t;
        const double yf = y0 - vy0 * t + 0.5 * g * t * t;

        Point p{(int)std::lround(xf), (int)std::lround(yf)};

        if (p.x < 0 || p.x >= gs.w || p.y < 0 || p.y >= gs.h - 1) {
            term::clear_screen(out);
            draw_frame(gs, city, std::nullopt, "Miss (offscreen)", out);
            std::cout.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            return 0;
        }

        if (city.is_solid(p.x, p.y)) {
            term::clear_screen(out);
            draw_frame(gs, city, p, "Hit building", out);
            std::cout.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            return 0;
        }

        if (rect_hit(p, gs.p1.pos, 2, 2)) {
            return 1;
        }
        if (rect_hit(p, gs.p2.pos, 2, 2)) {
            return 2;
        }

        term::clear_screen(out);
        draw_frame(gs, city, p, shooter == 1 ? "P1 throwing" : "P2 throwing", out);
        std::cout.flush();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    return 0;
}*/

