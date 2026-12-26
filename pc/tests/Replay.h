#pragma once

#include <filesystem>
#include <string>

namespace record {

/** What has been compared so far. */
struct Tally {
    int steps = 0;
    int choices = 0;       // that the computer player made
    long long comparisons = 0;
    int inexact = 0;       // numbers that were close enough, but not the same to the last digit
};

/**
 * Plays a record again and compares it with JavaScript after every order. Returns the first difference, or an empty text.
 * With `asksCommander` the C++ computer player chooses the computer's orders, and must choose the same ones.
 */
std::string replayRecord(const std::filesystem::path& path, bool asksCommander, Tally& tally);

} // namespace record
