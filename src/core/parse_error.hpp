#pragma once

#include <string>

namespace theia::core {

/// Why some text (FEN, SAN, UCI, PGN) could not be read, in words fit to show a user.
struct ParseError {
    std::string message;
};

} // namespace theia::core
