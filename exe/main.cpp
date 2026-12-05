// QBasic GORILLAS (1990) — Linux terminal (ANSI) adaptation.
// - No graphics libraries; draws an ASCII skyline + gorillas + banana.
// - Uses termios on Unix for “press any key” and animation.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -pedantic gorillas.cpp -o gorillas
// Run:   ./gorillas

#include <gorilla/terminal.h>
#include <gorilla/game.h>
#include <gorilla/utils.h>
#include <gorilla/terminal.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <optional>
#include <span>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>
#include <format>


// The number of rows dedicated to "ui" below the city
constexpr int height_ui {5};

// Gets the starting offset needed to center a line of text nc characters long on a line of width w
int offset_to_hcenter(int w, int nc) {
    int col = std::max(0, (w - nc) / 2);
    return col;
}

// Gets the starting offset needed to center a set of nl lines on a screen og height h
int offset_to_vcenter(int h, int nl) {
    int row = std::max(0, (h - nl) / 2);
    return row;
}

// This handles the job of adding the \n at the end of each row, rather than leaving that to the user.
// w and h must be set at construction, since changing either of them would reuqire resizing the
// vector and (potentially) destroying any data in there.  And anyway, why would anyone want to resize it?
// Like svg, (0,0) is the upper left and the y-axis is inverted so rows towards the bottom of the screen
// have higher indices.
// Maintains the invariant that each row ends in a \n, so never exposes those memory locations as writable
class render_target {
public:
    render_target()=delete;
    render_target(int w, int h) : m_w(w), m_h(h) {
        m_data.resize((w+1)*h);
        set_row_endings();
    }

    void clear() {
        std::memset(m_data.data(), ' ', m_data.size());
        set_row_endings();
    }

    std::optional<char> get_pixel(Point p) const {
        if (p.x < 0 || p.x >= m_w || p.y < 0 || p.y >= m_h) {
            return std::nullopt;
        }
        return get_pixel(p.y, p.x);
    }

    bool set_pixel(Point p, char val) {
        if (p.x < 0 || p.x >= m_w || p.y < 0 || p.y >= m_h)  {
            return false;
        }
        set_pixel(p.y, p.x, val);
        return true;
    }

    // Note that the "real" width of the internal grid is m_w+1, so the span that get_row() returns does
    // not expose the \n at the end of the line
    std::span<const char> get_row(int r) const {
        if (r < 0 || r >= m_w) {
            return {};
        }
        return std::span(m_data.data()+r*(m_w+1), m_w);
    }

    std::span<char> get_row(int r) {
        if (r < 0 || r >= m_w) {
            return {};
        }
        return std::span(m_data.data()+r*(m_w+1), m_w);
    }

    // Note that there is no non-const full getter
    std::span<const char> get_all() const {
        // The last \n is skipped to prevent the terminal from drawing a newline below the ui
        // and causing a scroll
        return std::span(m_data.data(), m_data.size()-1);
    }

    int get_width() const {
        return m_w;
    }

    int get_height() const {
        return m_h;
    }

    // Debugging helper
    void set_bounding_markers() {
        m_data[0] = '+';
        m_data[m_w-1] = '+';
        m_data[(m_h-1)*(m_w+1)] = '+';
        m_data[m_h*(m_w+1)-2] = '+';
    }

private:
    char get_pixel(int r, int c) const {
        return m_data[r*(m_w+1) + c];
    }

    void set_pixel(int r, int c, char val) {
        m_data[r*(m_w+1) +c] = val;
    }

    void set_row_endings() {
        for (int r=m_w; r<std::ssize(m_data); r+=(m_w+1)) {
            m_data[r] = '\n';
        }
    }

    // m_w does not include the space for the \n.  The "real" width is m_w+1.  m_w is the width
    // that we expose to the user (and that the user specified at construction)
    int m_w {0};
    int m_h {0};
    std::vector<char> m_data;
};

