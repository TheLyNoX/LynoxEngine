#pragma once

// ─────────────────────────────────────────────
//  Grid / rendering constants
// ─────────────────────────────────────────────
constexpr int GRID_SIZE  = 40;
constexpr int PIN_RADIUS = 5;

// ─────────────────────────────────────────────
//  Built-in node function IDs
// ─────────────────────────────────────────────
enum BuiltinId : int {
    FN_REROUTE   = 0,
    FN_NOT       = 1,
    FN_AND       = 2,
    FN_OR        = 3,
    FN_CONSTANT  = 4,
    FN_LAMP      = 5,
    FN_CLOCK     = 10,
    FN_SEG7      = 11,
    FN_DELAY     = 16,
    FN_SWITCH    = 25,
    FN_REGISTER  = 26,

    // ── Conversions de type ──────────────────
    // FN_PACK  : N entrées 1-bit → 1 sortie N-bit
    //   Le nombre d'entrées est déterminé par le type de la sortie.
    //   ex: sortie 8-bit → 8 entrées 1-bit
    FN_PACK      = 30,

    // FN_UNPACK : 1 entrée N-bit → N sorties 1-bit
    //   Le nombre de sorties est déterminé par le type de l'entrée.
    FN_UNPACK    = 31,

    FN_INPUT     = 500,
    FN_OUTPUT    = 501,
    FN_USER_BASE = 1000
};
