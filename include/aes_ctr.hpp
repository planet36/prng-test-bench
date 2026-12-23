// SPDX-FileCopyrightText: Steven Ward
// SPDX-License-Identifier: MPL-2.0

/// PRNGs that use AES instructions
/**
* \file
* \author Steven Ward
*
* Each PRNG encrypts a counter with fixed keys.  The number in its name is the number of
* rounds of AES, and each round has its own key.  In the state, s[0] is the counter and the
* remaining elements are the keys.
*/

#pragma once

#if defined(__AES__)

#include "mm_cast.hpp"
#include "simd_types.hpp"
#include "urbg_base_class.hpp"
#include "wyprimes.hpp"

#include <cstddef>
#include <cstdint>
#include <immintrin.h>

#if !defined(__SIZEOF_INT128__)
#error "__SIZEOF_INT128__ not defined"
#endif

#if !defined(__SSE4_1__)
#error "Architecture not supported"
#endif

/// Adjust \a key so that its 64-bit lanes differ
/**
* The 64-bit lanes of the key must differ.
* With a key of (K, K), if the counter
* (A, B) gives the output (X, Y), then the counter (B, A) gives the output (Y, X).
* \param key the key
* \return the adjusted key
*/
[[nodiscard]] static inline auto
rectify_key(__m128i key)
{
    // SHA-512 H0[1] and H0[0] (FIPS 180-4, section 5.3.5)
    // most significant elem first
    const auto key_mask = _mm_set_epi64x(static_cast<int64_t>(UINT64_C(0xbb67ae8584caa73b)),
                                         static_cast<int64_t>(UINT64_C(0x6a09e667f3bcc908)));

    const auto swapped = _mm_shuffle_epi32(key, _MM_SHUFFLE(1, 0, 3, 2));

    // all ones if the lanes are equal, all zeros otherwise
    const auto equal_mask = _mm_cmpeq_epi64(key, swapped);

    key = _mm_xor_si128(key, _mm_and_si128(equal_mask, key_mask));

    return key;
}

/// Prepare the initial state of an AES counter PRNG
/**
* The keys are adjusted, if necessary, so that their 64-bit lanes differ.
*/
template <size_t N>
inline void
aes_ctr_init(simd_arr_t<N>& s)
{
    for (size_t i = 1; i < N; ++i)
    {
        s[i] = rectify_key(s[i]);
    }
}

/// Use AES to encrypt the counter with the keys s[1] to s[N-1], and advance it
/**
* It takes 2 rounds for every input bit to affect every output bit.  After 1 round, an input
* byte reaches only the 4 bytes of one column.
*/
template <size_t N>
requires (N >= 1+2)
[[nodiscard]] inline __uint128_t
aes_ctr_next(simd_arr_t<N>& s)
{
    /*
    * The counter increment \c inc used below forms a Weyl sequence.
    * These are the criteria for its 64-bit lane values:
    *   1) Must be odd
    *   2) Must be unique across lanes
    *
    * \sa https://en.wikipedia.org/wiki/Weyl_sequence#In_computing
    */

    const __m128i inc = wyprimes::vec128_01();

    __m128i dst = s[0];
    s[0] = _mm_add_epi64(s[0], inc);

    for (size_t i = 1; i < N; ++i)
    {
        dst = _mm_aesenc_si128(dst, s[i]);
    }

    return uint128_from_m128i(dst);
}

DEF_URBG_SUBCLASS(aes_r2_ctr_128, simd_arr_t<1+2>, __uint128_t)

/// Prepare the initial state
void
aes_r2_ctr_128::init()
{
    aes_ctr_init(s);
}

aes_r2_ctr_128::result_type
aes_r2_ctr_128::next()
{
    return aes_ctr_next(s);
}

DEF_URBG_SUBCLASS(aes_r3_ctr_128, simd_arr_t<1+3>, __uint128_t)

/// Prepare the initial state
void
aes_r3_ctr_128::init()
{
    aes_ctr_init(s);
}

aes_r3_ctr_128::result_type
aes_r3_ctr_128::next()
{
    return aes_ctr_next(s);
}

DEF_URBG_SUBCLASS(aes_r4_ctr_128, simd_arr_t<1+4>, __uint128_t)

/// Prepare the initial state
void
aes_r4_ctr_128::init()
{
    aes_ctr_init(s);
}

aes_r4_ctr_128::result_type
aes_r4_ctr_128::next()
{
    return aes_ctr_next(s);
}

#else

#warning "__AES__ not defined"

#endif