// TODO:  Bounds checking
// TODO:  Could return the coordinates where the text was written to
void write_centered_text(render_target& rt, int line, std::string_view text) {
    int width = rt.get_width();
    std::span<char> dest_row = rt.get_row(line);
    int horiz_offset = offset_to_hcenter(width, std::ssize(text));
    std::ranges::copy(text, dest_row.begin()+horiz_offset);
}

void write_text(render_target& rt, int vpos, int hpos, std::string_view text) {
    int width = rt.get_width();
    std::span<char> dest_row = rt.get_row(vpos);
    std::ranges::copy(text, dest_row.begin()+hpos);
}

void render_intro_screen(render_target& rt) {
    constexpr int num_lines = 5;
    int vert_offset = offset_to_vcenter(rt.get_height(), num_lines);
    rt.clear();
    
    write_centered_text(rt, vert_offset, "QBasic GORILLAS (C++ adaptation)");
    ++vert_offset;
    
    write_centered_text(rt, vert_offset, "Hit your opponent with the banana by choosing angle and velocity.");
    ++vert_offset;

    write_centered_text(rt, vert_offset, "Wind and gravity affect the shot; buildings block the path.");
    ++vert_offset;

    write_centered_text(rt, vert_offset, "Each turn: Enter angle (degrees) and velocity (m/s).");
    ++vert_offset;

    write_centered_text(rt, vert_offset, "Press any key to continue.");
}

void render_game_over_screen(render_target& rt, const GameState& gs) {
    constexpr int num_lines = 6;
    int vert_offset = offset_to_vcenter(rt.get_height(), num_lines);
    rt.clear();

    write_centered_text(rt, vert_offset, "GAME OVER!");
    vert_offset += 2;

    std::string s;
    std::format_to(std::back_inserter(s), "{}: {}", gs.p1name, gs.p1_score);
    write_centered_text(rt, vert_offset, s);
    ++vert_offset;
    s.clear();

    std::format_to(std::back_inserter(s), "{}: {}", gs.p2name, gs.p2_score);
    write_centered_text(rt, vert_offset, s);
    vert_offset += 2;
    
    write_centered_text(rt, vert_offset, "Press Enter to exit.");
}

// pair.first => vertical offset of first line
// pair.second => horizontal position of ':'
std::pair<int,int> render_name_grav_pts_intro_screen(render_target& rt) {
    constexpr int num_lines = 4;
    int vert_offset = offset_to_vcenter(rt.get_height(), num_lines);
    // Line up the : of each line in the middle of the screen
    int right_edge_of_prompt = rt.get_width()/2; // ':' goes here
    std::pair<int,int> result {vert_offset,right_edge_of_prompt};

    rt.clear();

    // The start position of each line is right_edge_of_prompt-std::ssize(text)
    std::string_view prompt_player1 = "Name of Player 1 [Player 1]:";
    write_text(rt, vert_offset, right_edge_of_prompt-std::ssize(prompt_player1), prompt_player1);
    ++vert_offset;

    std::string_view prompt_player2 = "Name of Player 2 [Player 2]:";
    write_text(rt, vert_offset, right_edge_of_prompt-std::ssize(prompt_player2), prompt_player2);
    ++vert_offset;

    std::string_view prompt_pts = "Points to win [3]:";
    write_text(rt, vert_offset, right_edge_of_prompt-std::ssize(prompt_pts), prompt_pts);
    ++vert_offset;

    std::string_view prompt_grav = "Gravity in meters/sec^2 (Earth=9.8) [9.8]:";
    write_text(rt, vert_offset, right_edge_of_prompt-std::ssize(prompt_grav), prompt_grav);
    ++vert_offset;

    return result;
}


