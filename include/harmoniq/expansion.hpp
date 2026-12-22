#pragma once

#include <vector>

#include "harmoniq/gates.hpp"

namespace harmoniq {

/**
 * Equivalente exacto, fase global incluida, con compuertas de un cúbit,
 * controladas, `swap`, `rxx` y `rzz`. Lo que ya es directo sale igual.
 */
std::vector<Gate> expand(const Gate& gate);

/** Como `expand`, y además lo que qelib1.inc no trae como controlada. */
std::vector<Gate> expandForQASM(const Gate& gate);

}  // namespace harmoniq
