// SPDX-FileCopyrightText: Steven Ward
// SPDX-License-Identifier: MPL-2.0

/// mrsf (Mrs. Fast, or Multiply Rotate Small Fast) PRNGs by Chris Doty-Humphrey
/**
* \file
* \author Steven Ward
* \sa https://github.com/planet36/PractRand/blob/main/src/RNGs/mrsf.cpp
* \sa https://sourceforge.net/projects/pracrand/files/
*/

#pragma once

#include "urbg_base_class.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <limits>

// s[0] is a
// s[1] is b

// Adapted from:
// PractRand-0.96/src/RNGs/mrsf.cpp
DEF_URBG_SUBCLASS(mrsf32, SINGLE_ARG(std::array<uint32_t, 2>), uint32_t)

/// Prepare the initial state
/**
* The all-zero state never changes, so every output from it would be 0.  Like upstream's
* \c seed, this replaces it with all bits set.
*
* The warm-up discards as many outputs as upstream's \c seed does.  A PRNG constructed from the
* state that upstream's \c seed sets therefore gives the same outputs as upstream.
*/
void
mrsf32::init()
{
    if (s == state_type{})
    {
        s.fill(std::numeric_limits<result_type>::max());
    }

    constexpr int num_warmup_discards = 8; // See warmup-survey.cpp
    for (int i = 0; i < num_warmup_discards; ++i)
    {
        (void)next();
    }
}

mrsf32::result_type
mrsf32::next()
{
    constexpr uint32_t K = 0xD3519D65;
    constexpr int ROT = 13;
    static_assert(K & 1, "must be odd");

    const result_type old = s[0];
    s[0] = s[1] * K;
    s[1] = std::rotl(s[1], ROT) ^ old;
    return old + s[0];
}

// Adapted from:
// PractRand-0.96/src/RNGs/mrsf.cpp
DEF_URBG_SUBCLASS(mrsf64, SINGLE_ARG(std::array<uint64_t, 2>), uint64_t)

/// Prepare the initial state
/**
* The all-zero state never changes, so every output from it would be 0.  Like upstream's
* \c seed, this replaces it with all bits set.
*
* The warm-up discards as many outputs as upstream's \c seed does.  A PRNG constructed from the
* state that upstream's \c seed sets therefore gives the same outputs as upstream.
*/
void
mrsf64::init()
{
    if (s == state_type{})
    {
        s.fill(std::numeric_limits<result_type>::max());
    }

    constexpr int num_warmup_discards = 8; // See warmup-survey.cpp
    for (int i = 0; i < num_warmup_discards; ++i)
    {
        (void)next();
    }
}

mrsf64::result_type
mrsf64::next()
{
    constexpr uint64_t K = 0xAE3769b9D3519D65;
    constexpr int ROT = 23;
    static_assert(K & 1, "must be odd");

    const result_type old = s[0];
    s[0] = s[1] * K;
    s[1] = std::rotl(s[1], ROT) ^ old;
    return old + s[0];
}
