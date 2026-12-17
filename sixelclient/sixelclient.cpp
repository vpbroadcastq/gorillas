#include <sixel.h>
#include <print>
#include <cstdio>
#include <algorithm>
#include <gorilla/game.h>
#include <array>
#include <vector>
#include <cstdint>
#include <random>
#include <sys/ioctl.h>
#include <iostream>
#include <unistd.h>
#include "gfx.h"
#include "text_target.h"
#include "sixel_resource.h"

constexpr std::array<uint8_t, static_cast<std::size_t>(gfx::PaletteIndex::Count)> indices {
    0,   // Black
    15,  // White
    18,  // Sky
    240, // BuildingGray
    95,  // BuildingBrown
    67,  // BuildingBlue
    238, // BuildingEdge
    221, // WindowLit
    235, // WindowDark
    130, // GorillaFur
    226, // BananaYellow
    178, // BananaShade
    229, // BananaHighlight
    196, // ExplosionRed
    208, // ExplosionOrange
    227  // ExplosionYellow
};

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

// TODO:  Bounds checking
// TODO:  Could return the coordinates where the text was written to
void write_centered_text(text_target& t, int line, std::string_view text) {
    int width = t.GetWidth();
    int horiz_offset = offset_to_hcenter(width, std::ssize(text));
    t.Add({line,horiz_offset}, text);
}


void render_intro_screen(text_target& t) {
    constexpr int num_lines = 5;
    int vert_offset = offset_to_vcenter(t.GetHeight(), num_lines);
    t.Clear();
    
    write_centered_text(t, vert_offset, "QBasic GORILLAS (C++ adaptation)");
    ++vert_offset;
    
    write_centered_text(t, vert_offset, "Hit your opponent with the banana by choosing angle and velocity.");
    ++vert_offset;

    write_centered_text(t, vert_offset, "Wind and gravity affect the shot; buildings block the path.");
    ++vert_offset;

    write_centered_text(t, vert_offset, "Each turn: Enter angle (degrees) and velocity (m/s).");
    ++vert_offset;

    write_centered_text(t, vert_offset, "Press any key to continue.");
}




