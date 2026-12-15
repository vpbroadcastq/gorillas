#include "private.h"

#include <random>

namespace grla {

Random::Random() {
    std::random_device rd;
    rng_ = std::mt19937(rd());
}


int Random::irand(int lo, int hi) {
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(rng_);
}


} // namespace grla

