#pragma once
#include "parallax/app.hpp"

namespace parallax {

// Runs the interactive loop; returns a process exit code.
int run_terminal(App& app, Colour colour);

}  // namespace parallax
