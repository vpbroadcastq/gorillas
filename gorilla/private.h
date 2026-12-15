#pragma once
// TODO:  Enforce the "privateness" of this
// Nothing in here should be exposed to an frontend

#include "game.h"
#include <utility>
#include <random>
#include <type_traits>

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

template<typename In, typename Out>
concept RoundableSrcDestPair = std::is_integral_v<Out> && std::is_floating_point_v<In>;

template<typename Out, typename In>
requires RoundableSrcDestPair<In,Out>
Out RoundCast(In val) {
    return static_cast<Out>(std::round(val));
}


int MakeWind(IRandom& rand);

std::pair<Point, Point> PlaceGorillas(const GameState& gs, IRandom& rand);

City MakeCity(int w, int h, IRandom& rand);

Vec GetInitialScaledVelocity(double angle_deg, double velocity);

// Computes banana trajectory
// Decides if there has been a collision.
ThrowResult ThrowBanana(const GameState& gs);


} // namespace grla

