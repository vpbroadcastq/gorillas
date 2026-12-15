#pragma once
// TODO:  Enforce the "privateness" of this
// Nothing in here should be exposed to an frontend

#include "game.h"
#include <utility>
#include <random>

namespace grla {

class IRandom {
public:
    virtual ~IRandom() = default;
    // Generate a random int on [lo, hi]
    virtual int irand(int lo, int hi) = 0;
};


class Random : public IRandom {
    std::mt19937 rng_;
public:
    Random();
    virtual int irand(int lo, int hi) override;
};



int MakeWind(IRandom& rand);

std::pair<Point, Point> PlaceGorillas(const GameState& gs, IRandom& rand);

City MakeCity(int w, int h, IRandom& rand);

Vec GetInitialScaledVelocity(double angle_deg, double velocity) ;

// Computes banana trajectory
// Decides if there has been a collision.
ThrowResult ThrowBanana(const GameState& gs);


} // namespace grla

