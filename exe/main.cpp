// gorillas.cpp
// QBasic GORILLAS (1990) — Linux terminal (ANSI) adaptation.
// - No graphics libraries; draws an ASCII skyline + gorillas + banana.
// - Uses termios on Unix for “press any key” and animation.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -pedantic gorillas.cpp -o gorillas
// Run:   ./gorillas

#include <gorilla/terminal.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
  #include <sys/ioctl.h>
  #include <termios.h>
  #include <unistd.h>
#endif

namespace term {

static void write(std::string_view s) {
  std::cout << s;
  std::cout.flush();
}

static void clear_screen() { write("\x1b[2J\x1b[H"); }
static void hide_cursor()  { write("\x1b[?25l"); }
static void show_cursor()  { write("\x1b[?25h"); }

struct RawMode {
#if defined(__unix__) || defined(__APPLE__)
  termios old{};
  bool active = false;

  RawMode() {
    if (!isatty(STDIN_FILENO)) return;
    termios t{};
    if (tcgetattr(STDIN_FILENO, &t) != 0) return;
    old = t;
    t.c_lflag &= static_cast<unsigned>(~(ICANON | ECHO));
    t.c_cc[VMIN]  = 0;
    t.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &t) == 0) active = true;
  }

  ~RawMode() {
    if (active) tcsetattr(STDIN_FILENO, TCSANOW, &old);
  }
#else
  RawMode() {}
  ~RawMode() {}
#endif
};

static std::optional<char> try_read_char() {
#if defined(__unix__) || defined(__APPLE__)
  unsigned char c{};
  const auto n = ::read(STDIN_FILENO, &c, 1);
  if (n == 1) return static_cast<char>(c);
  return std::nullopt;
#else
  return std::nullopt;
#endif
}

static void wait_any_key() {
  RawMode rm;
  while (true) {
    if (try_read_char()) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
}

static std::pair<int,int> term_size() {
  int w = 80, h = 24;
#if defined(__unix__) || defined(__APPLE__)
  winsize ws{};
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
    if (ws.ws_col) {
      w = ws.ws_col;
    }
    if (ws.ws_row) {
      h = ws.ws_row;
    }
  }
#endif
  w = std::max(60, w);
  h = std::max(20, h);
  return {w, h};
}

} // namespace term

struct Point {
  int x=0, y=0;
};

struct City {
  int w=80, h=24;
  int ground_y=0;                // bottom (above UI row)
  std::vector<int> building_top; // size w; y of top of solid column, or ground_y+1 if empty

  bool is_solid(int x, int y) const {
    if (x < 0 || x >= w || y < 0 || y >= h) return false;
    return y >= building_top[x] && y <= ground_y;
  }
};

struct Player {
  std::string name;
  Point pos;    // top-left of a tiny gorilla sprite
  int score = 0;
};

struct GameState {
  int w=80, h=24;
  double gravity = 9.8;
  double wind = 0.0; // roughly “BASIC wind”: -? .. +?
  int to_win = 3;

  Player p1{"Player 1"}, p2{"Player 2"};
  std::mt19937 rng{std::random_device{}()};
};

static int irand(std::mt19937& rng, int lo, int hi) {
  std::uniform_int_distribution<int> dist(lo, hi);
  return dist(rng);
}

static void center_line(int row, int w, std::string_view text) {
  int col = std::max(0, (w - static_cast<int>(text.size())) / 2);
  term::write("\x1b[" + std::to_string(row) + ";" + std::to_string(col+1) + "H");
  term::write(std::string(text));
}

static void intro_screen(int w) {
  term::clear_screen();
  center_line(3,  w, "QBasic GORILLAS (terminal adaptation)");
  center_line(5,  w, "Hit your opponent with the banana by choosing angle and velocity.");
  center_line(6,  w, "Wind and gravity affect the shot; buildings block the path.");
  center_line(8,  w, "Each turn: enter Angle (degrees) and Velocity.");
  center_line(10, w, "Press any key to continue.");
  term::wait_any_key();
}

static std::string prompt_line(std::string_view prompt, std::string_view def = {}) {
  std::cout << prompt;
  if (!def.empty()) std::cout << " [" << def << "]";
  std::cout << ": " << std::flush;

  std::string s;
  std::getline(std::cin, s);
  if (s.empty()) return std::string(def);
  return s;
}

static double prompt_double_or(std::string_view prompt, double def) {
  while (true) {
    std::cout << prompt << " [" << def << "]: " << std::flush;
    std::string s;
    std::getline(std::cin, s);
    if (s.empty()) return def;

    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end && *end == '\0' && std::isfinite(v)) return v;

    std::cout << "Invalid number.\n";
  }
}

static int prompt_int_or(std::string_view prompt, int def, int lo=1, int hi=99) {
  while (true) {
    std::cout << prompt << " [" << def << "]: " << std::flush;
    std::string s;
    std::getline(std::cin, s);
    if (s.empty()) return def;

    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    if (end && *end == '\0' && v >= lo && v <= hi) return static_cast<int>(v);

    std::cout << "Invalid integer.\n";
  }
}

