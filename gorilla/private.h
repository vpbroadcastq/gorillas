#pragma once
// TODO:  Enforce the "privateness" of this
// Nothing in here should be exposed to an frontend

#include "game.h"
#include <utility>

int make_wind(IRandom& rand);
std::pair<Point, Point> place_gorillas(const GameState& gs, IRandom& rand);
City make_city(int w, int h, IRandom& rand);


// Gets the initial velocity vector for a given angle/velocity SCALED FOR THE TERMINAL
Vec get_initial_velocity(double angle_deg, double velocity);


// Computes banana trajectory
// Decides if there has been a collision.
ThrowResult throw_banana(const GameState& gs);

