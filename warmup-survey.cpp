// SPDX-FileCopyrightText: Steven Ward
// SPDX-License-Identifier: MPL-2.0

/*

g++ -std=c++26 -O2 -march=native -I include warmup-survey.cpp -o warmup-survey && ./warmup-survey

Survey the PRNGs that discard outputs in init ("warm-up").  Each PRNG starts from the state that
init has before its warm-up, and the survey reports how many outputs it takes before the
outputs look filled.

When upstream's seeding code discards outputs, init uses upstream's count.  Otherwise, it uses
the max column.

*/

#include "prng.hpp"
#include "uniform_bits.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <print>
#include <string>
#include <string_view>
#include <vector>

/// The number of calls surveyed for each PRNG
constexpr int max_calls = 48;

/// The number of calls shown in the per-call rows
constexpr int shown_calls = 20;
static_assert(shown_calls <= max_calls);

/// The fraction of bits at which an output looks filled
/**
* An output looks filled when at least this fraction of its bits is set, or, compared with the
* output before it, at least this fraction of its bits changed.
*/
constexpr double threshold = 0.40;

/// A PRNG whose state can be reset to all zeros, without a warm-up
template <typename G>
struct zero_start : G
{
    using state_type = G::state_type;

    zero_start() : G(state_type{}) {}

    static constexpr std::string_view start_name = "zero";

    /// Set the state to what init has before its warm-up when it keeps an all-zero seed
    void reset_state()
    {
        this->s = state_type{};
        if constexpr (requires { this->p; })
        {
            this->p = 0;
        }
    }
};

/// A PRNG whose state can be reset to 1, 2, 3, ..., without a warm-up
template <typename G>
struct iota_start : G
{
    using state_type = G::state_type;

    iota_start() : G(state_type{}) {}

    static constexpr std::string_view start_name = "iota";

    /// Set the state to what init has before its warm-up when it replaces an all-zero seed
    void reset_state()
    {
        for (size_t i = 0; i < std::size(this->s); ++i)
        {
            this->s[i] = static_cast<state_type::value_type>(i + 1);
        }
        if constexpr (requires { this->p; })
        {
            this->p = 0;
        }
    }
};

/// A PRNG whose state can be reset to all bits set, without a warm-up
template <typename G>
struct ones_start : G
{
    using state_type = G::state_type;

    ones_start() : G(state_type{}) {}

    static constexpr std::string_view start_name = "ones";

    /// Set the state to what init has before its warm-up when it replaces an all-zero seed
    void reset_state()
    {
        this->s.fill(std::numeric_limits<typename state_type::value_type>::max());
    }
};

/// A PRNG whose state can be reset to \c tyche_start_state, without a warm-up
/**
* The constants in this state come from the setup in the Tyche-i paper.  They are used so that
* a zero-seeded \c tyche_i_32 gives the same outputs as the published algorithm does with a
* seed of 0 and an index of 0.
*/
template <typename G>
struct tyche_start : G
{
    using state_type = G::state_type;

    tyche_start() : G(state_type{}) {}

    static constexpr std::string_view start_name = "tyche";

    /// Set the state to what init has before its warm-up when it replaces an all-zero seed
    void reset_state() { this->s = tyche_start_state<typename state_type::value_type>; }
};

/// One value per call
using series = std::array<double, max_calls>;

/// The index of the first call whose value reaches the threshold, starting at \a first
[[nodiscard]] constexpr int
first_reaching(const series& values, int first) noexcept
{
    for (int k = first; k < max_calls; ++k)
    {
        if (values[k] >= threshold)
        {
            return k;
        }
    }
    return max_calls;
}

/// What the survey measured for one PRNG
struct survey_result
{
    std::string_view name;
    std::string_view start_name;

    /// popcount[k] is the fraction of bits set in output k
    series popcount{};

    /// delta[k] is the fraction of bits that differ between output k and output k - 1, so it
    /// starts at call 1
    series delta{};

    /// The index of the first call whose popcount reaches the threshold
    int popcount_discards = 0;

    /// The index of the first call whose delta reaches the threshold
    int delta_discards = 0;
};

/// Run \a Start from its reset state and measure its first \c max_calls outputs
template <typename Start>
[[nodiscard]] survey_result
survey(std::string_view name)
{
    Start g;
    g.reset_state();

    // The popcounts below need every bit of an output to be random, and an output to fit in
    // uint64_t.
    constexpr int bits = urbg_uniform_bits<Start>;
    static_assert(bits == std::numeric_limits<typename Start::result_type>::digits);
    static_assert(bits <= std::numeric_limits<uint64_t>::digits);

    survey_result r{.name = name, .start_name = Start::start_name};
    uint64_t previous = 0;
    for (int k = 0; k < max_calls; ++k)
    {
        const auto output = static_cast<uint64_t>(g.next());
        r.popcount[k] = std::popcount(output) / static_cast<double>(bits);
        if (k > 0)
        {
            r.delta[k] = std::popcount(output ^ previous) / static_cast<double>(bits);
        }
        previous = output;
    }
    r.popcount_discards = first_reaching(r.popcount, 0);
    r.delta_discards = first_reaching(r.delta, 1);
    return r;
}

