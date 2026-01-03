#pragma once
#include <condition_variable>
#include <mutex>
#include <vector>
#include <string>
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

enum class HitResult {
    Offscreen,
    HitBuilding,
    HitPlayer1,
    HitPlayer2,
};

// I won't need all these.  For example, probably can colapse Player1Throw and Player2Throw
// into a single state and distinguish the current player by looking at some other data.
enum class State {
    Initializing,
    Welcome,
    PromptPlayer1,
    PromptPlayer2,
    PromptPtsToWin,
    PromptGravity,
    NewRound,  // "press any key to start"
    PromptAngleVelocity,
    PlayerThrowing,  // Throw in progress (banana in flight)
    ThrowResult,  // The result of the throw is known (victory_dance(), "miss", whatever)
    GameOver,
};

// Note that GameState does not hold the city?
struct GameState {
    // Terminal dimensions?
    int w = 80;
    int h = 24;
    double gravity = 9.8;
    double wind = 0.0;  // Set by make_wind()
    int to_win = 3;

    Player p1{.name="Player 1"};
    Player p2{.name="Player 2"};

    City city;

    std::optional<int> current_player;
    std::optional<double> current_angle;
    std::optional<double> current_velocity;
    std::optional<int> player_hit;  // The idx of the player that has just been hit
    std::optional<Point> banana_pos;
    std::optional<HitResult> last_hit_result;

    State state {State::Initializing};

    uint64_t version_ {0};

    State SetState(State s) {
        ++version_;
        state = s;
        {
            std::unique_lock<std::mutex> lock(GameState::shared_gs_mtx_);
            GameState::shared_ = *this;
        }
        GameState::cv_.notify_all();
        return state;
    }

    static GameState shared_;
    static std::mutex shared_gs_mtx_;
    static std::condition_variable cv_;
};

void io_thread();

int make_wind(const GameState& gs, IRandom& rand);
void place_gorillas(GameState& gs, IRandom& rand);
City make_city(const GameState& gs, IRandom& rand);

// Draws the full screen
void draw_frame(const GameState& gs, std::optional<Point> banana, std::string_view msg, IOut& out);

bool rect_hit(Point p, Point tl, int w, int h);

// Gets the initial velocity vector for a given angle/velocity SCALED FOR THE TERMINAL
vec get_initial_velocity(double angle_deg, double velocity);

// Computes banana trajectory and draws it.
// Decides if there has been a collision.
// TODO:  Separate out the drawing from the physics.  This should just return the trajectory and perhaps
// the hit result.
// Returns: 0 miss, 1 hit P1, 2 hit P2, 3 hit self
HitResult plot_shot(GameState& gs, int shooter, double angle_deg, double velocity);




