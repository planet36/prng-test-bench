// SPDX-FileCopyrightText: Steven Ward
// SPDX-License-Identifier: MPL-2.0

/// Tyche-i PRNGs by Samuel Neves and Filipe Araujo
/**
* \file
* \author Steven Ward
* \sa https://doi.org/10.1007/978-3-642-31464-3_10
*
* Tyche repeatedly applies the quarter round of the ChaCha stream cipher to its state.
* Tyche-i applies the inverse of the quarter round instead, which is faster because more of
* its operations can run at the same time.
*
* The expected period for an n-bit state is about 2^(n-1), but no minimum is guaranteed.
*/

#pragma once

#include "golden_ratio.h"
#include "urbg_base_class.hpp"

#include <array>
#include <bit>
#include <concepts>
#include <cstdint>

// s[0] is a
// s[1] is b
// s[2] is c
// s[3] is d

/// The state that replaces an all-zero state
/**
* The last 2 elements are 2^N/phi and 2^N/pi, rounded down, where N is the number of bits in
* \a T.  For 32 bits, this is the state that the paper's setup makes from a seed of 0 and an
* index of 0.
*/
template <std::unsigned_integral T>
inline constexpr std::array<T, 4> tyche_start_state{};

template <>
inline constexpr std::array<uint32_t, 4> tyche_start_state<uint32_t>{
    0, 0, GOLDEN_RATIO_32, UINT32_C(0x517cc1b7),
};

template <>
inline constexpr std::array<uint64_t, 4> tyche_start_state<uint64_t>{
    0, 0, GOLDEN_RATIO_64, UINT64_C(0x517cc1b727220a94),
};

/// The inverse of a quarter round whose left rotations are \a R1, \a R2, \a R3, and \a R4
template <int R1, int R2, int R3, int R4, std::unsigned_integral T>
inline void
tyche_mix_i(std::array<T, 4>& s)
{
    s[1] = std::rotr(s[1], R4) ^ s[2];
    s[2] -= s[3];
    s[3] = std::rotr(s[3], R3) ^ s[0];
    s[0] -= s[1];
    s[1] = std::rotr(s[1], R2) ^ s[2];
    s[2] -= s[3];
    s[3] = std::rotr(s[3], R1) ^ s[0];
    s[0] -= s[1];
}

DEF_URBG_SUBCLASS(tyche_i_32, SINGLE_ARG(std::array<uint32_t, 4>), uint32_t)

/// Prepare the initial state
/**
* The all-zero state never changes, so every output from it would be 0.
*
* The warm-up mixes the state as many times as the paper's setup does.  A PRNG constructed
* from the state that the paper's setup has before it mixes therefore gives the same outputs
* as the paper's Tyche-i.
*/
void
tyche_i_32::init()
{
    if (s == state_type{})
    {
        s = tyche_start_state<uint32_t>;
    }

    constexpr int num_warmup_discards = 20; // See warmup-survey.cpp
    for (int i = 0; i < num_warmup_discards; ++i)
    {
        (void)next();
    }
}

tyche_i_32::result_type
tyche_i_32::next()
{
    // The rotations of the ChaCha quarter round
    tyche_mix_i<16, 12, 8, 7>(s);
    return s[0];
}

/// A 64-bit adaptation of Tyche-i, which is not in the paper
DEF_URBG_SUBCLASS(tyche_i_64, SINGLE_ARG(std::array<uint64_t, 4>), uint64_t)

/// Prepare the initial state
/**
* The all-zero state never changes, so every output from it would be 0.
*
* The survey reports 1 discard, but the warm-up uses the 20 of the paper's 32-bit setup.  The
* paper says that the inverse of the quarter round spreads a change more slowly than the
* quarter round does.
*/
void
tyche_i_64::init()
{
    if (s == state_type{})
    {
        s = tyche_start_state<uint64_t>;
    }

    constexpr int num_warmup_discards = 20; // See warmup-survey.cpp
    for (int i = 0; i < num_warmup_discards; ++i)
    {
        (void)next();
    }
}

tyche_i_64::result_type
tyche_i_64::next()
{
    // The rotations of the BLAKE2b function G, as left rotations (RFC 7693, section 2.1)
    tyche_mix_i<32, 40, 48, 1>(s);
    return s[0];
}
