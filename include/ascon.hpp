// SPDX-FileCopyrightText: Steven Ward
// SPDX-License-Identifier: MPL-2.0

/// PRNGs that use parts of the Ascon permutation
/**
* \file
* \author Steven Ward
* \sa https://doi.org/10.6028/NIST.SP.800-232
* \sa https://ascon.iaik.tugraz.at/files/asconv12-nist.pdf
*
* Ascon is a family of lightweight ciphers and hash functions by Christoph Dobraunig, Maria
* Eichlseder, Florian Mendel, and Martin Schläffer.  Its modes use 8 or 12 rounds of the
* permutation between outputs.  These PRNGs use 1 round or less, so they are not
* cryptographically secure.
*/

#pragma once

#include "urbg_base_class.hpp"
#include "wyprimes.hpp"

#include <array>
#include <bit>
#include <cstdint>

#if !defined(__SIZEOF_INT128__)
#error "__SIZEOF_INT128__ not defined"
#endif

/// A linear diffusion function (Sigma) of Ascon, whose right rotations are \a R1 and \a R2
/**
* It is invertible for every pair of rotations that Ascon uses.
*/
template <int R1, int R2>
[[nodiscard]] constexpr uint64_t
ascon_sigma(const uint64_t x)
{
    return x ^ std::rotr(x, R1) ^ std::rotr(x, R2);
}

/// 1 round of the Ascon permutation per output, with a Weyl sequence as the round constant
/**
* s[0] to s[4] are the Ascon state, and s[5] is the Weyl sequence.
*
* The Weyl sequence guarantees a period of at least 2^64.  It also makes every round differ, so
* an all-zero state does not need to be replaced.
*
* The output is s[0] and s[1], which are the words that Ascon-PRF outputs.
* \sa https://eprint.iacr.org/2021/1574
*/
DEF_URBG_SUBCLASS(ascon_r1_128, SINGLE_ARG(std::array<uint64_t, 6>), __uint128_t)

/// Prepare the initial state
void
ascon_r1_128::init()
{}

ascon_r1_128::result_type
ascon_r1_128::next()
{
    auto [x0, x1, x2, x3, x4, weyl] = s;

    weyl += wyprimes::_wyp[0];

    // constant-addition layer
    x2 ^= weyl;

    // substitution layer
    x0 ^= x4;
    x4 ^= x3;
    x2 ^= x1;

    const auto t0 = ~x0 & x1;
    const auto t1 = ~x1 & x2;
    const auto t2 = ~x2 & x3;
    const auto t3 = ~x3 & x4;
    const auto t4 = ~x4 & x0;

    x0 ^= t1;
    x1 ^= t2;
    x2 ^= t3;
    x3 ^= t4;
    x4 ^= t0;

    x1 ^= x0;
    x0 ^= x4;
    x3 ^= x2;
    x2 = ~x2;

    // linear diffusion layer
    x0 = ascon_sigma<19, 28>(x0);
    x1 = ascon_sigma<61, 39>(x1);
    x2 = ascon_sigma<1, 6>(x2);
    x3 = ascon_sigma<10, 17>(x3);
    x4 = ascon_sigma<7, 41>(x4);

    s = {x0, x1, x2, x3, x4, weyl};

    return (static_cast<result_type>(x1) << 64) | x0;
}

/// A multiply between 2 linear diffusion functions of Ascon, applied to a Weyl sequence
/**
* Ascon has no multiply, so only the linear diffusion functions come from it.  They are the
* ones for x0 and x4.  The one for x2 rotates by only 1 and 6, and every pair of functions
* that included it failed PractRand by 32MB.
*/
DEF_URBG_SUBCLASS(ascon_sigma_mul, uint64_t, uint64_t)

/// Prepare the initial state
void
ascon_sigma_mul::init()
{}

ascon_sigma_mul::result_type
ascon_sigma_mul::next()
{
    constexpr uint64_t M = 0x9fb21c651e98df25; // prime (popcount = 34), from rrmxmx
    static_assert(M & 1, "must be odd");

    s += wyprimes::_wyp[0];

    auto x = s;
    x = ascon_sigma<19, 28>(x);
    x *= M;
    x = ascon_sigma<7, 41>(x);
    return x;
}