// Draws the full screen (city and full "status bar" below it, including the input fields)
// TODO:  Lots of hardcoded numbers here...
void draw_frame2(render_target& rt, const GameState& gs, std::string_view msg) {
    // City
    // Score/status line
    // Blank
    // [Player]'s turn
    // Prompt for angle input
    // Prompt for velocity input

    // TODO:  The frontend really has to have a say in make_city because only it knows the right dimensions
    // for it.  The frontend *does* populate gs.w/.h.  The core game logic should probably only use those members
    // for the actual dimensions of the city and nothing else.  Maybe this is how it works.  Check.  

    rt.clear();
    rt.set_bounding_markers();

    // Buildings
    for (int x = 0; x < gs.city.w; ++x) {
        int t = gs.city.building_top[x];
        for (int y = t; y <= gs.city.ground_y; ++y) {
            rt.set_pixel(Point{.x=x, .y=y},'#');
        }
    }

    // Gorillas
    auto draw_gorilla = [&gs, &rt](const Point& p) {
        int x = p.x;
        int y = p.y;
        if (y >= 0 && y < gs.city.h && x >= 0 && x < gs.city.w) {
            rt.set_pixel(p,'G');
        }
        if (y >= 0 && y < gs.city.h && x + 1 >= 0 && x + 1 < gs.city.w) {
            rt.set_pixel(Point{.x=x+1, .y=y}, 'G');
        }
        if (y + 1 >= 0 && y + 1 < gs.city.h && x >= 0 && x < gs.city.w) {
            rt.set_pixel(Point{.x=x, .y=y+1}, 'G');
        }
    };
    draw_gorilla(gs.p1_pos);
    draw_gorilla(gs.p2_pos);

    // Banana
    /*if (banana) {
        auto [bx, by] = *banana;
        if (by >= 0 && by < gs.city.h && bx >= 0 && bx < gs.city.w) {
            rt.set_pixel(by,bx,'o');
        }
    }*/

    // UI row directly below the city ("status bar")
    // TODO:  std::format?
    std::span<char>::iterator it = std::format_to(rt.get_row(gs.city.h-1).begin(), "{} {} | {} {} | wind={} | grav={} | {}",
        gs.p1name, gs.p1_score, gs.p2name, gs.p2_score, gs.wind, gs.gravity, msg);

    std::format_to(rt.get_row(gs.city.h+1).begin(), "{}'s turn.", (gs.current_player == 1) ? gs.p1name : gs.p2name);
    std::format_to(rt.get_row(gs.city.h+2).begin(), "Angle (degrees 0-180) [45.0]:  ");
    std::format_to(rt.get_row(gs.city.h+3).begin(), "Velocity [6.0]:  ");
}


// TODO:  This is writing to the terminal so needs to be done on the ui thread
/*static void victory_dance(GameState& gs, int winner) {
    Out out{std::ostreambuf_iterator<char>(std::cout)};
    for (int i = 0; i < 6; ++i) {
        term::clear_screen(out);
        draw_frame2(gs, std::nullopt, winner == 1 ? "P1 wins the round" : "P2 wins the round", out);
        std::cout.flush();
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
    }
}*/


// The thread proc for the thread that watches the GameState and writes our the corresponding ui.
// This is basically the core of this particular frontend implementation.  Other frontends have to
// do something similar to this.
// TODO:  We're using an IOut but we have to std::flush in recognition of the fact that it's actually
// std::out...

