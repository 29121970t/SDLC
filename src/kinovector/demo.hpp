#pragma once

#include "kinovector/repository.hpp"

#include <ostream>

namespace kino {

/// Сквозной демонстрационный сценарий основного функционала.
void runDemo(KinoRepository& repository, std::ostream& out);

}  // namespace kino
