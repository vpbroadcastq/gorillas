# ToDo

## Game state and threading

- Strengthen [state publication](gorilla/game.h): ensure updates and condition-variable
  waits are synchronized, decide whether every state transition must be observed,
  and encapsulate the mutex and condition variable.
- Clarify who can publish updates and ensure each state change is published. Consider
  whether the publisher should manage the state directly and create immutable snapshots
  itself, so callers cannot mutate a snapshot after publication.
- Keep the UI's snapshot in sync with values received from user input, and review
  whether `current_player` needs to be optional. See [game.cpp](gorilla/game.cpp).
- Establish and check the invariant that a throw result exists before the UI uses it.
  See [main.cpp](exe/main.cpp).


## City and simulation

- Define valid city and arena dimensions, including their relationship to the
  frontend's available space. Decide whether city width should be derived from
  `building_top` and ensure the vector is nonempty and matches the width before
  placing gorillas. See [game.h](gorilla/game.h) and [private.cpp](gorilla/private.cpp).
- Review the trajectory API: consider requesting a position at a time instead of
  exposing the simulation step size. Separate angle-to-vector conversion from
  terminal scaling, and centralize the scaling constants.
- Clarify the throw's initial-position offsets and simplify the building-segment
  iteration if appropriate. See [private.cpp](gorilla/private.cpp).


## Rendering and terminal

- Add bounds checking to text rendering and consider returning the written coordinates.
  Use a more robust way to position input cursors instead of trial-and-error offsets;
  document that render-target coordinates are zero-based while ANSI cursor coordinates
  are one-based. See [main.cpp](exe/main.cpp).
- Handle terminal resizing, including the render target and arena dimensions. Review
  raw-mode setup and restoration, including unexpected exits, and its success check.
  See [terminal.cpp](exe/terminal.cpp) and [terminal.h](exe/terminal.h).
- Review terminal I/O abstractions: the UI currently flushes `std::cout` despite using
  `IOut`; reconsider which output helpers are frontend-specific, simplify cursor
  formatting, and consider reading input directly into an output iterator.
- Review the character type used by `try_read_char`. See [terminal.cpp](exe/terminal.cpp).


## Library API

- Clarify the public frontend header (including its name), keep implementation details
  in [private.h](gorilla/private.h), and move `RectHit` back to the private API if
  appropriate. See [game.h](gorilla/game.h).


## Features and implementations

- Windows build.
- C# implementation.
- Rust implementation.