void io_thread(grla::UserInputRequest* user_input_request, grla::GameStatePublisher* gsp) {
    // Set up the render target
    winsize ws{};
    int result = ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws);
    std::println("Columns:      {}", ws.ws_col);
    std::println("Rows:         {}", ws.ws_row);
    std::println("Pixel width:  {}", ws.ws_xpixel);
    std::println("Pixel height: {}", ws.ws_ypixel);
    sixel_resource sxl(SIXEL_BUILTIN_XTERM256, indices, ws.ws_xpixel, ws.ws_ypixel);

    gfx::Canvas c(ws.ws_xpixel, ws.ws_ypixel);
    text_target t(ws.ws_col,ws.ws_row);

    while (true) {
        // Get() blocks until there is new GameState to get.
        grla::GameState gs = gsp->Get();

        if (gs.state == grla::State::Welcome) {
            grla::DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<grla::ArenaParamsRq>(rq)) {
                std::abort();
            }
            std::get<grla::ArenaParamsRq>(rq).p->set_value(grla::ArenaParams{.w=ws.ws_xpixel, .h=ws.ws_ypixel});
            
            {
                std::random_device rd {};
                std::mt19937 re(rd());
                std::uniform_int_distribution<unsigned int> rdist(0, indices.size()-1);
                for (size_t i=0; i<c.NumPixels(); ++i) {
                    c.SetPixel(i, static_cast<uint8_t>(rdist(re)));
                }
            }
            render_intro_screen(t);
            sxl.encode(c.GetAll());
            std::print("{}",t.Get());
            std::cout.flush();
        } else if (gs.state == grla::State::PromptNamesGravPts) {
            /*Out out{std::ostreambuf_iterator<char>(std::cout)};
            grla::DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<grla::NamesGravPtsRq>(rq)) {
                std::abort();
            }
            std::pair<int,int> pos = render_name_grav_pts_intro_screen(rt);
            rt.set_bounding_markers();
            std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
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

            grla::NamesGravPts ngp{
                .player1_name = std::move(p1_name),
                .player2_name = std::move(p2_name),
                .gravity = *gravity,
                .pts_to_win = *pts
            };
            std::get<grla::NamesGravPtsRq>(rq).p->set_value(std::move(ngp));*/
        } else if (gs.state == grla::State::NewRound) {
            /*Out out{std::ostreambuf_iterator<char>(std::cout)};
            grla::DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<grla::AnyKeyRq>(rq)) {
                std::abort();
            }
            rt.set_bounding_markers();
            draw_frame2(rt, gs, "New round (press any key)");
            std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
            term::hide_cursor(out);
            std::cout.flush();
            
            term::wait_any_key();
            std::get<grla::AnyKeyRq>(rq).p->set_value(' ');*/ // Dummy value; the key the user pressed doesn't matter
        } else if (gs.state == grla::State::PromptAngleVelocity) {
            /*grla::DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<grla::AngleVelRq>(rq)) {
                std::abort();
            }

            Out out{std::ostreambuf_iterator<char>(std::cout)};
            rt.set_bounding_markers();
            draw_frame2(rt, gs, {});
            std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
            term::hide_cursor(out);
            std::cout.flush();
            // Angle input
            // TODO:  The 4 and 31 is trial and error.  Need to make this way more robust.
            term::show_cursor(out, gs.city.h+4, 31);
            std::cout.flush();
            std::optional<double> angle {};
            while (!angle) {
                std::cout.flush();
                angle = term::try_get_or(std::cin, 45.0);
            }
            term::show_cursor(out, gs.city.h+5, 18);
            std::cout.flush();
            std::optional<double> velocity {};
            while (!velocity) {
                std::cout.flush();
                velocity = term::try_get_or(std::cin, 6.0);
            }

            grla::AngleVel av{
                .angle = *angle,
                .velocity = *velocity
            };
            term::hide_cursor(out);
            std::get<grla::AngleVelRq>(rq).p->set_value(av);*/
        } else if (gs.state == grla::State::ThrowResult) {
            // Dummy request issued by the game thread to ensure that the ui acks the Throwresult state.  Without
            // this, the game thread could proceed through ThrowResult and to the next PromptAngleVel; if the
            // ui was asleep, it would miss this transition.
            /*grla::DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<grla::AnyKeyRq>(rq)) {
                std::abort();
            }
            std::get<grla::AnyKeyRq>(rq).p->set_value(' '); // Tell the game thread to proceed
            Out out{std::ostreambuf_iterator<char>(std::cout)};
            term::hide_cursor(out);
            draw_frame2(rt, gs, gs.current_player == 1 ? "P1 throwing" : "P2 throwing");
            std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
            std::cout.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds{500});
            
            // Animate the throw
            const double dt = 0.12;
            grla::BananaTrajectory traj = gs.last_throw_result->traj;
            traj.Reset();
            std::optional<grla::Point> banana_pos_previous {};
            bool exit = false;
            for (int steps = 0; steps < 2000; ++steps) {
                grla::Point banana_pos = traj.Step(dt);
                if (banana_pos_previous) {
                    rt.set_pixel(*banana_pos_previous, ' ');
                }
                rt.set_pixel(banana_pos, 'o');

                if (banana_pos.x < 0 || banana_pos.x >= gs.city.w || banana_pos.y < 0 || banana_pos.y >= gs.city.h) {
                    exit = true;
                }

                if (gs.city.is_solid(banana_pos.x, banana_pos.y)) {
                    exit = true;
                }

                if (grla::RectHit(banana_pos, gs.p1_pos, 2, 2)) {
                    exit = true;
                }
                if (grla::RectHit(banana_pos, gs.p2_pos, 2, 2)) {
                    exit = true;
                }
                banana_pos_previous = banana_pos;

                std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
                std::cout.flush();
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                if (exit) {
                    break;
                }
            }

            // TODO:  gs.last_throw_result is an optional that could be empty
            if (gs.last_throw_result->outcome == grla::ThrowResult::Outcome::HitPlayer1) {
                draw_frame2(rt, gs, "P1 hit!");
            }else if (gs.last_throw_result->outcome == grla::ThrowResult::Outcome::HitPlayer2) {
                draw_frame2(rt, gs, "P2 hit!");
            } else if (gs.last_throw_result->outcome == grla::ThrowResult::Outcome::Offscreen) {
                draw_frame2(rt, gs, "Miss (offscreen)");
            } else if (gs.last_throw_result->outcome == grla::ThrowResult::Outcome::HitBuilding) {
                draw_frame2(rt, gs, "Hit building");
            } else {
                draw_frame2(rt, gs, "????????");
            }

            std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
            std::cout.flush();
            // Pause while the result of the throw is displayed on the status bar
            std::this_thread::sleep_for(std::chrono::seconds {2});
            std::cout.flush();*/
        } else if (gs.state == grla::State::GameOver) {
            /*Out out{std::ostreambuf_iterator<char>(std::cout)};
            render_game_over_screen(rt, gs);
            std::ranges::copy(rt.get_all(), std::ostream_iterator<char>(std::cout));
            term::hide_cursor(out);
            std::cout.flush();
            grla::DataRq rq = user_input_request->WaitForRequest();
            if (!std::holds_alternative<grla::AnyKeyRq>(rq)) {
                std::abort();
            }
            term::wait_any_key();
            std::get<grla::AnyKeyRq>(rq).p->set_value(' '); // Dummy value; the key the user pressed doesn't matter
            term::show_cursor(out);
            break;*/  // io thread exits
        }
    } // while (true)
}




