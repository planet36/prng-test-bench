// SPDX-FileCopyrightText: Steven Ward
// SPDX-License-Identifier: MPL-2.0

/// mrc (Mr. Count, or Multiply Rotate Count) PRNGs by Chris Doty-Humphrey
/**
* \file
* \author Steven Ward
* \sa https://github.com/planet36/PractRand/blob/main/src/RNGs/mrc.cpp
* \sa https://sourceforge.net/projects/pracrand/files/
*/

#pragma once

#include "urbg_base_class.hpp"

#include <array>
#include <bit>
#include <cstdint>

// s[0] is a
// s[1] is b
// s[2] is the counter

// Adapted from:
// PractRand-0.96/src/RNGs/mrc.cpp
DEF_URBG_SUBCLASS(mrc32, SINGLE_ARG(std::array<uint32_t, 3>), uint32_t)

/// Prepare the initial state
/**
* The warm-up discards as many outputs as upstream's \c seed does.  A PRNG constructed from the
* state that upstream's \c seed sets therefore gives the same outputs as upstream.
*/
void
mrc32::init()
{
    constexpr int num_warmup_discards = 7; // See warmup-survey.cpp
    for (int i = 0; i < num_warmup_discards; ++i)
    {
        (void)next();
    }
}

mrc32::result_type
mrc32::next()
{
    constexpr uint32_t K = 0x7f4a7c15;
    constexpr int ROT = 19;
    static_assert(K & 1, "must be odd");

    const result_type old = s[0] * K;
    s[0] = s[1] + s[2]++;
    s[1] = std::rotl(s[1], ROT) ^ old;
    return old + s[0];
}

// Adapted from:
// PractRand-0.96/src/RNGs/mrc.cpp
DEF_URBG_SUBCLASS(mrc64, SINGLE_ARG(std::array<uint64_t, 3>), uint64_t)

/// Prepare the initial state
/**
* The warm-up discards as many outputs as upstream's \c seed does.  A PRNG constructed from the
* state that upstream's \c seed sets therefore gives the same outputs as upstream.
*/
void
mrc64::init()
{
    constexpr int num_warmup_discards = 6; // See warmup-survey.cpp
    for (int i = 0; i < num_warmup_discards; ++i)
    {
        (void)next();
    }
}

mrc64::result_type
mrc64::next()
{
    constexpr uint64_t K = 0x9e3779b97f4a7c15;
    constexpr int ROT = 21;
    static_assert(K & 1, "must be odd");

    const result_type old = s[0] * K;
    s[0] = s[1] + s[2]++;
    s[1] = std::rotl(s[1], ROT) ^ old;
    return old + s[0];
}