void io_thread(UserInputRequest* user_input_request, GameStatePublisher* gsp) {
    // gs is intentionally initialized to nullptr to avoid a deadlock if the main thread updates gs
    // before io_thread begins to run.  Were that to happen, and were gs initialized with gsp->Get(),
    // the io thread would wait forever for the "first update."
    std::shared_ptr<const GameState> gs {nullptr};
    auto has_new_version = [&gsp, &gs]()->bool {
        return gsp->Get() != gs;
    };

    std::optional<render_target> rt; //(gs->city.w, gs->city.h+height_ui);
    while (true) {
        // Sleep until the gamestate changes.  Create a local copy and then work with the copy
        std::unique_lock<std::mutex> lk(gsp->mtx_);
        gsp->cv_.wait(lk, has_new_version);
        gs = gsp->Get();
        lk.unlock();
        if (!gs) {
            std::abort();
        }

        if (gs->state == State::Welcome) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::hide_cursor(out);
            rt = render_target(gs->city.w, gs->city.h+height_ui);
            //write_intro_screen(gs.w, out);
            
            render_intro_screen(*rt);
            rt->set_bounding_markers();
            std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
            std::cout.flush();
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AnyKeyRq>(rq)) {
                std::abort();
            }
            term::wait_any_key();
            std::get<AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter
            term::show_cursor(out);
            std::cout.flush();            
        } else if (gs->state == State::PromptNamesGravPts) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<NamesGravPtsRq>(rq)) {
                std::abort();
            }
            std::pair<int,int> pos = render_name_grav_pts_intro_screen(*rt);
            rt->set_bounding_markers();
            std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
            std::cout.flush();

            term::show_cursor(out, pos.first+1, pos.second+2);  // TODO:  Why is it first+1?  Should just be first
            std::cout.flush();
            std::string p1_name = term::get_or(std::cin, "Player 1");

            term::show_cursor(out, pos.first+2, pos.second+2);
            std::cout.flush();
            std::string p2_name = term::get_or(std::cin, "Player 2");

            std::optional<int> pts;
            while (!pts) {
                term::show_cursor(out, pos.first+3, pos.second+2);
                std::cout.flush();
                pts = term::try_get_or(std::cin, 3);
            }

            std::optional<double> gravity;
            while (!gravity) {
                term::show_cursor(out, pos.first+4, pos.second+2);
                std::cout.flush();
                gravity = term::try_get_or(std::cin, 9.8);
            }

            NamesGravPts ngp{
                .player1_name = std::move(p1_name),
                .player2_name = std::move(p2_name),
                .gravity = *gravity,
                .pts_to_win = *pts
            };
            std::get<NamesGravPtsRq>(rq).p->set_value(std::move(ngp));
        } else if (gs->state == State::NewRound) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AnyKeyRq>(rq)) {
                std::abort();
            }
            rt->set_bounding_markers();
            draw_frame2(*rt, *gs, "New round (press any key)");
            std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
            term::hide_cursor(out);
            std::cout.flush();
            
            term::wait_any_key();
            std::get<AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter
        } else if (gs->state == State::PromptAngleVelocity) {
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AngleVelRq>(rq)) {
                std::abort();
            }

            Out out{std::ostreambuf_iterator<char>(std::cout)};
            rt->set_bounding_markers();
            draw_frame2(*rt, *gs, {});
            std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
            term::hide_cursor(out);
            std::cout.flush();
            // Angle input
            // TODO:  Note that in `draw_frame`, even though the angle prompt is on buf[gs.h+n] but
            // that does not mean that line n is where the prompt is.  I need some sort of mapping function
            // to turn arena coordinates and ui coordinates (ie, the below-arena area) into absolute
            // screen coordinates.
            // TODO:  The 3 is trial and error.  Need to make this way more robust.
            term::show_cursor(out, gs->city.h+3, 31);
            std::cout.flush();
            std::optional<double> angle {};
            while (!angle) {
                std::cout.flush();
                angle = term::try_get_or(std::cin, 45.0);
            }
            term::show_cursor(out, gs->city.h+4, 18);
            std::cout.flush();
            std::optional<double> velocity {};
            while (!velocity) {
                std::cout.flush();
                velocity = term::try_get_or(std::cin, 6.0);
            }

            AngleVel av{
                .angle = *angle,
                .velocity = *velocity
            };
            term::hide_cursor(out);
            std::get<AngleVelRq>(rq).p->set_value(av);
        /*} else if (gs->state == State::PlayerThrowing) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            draw_frame2(rt, *gs, gs->current_player == 1 ? "P1 throwing" : "P2 throwing");
            std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
            term::hide_cursor(out);
            std::cout.flush();*/
        } else if (gs->state == State::ThrowResult) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::hide_cursor(out);
            draw_frame2(*rt, *gs, gs->current_player == 1 ? "P1 throwing" : "P2 throwing");
            std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
            std::cout.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds{500});
            
            // Animate the throw
            const double dt = 0.12;
            BananaTrajectory traj = gs->last_throw_result->traj;
            traj.Reset();
            std::optional<Point> banana_pos_previous {};
            bool exit = false;
            for (int steps = 0; steps < 2000; ++steps) {
                Point banana_pos = traj.Step(dt);
                if (banana_pos_previous) {
                    rt->set_pixel(*banana_pos_previous, ' ');
                }
                rt->set_pixel(banana_pos, 'o');

                if (banana_pos.x < 0 || banana_pos.x >= gs->city.w || banana_pos.y < 0 || banana_pos.y >= gs->city.h - 1) {
                    //return HitResult::Offscreen;
                    exit = true;
                }

                if (gs->city.is_solid(banana_pos.x, banana_pos.y)) {
                    //return HitResult::HitBuilding;
                    exit = true;
                }

                if (rect_hit(banana_pos, gs->p1_pos, 2, 2)) {
                    //return HitResult::HitPlayer1;
                    exit = true;
                }
                if (rect_hit(banana_pos, gs->p2_pos, 2, 2)) {
                    //return HitResult::HitPlayer2;
                    exit = true;
                }
                banana_pos_previous = banana_pos;

                std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
                std::cout.flush();
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                if (exit) {
                    break;
                }
            }

            // TODO:  gs->last_throw_result is an optional that could be empty
            if (gs->last_throw_result->outcome == ThrowResult::Outcome::HitPlayer1) {
                draw_frame2(*rt, *gs, "P1 hit!");
            }else if (gs->last_throw_result->outcome == ThrowResult::Outcome::HitPlayer2) {
                draw_frame2(*rt, *gs, "P2 hit!");
            } else if (gs->last_throw_result->outcome == ThrowResult::Outcome::Offscreen) {
                draw_frame2(*rt, *gs, "Miss (offscreen)");
            } else if (gs->last_throw_result->outcome == ThrowResult::Outcome::HitBuilding) {
                draw_frame2(*rt, *gs, "Hit building");
            } else {
                draw_frame2(*rt, *gs, "????????");
            }

            std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
            //term::hide_cursor(out);
            std::cout.flush();
            // Pause while the result odf the throw is displayed on the status bar
            std::this_thread::sleep_for(std::chrono::seconds {2});
            std::cout.flush();
        } else if (gs->state == State::GameOver) {
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            render_game_over_screen(*rt, *gs);
            std::ranges::copy(rt->get_all(), std::ostream_iterator<char>(std::cout));
            term::hide_cursor(out);
            std::cout.flush();
            DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<AnyKeyRq>(rq)) {
                std::abort();
            }
            term::wait_any_key();
            std::get<AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter
            term::show_cursor(out);
            break;  // io thread exits
        }
    } // while (true)
}


// TODO:  Probably the client should not modify the same state
int main(int argc, char* argv[]) {
    UserInputRequest user_input_request;
    Random rand;
    
    GameStatePublisher gsp;
    std::thread t(io_thread, &user_input_request, &gsp);
    t.detach();

    
    GameState gs;
    {
        // TODO:  Ideally the exe code would never modify GameState direcly.  Game thread should request this data
        auto [tw, th] = term::term_size();
        gs.city.w = tw;
        gs.city.h = th - height_ui;
    }
    gs.state = State::Welcome;
    gsp.Update(std::make_shared<GameState>(gs));
    {
        [[maybe_unused]] char c = user_input_request.RequestAndWait<char>();
    }

    play_match(gsp, rand, user_input_request);

    

    return 0;
}