/// One row of percentages, with "-" before call \a first and a star after call \a marked
/**
* When \a marked is past the last shown call, the row ends with " >" instead.
*/
[[nodiscard]] std::string
format_row(std::string_view label, const series& values, int first, int marked)
{
    std::string row = std::format("  {:<8}", label);
    for (int k = 0; k < shown_calls; ++k)
    {
        if (k < first)
        {
            row += "  - ";
        }
        else
        {
            row += std::format("{:3.0f}{}", values[k] * 100, (k == marked) ? '*' : ' ');
        }
    }
    row.erase(row.find_last_not_of(' ') + 1);
    if (marked >= shown_calls)
    {
        row += " >";
    }
    return row;
}

/// A discard count, or ">N" when no call up to N reached the threshold
[[nodiscard]] std::string
format_count(int count)
{
    if (count >= max_calls)
    {
        return std::format(">{}", max_calls - 1);
    }
    return std::format("{}", count);
}

/// Print the key and the table of discard counts
void
print_summary(const std::vector<survey_result>& results)
{
    std::println("Outputs to discard after each start state.  The count is the index of the");
    std::println("first output that looks filled:");
    std::println("  popcount  at least {:.0f}% of its bits are set", threshold * 100);
    std::println("  delta     at least {:.0f}% of its bits differ from the output before it",
                 threshold * 100);
    std::println("  max       the larger of the popcount and delta counts");
    std::println("The start state is all zeros (zero), 1, 2, 3, ... (iota), all bits set");
    std::println("(ones), or the constants of Tyche's setup (tyche).\n");

    constexpr std::string_view longest_prng_name = "xoroshiro1024plusplus";
    constexpr std::string_view col_start = "start";
    constexpr std::string_view col_popcount = "popcount";
    constexpr std::string_view col_delta = "delta";
    constexpr std::string_view col_max = "max";

    std::println("{:<{}}  {:<{}}  {:>{}}  {:>{}}  {:>{}}",
            "PRNG", longest_prng_name.size(),
            col_start, col_start.size(),
            col_popcount, col_popcount.size(),
            col_delta, col_delta.size(),
            col_max, col_max.size());
    std::println("{:-<{}}  {:-<{}}  {:->{}}  {:->{}}  {:->{}}",
            "", longest_prng_name.size(),
            "", col_start.size(),
            "", col_popcount.size(),
            "", col_delta.size(),
            "", col_max.size());
    for (const auto& r : results)
    {
        std::println("{:<{}}  {:<{}}  {:>{}}  {:>{}}  {:>{}}",
                r.name, longest_prng_name.size(),
                r.start_name, col_start.size(),
                format_count(r.popcount_discards), col_popcount.size(),
                format_count(r.delta_discards), col_delta.size(),
                format_count(std::max(r.popcount_discards, r.delta_discards)), col_max.size());
    }
}

/// Print the per-call percentages behind each count, between two copies of the call header
void
print_details(const std::vector<survey_result>& results)
{
    std::println("\nPercent of bits set (popcount) and changed from the previous output");
    std::println("(delta) for calls 0-{}.  A star marks the output that gives each count.",
                 shown_calls - 1);
    std::println("A row that ends in \">\" has its count past call {}.\n", shown_calls - 1);

    std::string header = std::format("{:<10}", "call");
    for (int k = 0; k < shown_calls; ++k)
    {
        header += std::format("{:3} ", k);
    }
    header.pop_back();
    std::println("{}", header);

    for (const auto& r : results)
    {
        std::println("\n{} ({})", r.name, r.start_name);
        std::println("{}", format_row("popcount", r.popcount, 0, r.popcount_discards));
        std::println("{}", format_row("delta", r.delta, 1, r.delta_discards));
    }

    std::println("\n{}", header);
}

// NOLINTNEXTLINE(bugprone-exception-escape)
int main()
{
    const std::vector<survey_result> results{
        survey<zero_start<biski64>>("biski64"),
        survey<zero_start<klimov_shamir_32>>("klimov_shamir_32"),
        survey<zero_start<mrc32>>("mrc32"),
        survey<zero_start<mrc64>>("mrc64"),
        survey<zero_start<sfc32>>("sfc32"),
        survey<zero_start<sfc64>>("sfc64"),
        survey<iota_start<xoroshiro128aox>>("xoroshiro128aox"),
        survey<iota_start<xoroshiro128plusplus>>("xoroshiro128plusplus"),
        survey<iota_start<xoroshiro128starstar>>("xoroshiro128starstar"),
        survey<iota_start<xoroshiro1024plusplus>>("xoroshiro1024plusplus"),
        survey<iota_start<xoroshiro1024starstar>>("xoroshiro1024starstar"),
        survey<iota_start<xoshiro128plusplus>>("xoshiro128plusplus"),
        survey<iota_start<xoshiro128starstar>>("xoshiro128starstar"),
        survey<iota_start<xoshiro256plusplus>>("xoshiro256plusplus"),
        survey<iota_start<xoshiro256starstar>>("xoshiro256starstar"),
        survey<iota_start<xoshiro512plusplus>>("xoshiro512plusplus"),
        survey<iota_start<xoshiro512starstar>>("xoshiro512starstar"),
        survey<ones_start<mrsf32>>("mrsf32"),
        survey<ones_start<mrsf64>>("mrsf64"),
        survey<tyche_start<tyche_i_32>>("tyche_i_32"),
        survey<tyche_start<tyche_i_64>>("tyche_i_64"),
    };

    print_summary(results);
    print_details(results);
}
