#pragma once
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <vector>
#include <string>
#include <optional>
#include <future>
#include <variant>
#include <queue>
#include "utils.h"

// TODO:  This is the header that frontend's are going to #include; i should call it gorilla.h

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
    // Do these have to be constrained to be < the terminal dimensions?  TODO: Yes?  Obviously?
    int w = 80;
    int h = 24;
    int ground_y = 0;              // bottom (above UI row);  TODO:  Does not really belong here
    // TODO:  Isn't this just == h???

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

/*struct Player {
    std::string name;
    Point pos; // top-left of the gorilla sprite
    int score = 0;
};*/


class BananaTrajectory {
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
    BananaTrajectory(Point p, double vx, double vy, double wind_v, double g) :
        x0_{static_cast<double>(p.x)},
        y0_{static_cast<double>(p.y)},
        vx0_{vx},
        vy0_{vy},
        wind_{wind_v},
        g_{g}
        {}

    // TODO:  Really the user shouldn't be able to specify dt.  User should just ask for a time.
    // dt should be some static constant or something.
    Point Step(double dt) {
        t_ += dt;
        x_ = x0_ + vx0_*t_ + 0.5*wind_*t_*t_;
        y_ = y0_ - vy0_*t_ + 0.5*g_*t_*t_;

        return Get();
    }

    Point Get() const {
        int x = static_cast<int>(std::lround(x_));
        int y = static_cast<int>(std::lround(y_));
        return Point{.x=x, .y=y};
    }

    void Reset() {
        x_ = 0.0;
        y_ = 0.0;
        t_ = 0.0;
    }
};

struct ThrowResult {
    enum class Outcome {
        Offscreen,
        HitBuilding,
        HitPlayer1,
        HitPlayer2,
    };

    BananaTrajectory traj;
    Outcome outcome;
    Point impact;  // Could also be the point at which the banana exits the arena (ie, goes offscreen)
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

struct ArenaParams {
    int w;
    int h;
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
using ArenaParamsRq = Rq<ArenaParams>;

using DataRq = std::variant<ArenaParamsRq,AnyKeyRq,NamesGravPtsRq,AngleVelRq>;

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

// Overall game config.  Set at startup and not changed subsequently.
/*struct GameConfig {
    std::string p1name {"Player 1"};
    std::string p2name {"Player 2"};
    double gravity {9.8};
    int pts_to_win {3};
};

// Changes each turn (the city changes each turn if buildings can be damaged)
struct TurnState {
    std::optional<int> current_player;
    std::optional<double> current_angle;
    std::optional<double> current_velocity;
    int p1_score {0};
    int p2_score {0};
    std::optional<int> player_hit;  // The idx of the player that has just been hit; DOES THIS BELONG HERE???
    std::optional<HitResult> last_hit_result;
};

struct IntraTurnState {
    std::optional<Point> banana_pos;
};

// Changes each round
struct RoundState {
    City city_ {};
    int wind_;
    Point p1_pos_ {};
    Point p2_pos_ {};
};*/

// TODO:  Move this back to private.h
// True if the point p is inside the rectangle defined by Point tl, int w, int h.  The parameter tl
// gives the coordinates of the top left of the rectangle
bool rect_hit(Point p, Point tl, int w, int h);

//
// Only the game thread modifies GameState; the ui/exe is simply an observer.
//
class GameState {
public:
    // Determined at the beginning and constant for the lifetime of the game
    std::string p1name {"Player 1"};
    std::string p2name {"Player 2"};
    double gravity {9.8};
    int pts_to_win {3};

    // Set at the start of each round, but constant within the round
    City city {};
    int wind;
    Point p1_pos {};
    Point p2_pos {};

    // Set at the start of each turn, but constant within the turn
    std::optional<int> current_player;
    std::optional<double> current_angle;
    std::optional<double> current_velocity;
    int p1_score {0};
    int p2_score {0};
    std::optional<ThrowResult> last_throw_result;

    State state {State::Initializing};

    // TODO:  If i'm expected to call SetState every time i update data in this struct, maybe the data
    // should be protected by setters and the setters should do this.
    /*State SetState(State s) {
        {
            std::scoped_lock lk(mtx_);
            ++version_;
            state_ = s;
        }
        GameState::cv_.notify_all();
        return state_;
    }*/
};


// TODO:  Could this hold the State enum variable and the cv directly?
//        Since Update() needs to be called every time the state_ is updated that would make a lot of sense...
class GameStatePublisher {
    std::atomic<std::shared_ptr<GameState>> state_;

    public:  //TODO:  These should not be public...
    // int64_t version_ {0}; // TODO:  Is this actually needed?
    // TODO:  Any way to have these not static?
    std::mutex mtx_;
    std::condition_variable cv_;

    public:
    // TODO:  Protect this somehow so only the game thread can call it
    // TODO:  This needs to be called any time gs.state_ is updated
    // TODO:  One issue here is that the game thread could hold on to the shared_ptr  it passes in, then modify
    //        the same object that the ui thread is observing.  Pass GameState by value and create the shared_ptr
    //        internally?
    void Update(std::shared_ptr<GameState> next) {
        state_ = next;
        cv_.notify_all();
    }
    
    // It is very important that the game thread COPY this and work with a local object.  Otherwise it will
    // modify the object that the ui thread is observing.  One option is to return GameState by value but that
    // forces the ui thread to also create its own local copy... maybe that isn't so bad?
    std::shared_ptr<const GameState> Get() {
        return state_.load();
    }
};



//
// The main game loop
//
// Ideally, should be solely responsible for advancing the GameState.  The frontend should simply
// read GameState and respond to UserInputRequests.
void play_match(GameStatePublisher& gsp, IRandom& rand, UserInputRequest& user_input_request);




