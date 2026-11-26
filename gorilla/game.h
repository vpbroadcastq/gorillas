#pragma once
#include <condition_variable>
#include <mutex>
#include <vector>
#include <string>
#include <optional>
#include <future>
#include <variant>
#include <queue>
#include "utils.h"

struct Point {
    int x {};
    int y {};
};

struct Vec {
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
        return y >= building_top[x] && y <= ground_y; // Why does this look inverted?
    }
};

struct Player {
    std::string name;
    Point pos; // top-left of the gorilla sprite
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
    PromptNamesGravPts,
    NewRound,  // "press any key to start"
    PromptAngleVelocity,
    PlayerThrowing,  // Throw in progress (banana in flight)
    ThrowResult,  // The result of the throw is known (victory_dance(), "miss", whatever)
    GameOver,
};

struct NamesGravPts {
    std::string player1_name;
    std::string player2_name;
    std::optional<double> gravity;
    std::optional<int> pts_to_win;
};
struct AngleVel {
    std::optional<double> angle;
    std::optional<double> velocity;
};

// "Request"??
template<typename T>
struct Rq {
    std::shared_ptr<std::promise<T>> p;
};

using AnyKeyRq = Rq<char>;
using NamesGravPtsRq = Rq<NamesGravPts>;
using AngleVelRq = Rq<AngleVel>;

using DataRq = std::variant<AnyKeyRq,NamesGravPtsRq,AngleVelRq>;

class UserInputRequest {
    std::queue<DataRq> q_;
    std::mutex mtx_;
    std::condition_variable cv_;

public:
    // Request data.  Adds your request to the queue and then waits for the data to be returned
    // by whatever thread is going to populate it
    // ex:  NamesGravPts ngp = RequestAndWait<NamesGravPts>()
    template<typename T>
    T RequestAndWait() {
        Rq<T> rq {std::make_shared<std::promise<T>>()};
        std::future<T> f = rq.p->get_future();
        {
            std::unique_lock<std::mutex> lk(mtx_);
            q_.emplace(std::move(rq));
        }
        cv_.notify_all();
        return f.get();
    }

    // Wait for data to be requested.  Returns when there is a data request in the queue.  If the
    // queue is empty (ie, nobody is requesting data), waits.
    // The ui will typically do whatever it needs to do for the given game state and the and then
    // wait for the game to issue a request. 
    DataRq WaitForRequest() {
        std::unique_lock<std::mutex> lk(mtx_);
        cv_.wait(lk, [this]{ return !q_.empty(); });
        DataRq rq = std::move(q_.front());
        q_.pop();
        return rq;
    }
};


// TODO:  There should only be one GameState.  I am not sure it needs to be a singleton or that the
// synchronization members need to be static
struct GameState {
    // Terminal dimensions?
    int w {80};
    int h {24};
    double gravity {9.8};
    double wind {0.0};  // Set by make_wind()
    int to_win {3};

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

    // TODO:  If i'm expected to call SetState every time i update data in this struct, maybe the data
    // should be protected by setters and the setters should do this.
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


// The thread proc for the thread that watches the GameState.  Responsible for triggering all ui.
// Should really be in the exe project?  This "is" the game from the persoective of the user and is
// what has to be changed to get different frontends
void io_thread(UserInputRequest* user_input_request);

int make_wind(const GameState& gs, IRandom& rand);
void place_gorillas(GameState& gs, IRandom& rand);
City make_city(const GameState& gs, IRandom& rand);

// Draws the full screen
void draw_frame(const GameState& gs, std::optional<Point> banana, std::string_view msg, IOut& out);

// True if the point p is inside the rectangle defined by Point tl, int w, int h.  The parameter tl
// gives the coordinates of the top left of the rectangle
bool rect_hit(Point p, Point tl, int w, int h);

// Gets the initial velocity vector for a given angle/velocity SCALED FOR THE TERMINAL
Vec get_initial_velocity(double angle_deg, double velocity);


// Computes banana trajectory
// Decides if there has been a collision.
// Advances the game state
HitResult plot_shot(GameState& gs, int shooter, double angle_deg, double velocity);