static City make_city(GameState& gs) {
  City city;
  city.w = gs.w;
  city.h = gs.h;
  city.ground_y = gs.h - 2;               // last row is UI
  city.building_top.assign(gs.w, city.ground_y + 1);

  // Approximate BASIC skyline: random widths/heights with a “trend”.
  const int min_w = std::max(3, gs.w / 28);
  const int max_w = std::max(min_w + 1, gs.w / 12);
  const int min_h = std::max(3, gs.h / 8);
  const int max_h = std::max(min_h + 1, gs.h / 2);

  int slope = irand(gs.rng, 1, 6);
  int newHt = (slope == 1 || slope == 3 || slope == 4 || slope == 5) ? min_h : max_h;
  int htInc = std::max(1, gs.h / 16);

  auto slope_step = [&](int xcur) {
    switch (slope) {
      case 1: newHt += htInc; break;                         // upward
      case 2: newHt -= htInc; break;                         // downward
      case 3:
      case 5: newHt += (xcur < gs.w/2 ? 2*htInc : -2*htInc); break; // V
      case 4: newHt += (xcur < gs.w/2 ? -2*htInc : 2*htInc); break; // inverted V
      case 6: newHt -= htInc; break;
      default: break;
    }
    newHt = std::clamp(newHt, min_h, max_h);
  };

  int x = 0;
  while (x < gs.w) {
    slope_step(x);
    int bw = irand(gs.rng, min_w, max_w);
    if (x + bw > gs.w) bw = gs.w - x;

    int bh = irand(gs.rng, min_h, max_h);
    bh = std::clamp((bh + newHt) / 2, min_h, max_h);

    int top = city.ground_y - bh + 1;
    for (int i = 0; i < bw; ++i) city.building_top[x+i] = top;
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

static void place_gorillas(GameState& gs, const City& city) {
  // Find building segments (where top changes) and place near edges.
  struct Seg { int x0, x1, top; };
  std::vector<Seg> segs;
  int x0 = 0;
  int top = city.building_top[0];
  for (int x=1; x<city.w; ++x) {
    if (city.building_top[x] != top) {
      if (top <= city.ground_y) segs.push_back({x0, x, top});
      x0 = x;
      top = city.building_top[x];
    }
  }
  if (top <= city.ground_y) segs.push_back({x0, city.w, top});
  if (segs.size() < 4) segs = {{0, city.w/2, city.building_top[city.w/4]},
                               {city.w/2, city.w, city.building_top[3*city.w/4]}};

  int left_idx  = std::clamp(1 + irand(gs.rng, 0, 1), 0, (int)segs.size()-1);
  int right_idx = std::clamp((int)segs.size()-2 - irand(gs.rng, 0, 1), 0, (int)segs.size()-1);

  auto place = [&](Player& p, int idx) {
    const auto& s = segs[idx];
    int cx = (s.x0 + s.x1) / 2;
    int gy = s.top - 2; // stand slightly above roof
    // gorilla sprite is 2x2-ish
    p.pos = {std::clamp(cx-1, 1, city.w-4), std::clamp(gy-1, 1, city.ground_y-3)};
  };

  place(gs.p1, left_idx);
  place(gs.p2, right_idx);
}

static void draw_frame(const GameState& gs,
                       const City& city,
                       const std::optional<Point>& banana,
                       std::string_view msg = {}) {
  std::vector<std::string> buf(gs.h, std::string(gs.w, ' '));

  // Buildings
  for (int x=0; x<city.w; ++x) {
    int t = city.building_top[x];
    for (int y=t; y<=city.ground_y; ++y) buf[y][x] = '#';
  }

  // Gorillas
  auto draw_g = [&](const Player& p) {
    int x = p.pos.x, y = p.pos.y;
    if (y>=0 && y<gs.h && x>=0 && x<gs.w) buf[y][x] = 'G';
    if (y>=0 && y<gs.h && x+1>=0 && x+1<gs.w) buf[y][x+1] = 'G';
    if (y+1>=0 && y+1<gs.h && x>=0 && x<gs.w) buf[y+1][x] = 'G';
  };
  draw_g(gs.p1);
  draw_g(gs.p2);

  // Banana
  if (banana) {
    auto [bx, by] = *banana;
    if (by>=0 && by<gs.h && bx>=0 && bx<gs.w) buf[by][bx] = 'o';
  }

  // UI row
  std::string ui;
  ui += gs.p1.name + " " + std::to_string(gs.p1.score);
  ui += "  |  ";
  ui += gs.p2.name + " " + std::to_string(gs.p2.score);
  ui += "  |  wind=" + std::to_string((int)gs.wind);
  ui += "  |  g=" + std::to_string(gs.gravity);
  if (!msg.empty()) ui += "  |  " + std::string(msg);
  if ((int)ui.size() > gs.w) ui.resize(gs.w);

  buf[gs.h-1].assign(gs.w, ' ');
  std::copy(ui.begin(), ui.end(), buf[gs.h-1].begin());

  term::clear_screen();
  for (int y=0; y<gs.h; ++y) {
    term::write(buf[y]);
    term::write("\n");
  }
}

static bool rect_hit(Point p, Point tl, int w, int h) {
  return p.x >= tl.x && p.x < tl.x + w && p.y >= tl.y && p.y < tl.y + h;
}

// Returns: 0 miss, 1 hit P1, 2 hit P2, 3 hit self (like BASIC HITSELF scoring)
static int plot_shot(GameState& gs, const City& city, int shooter, double angle_deg, double velocity) {
  if (shooter == 2) angle_deg = 180.0 - angle_deg;

  if (velocity < 2.0) return 3; // BASIC: too slow -> self hit

  const double pi = 3.14159265358979323846;
  const double a = angle_deg * pi / 180.0;

  // Terminal-scale tuning.
  const double v   = velocity * 0.35;
  const double vx0 = std::cos(a) * v;
  const double vy0 = std::sin(a) * v;

  const double wind_ax = (gs.wind / 5.0) * 0.02;
  const double g       = (gs.gravity / 9.8) * 0.06;

  const Player& sp = (shooter == 1) ? gs.p1 : gs.p2;
  double x0 = sp.pos.x + 1;
  double y0 = sp.pos.y - 1;

  const double dt = 0.12;
  double t = 0.0;

  for (int steps=0; steps<2000; ++steps) {
    t += dt;
    const double xf = x0 + vx0 * t + 0.5 * wind_ax * t * t;
    const double yf = y0 - vy0 * t + 0.5 * g * t * t;

    Point p{(int)std::lround(xf), (int)std::lround(yf)};

    if (p.x < 0 || p.x >= gs.w || p.y < 0 || p.y >= gs.h-1) {
      draw_frame(gs, city, std::nullopt, "Miss (offscreen)");
      std::this_thread::sleep_for(std::chrono::milliseconds(250));
      return 0;
    }

    if (city.is_solid(p.x, p.y)) {
      draw_frame(gs, city, p, "Hit building");
      std::this_thread::sleep_for(std::chrono::milliseconds(150));
      return 0;
    }

    if (rect_hit(p, gs.p1.pos, 2, 2)) return 1;
    if (rect_hit(p, gs.p2.pos, 2, 2)) return 2;

    draw_frame(gs, city, p, shooter == 1 ? "P1 throwing" : "P2 throwing");
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }

  return 0;
}

static void victory_dance(GameState& gs, const City& city, int winner) {
  for (int i=0; i<6; ++i) {
    draw_frame(gs, city, std::nullopt, winner == 1 ? "P1 wins the round" : "P2 wins the round");
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
  }
}

static void play_match(GameState& gs) {
  int tosser = 2; // so first toggle picks P1
  while (gs.p1.score < gs.to_win && gs.p2.score < gs.to_win) {
    City city = make_city(gs);
    place_gorillas(gs, city);

    draw_frame(gs, city, std::nullopt, "New round (press any key)");
    term::wait_any_key();

    bool hit = false;
    while (!hit) {
      tosser = (tosser == 1) ? 2 : 1;

      term::show_cursor();
      std::cout << "\n" << ((tosser == 1) ? gs.p1.name : gs.p2.name) << "'s turn.\n";
      double angle = prompt_double_or("Angle (degrees 0-180)", 45.0);
      double vel   = prompt_double_or("Velocity", 60.0);
      term::hide_cursor();

      int result = plot_shot(gs, city, tosser, angle, vel);
      if (result == 0) {
        draw_frame(gs, city, std::nullopt, "Miss");
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        continue;
      }

      // Score update (BASIC: HITSELF gives point to opponent)
      if (result == 3) {
        if (tosser == 1) gs.p2.score++; else gs.p1.score++;
        victory_dance(gs, city, 3 - tosser);
      } else if (result == 1) {
        gs.p1.score++;
        victory_dance(gs, city, 1);
      } else if (result == 2) {
        gs.p2.score++;
        victory_dance(gs, city, 2);
      }

      hit = true;
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
  }
}

int main() {
  auto [tw, th] = term::term_size();

  GameState gs;
  gs.w = std::min(120, tw);
  gs.h = std::min(40, th);

  term::hide_cursor();
  intro_screen(gs.w);

  term::show_cursor();
  gs.p1.name = prompt_line("Name of Player 1", "Player 1");
  if (gs.p1.name.size() > 10) gs.p1.name.resize(10);
  gs.p2.name = prompt_line("Name of Player 2", "Player 2");
  if (gs.p2.name.size() > 10) gs.p2.name.resize(10);

  gs.to_win  = prompt_int_or("Play to how many total points", 3, 1, 99);
  gs.gravity = prompt_double_or("Gravity in meters/sec^2 (Earth=9.8)", 9.8);

  gs.p1.score = 0;
  gs.p2.score = 0;

  term::hide_cursor();
  play_match(gs);

  term::show_cursor();
  term::clear_screen();
  std::cout << "GAME OVER!\n\n";
  std::cout << gs.p1.name << ": " << gs.p1.score << "\n";
  std::cout << gs.p2.name << ": " << gs.p2.score << "\n\n";
  std::cout << "Press Enter to exit.\n";
  std::string dummy;
  std::getline(std::cin, dummy);

  term::show_cursor();
  return 0;
}