int main(int argc, char* argv[]) {
    grla::UserInputRequest user_input_request;
    grla::GameStatePublisher gsp;
    std::thread t(io_thread, &user_input_request, &gsp);
    t.detach();

    grla::PlayMatch(gsp, user_input_request);


    /*int w_image = 2538;
    int h_image = 1276;
    gfx::Canvas c(w_image,h_image);
    {
        std::random_device rd {};
        std::mt19937 re(rd());
        std::uniform_int_distribution<unsigned int> rdist(0, indices.size()-1);
        for (size_t i=0; i<c.NumPixels(); ++i) {
            c.SetPixel(i, static_cast<uint8_t>(rdist(re)));
        }
    }
    
    int g_wh = 150;
    std::vector<gfx::Color> g = gfx::DrawGorilla(g_wh, {
        .fur = gfx::PaletteIndex::GorillaFur,
        .ink = gfx::PaletteIndex::Black
    });
    c.Blit(g, g_wh, g_wh, 50, 200, gfx::Transparent);

    int b_w = 200;
    int b_h = 400;
    std::vector<gfx::Color> b = gfx::DrawBuilding(b_w, b_h, {
        .wall = gfx::PaletteIndex::BuildingGray,
        .edge = gfx::PaletteIndex::BuildingEdge,
        .lit = gfx::PaletteIndex::WindowLit,
        .dark = gfx::PaletteIndex::WindowDark
    });
    c.Blit(b, b_w, b_h, 250, 100, gfx::Transparent);

    int b_sz = 50;
    std::vector<gfx::Color> bna = gfx::DrawBanana(b_sz, 1, {
        .peel = gfx::PaletteIndex::BananaYellow,
        .shade = gfx::PaletteIndex::BananaShade,
        .highlight = gfx::PaletteIndex::BananaHighlight
    });
    c.Blit(bna, b_sz, b_sz, 450, 400, gfx::Transparent);

    sxl.encode(c.GetAll());*/

    return 0;
}


