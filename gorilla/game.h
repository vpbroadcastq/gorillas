#pragma once
#include <vector>
#include <string>
#include <random>
#include <optional>
#include "utils.h"

struct Point {
    int x = 0;
    int y = 0;
};

struct vec {
    double x {};
    double y {};
};


// TODO:  Is the width implicit in the size of the vector?
struct City {
    // Do these have to be constrained to be < the terminal dimensions?
    int w = 80;
    int h = 24;
    int ground_y = 0;              // bottom (above UI row)
    std::vector<int> building_top; // size w; y of top of solid column, or
                                   // ground_y+1 if empty

    bool is_solid(int x, int y) const {
        if (x < 0 || x >= w || y < 0 || y >= h) {
            // x || y is out of bounds
            return false;
        }
        return y >= building_top[x] && y <= ground_y;
    }
};

struct Player {
    std::string name;
    Point pos; // top-left of a tiny gorilla sprite
    int score = 0;
};

// Note that GameState does not hold the city?
struct GameState {
    // Terminal dimensions?
    int w = 80;
    int h = 24;
    double gravity = 9.8;
    double wind = 0.0; // roughly “BASIC wind”: -? .. +?
    int to_win = 3;

    Player p1{.name="Player 1"};
    Player p2{.name="Player 2"};
    std::mt19937 rng{std::random_device{}()};
};



// Why does it need to modify GameState?
// Because of the rng and the wind value.  Why is the wind value part of make_city?
City make_city(GameState &gs);
void place_gorillas(GameState& gs, const City &city);

// Draws the full screen
void draw_frame(const GameState& gs, const City& city, std::optional<Point> banana, std::string_view msg, IOut& out);

bool rect_hit(Point p, Point tl, int w, int h);

// Gets the initial velocity vector for a given angle/velocity SCALED FOR THE TERMINAL
vec get_initial_velocity(double angle_deg, double velocity);

// Computes banana trajectory and draws it.
// Decides if there has been a collision.
// TODO:  Separate out the drawing from the physics.  This should just return the trajectory and perhaps
// the hit result.
// Returns: 0 miss, 1 hit P1, 2 hit P2, 3 hit self
int plot_shot_old(GameState& gs, const City& city, int shooter, double angle_deg, double velocity);
int plot_shot_new(GameState& gs, const City& city, int shooter, double angle_deg, double velocity);




