#pragma once
// TODO:  Enforce the "privateness" of this
// Nothing in here should be exposed to an frontend

#include "game.h"

int make_wind(const GameState& gs, IRandom& rand);
void place_gorillas(GameState& gs, IRandom& rand);
City make_city(const GameState& gs, IRandom& rand);


// True if the point p is inside the rectangle defined by Point tl, int w, int h.  The parameter tl
// gives the coordinates of the top left of the rectangle
bool rect_hit(Point p, Point tl, int w, int h);

// Gets the initial velocity vector for a given angle/velocity SCALED FOR THE TERMINAL
Vec get_initial_velocity(double angle_deg, double velocity);


// Computes banana trajectory
// Decides if there has been a collision.
// Advances the game state
HitResult plot_shot(GameState& gs, int shooter, double angle_deg, double velocity);

