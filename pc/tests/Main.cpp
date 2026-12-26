// Runs all tests, then repeats the recorded battles.
//   kombat-tests [folder with records ...]     without a folder: pc/tests/records
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <vector>

#include "Replay.h"
#include "Testing.h"

namespace {

int runTests() {
    int failed = 0;
    for (const auto& [name, run] : testing::allTests()) {
        testing::failures().clear();
        run();
        if (testing::failures().empty()) continue;
        failed++;
        std::printf("FAILED: %s\n", name.c_str());
        for (const std::string& failure : testing::failures()) std::printf("    %s\n", failure.c_str());
    }
    std::printf("%zu tests, %d failed\n", testing::allTests().size(), failed);
    return failed;
}

int repeatRecords(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> records;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() == ".txt") records.push_back(entry.path());
    }
    std::ranges::sort(records);
    int failed = 0;
    record::Tally tally;
    for (const std::filesystem::path& path : records) {
        for (const bool asksCommander : {false, true}) {
            const std::string difference = record::replayRecord(path, asksCommander, tally);
            if (difference.empty()) continue;
            failed++;
            std::printf("FAILED: %s, %s: %s\n", path.filename().string().c_str(), asksCommander ? "played by the C++ computer" : "repeated order by order", difference.c_str());
        }
    }
    std::printf("%zu records, each repeated order by order and played by the C++ computer: %d failed\n", records.size(), failed);
    std::printf("%d steps, %d choices of the computer, %lld lines compared, %d numbers not the same to the last digit\n", tally.steps, tally.choices, tally.comparisons, tally.inexact);
    return failed + (records.empty() ? 1 : 0);
}

} // namespace

int main(int count, char** arguments) {
    int failed = runTests();
    std::vector<std::filesystem::path> folders(arguments + 1, arguments + count);
    if (folders.empty()) folders.emplace_back(RECORD_FOLDER);
    for (const std::filesystem::path& folder : folders) failed += repeatRecords(folder);
    return failed ? 1 : 0;
}
