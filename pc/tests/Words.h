// The lines of a record: the state of a battle, its orders and its events, written like tools/record-battles.js does.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "Kombat/Battle.h"
#include "Kombat/Campaign.h"

namespace record {

/** One line, word by word. Numbers with digits behind the point are kept as numbers, to be compared as such. */
class Words {
public:
    Words& add(int value);
    Words& add(std::size_t value);
    Words& add(std::uint32_t value);
    Words& add(bool value) { return add(value ? 1 : 0); }
    Words& add(std::string_view text);
    Words& add(const char* text) { return add(std::string_view(text)); }
    Words& add(kombat::Point at) { return real(at.x).real(at.z); }
    Words& real(double value);
    /** An enum by its id in JavaScript. */
    template <class Enum> requires std::is_enum_v<Enum> Words& add(Enum value) { return add(kombat::keyOf(value)); }
    /** A dash for nothing. */
    template <class Value> Words& add(const std::optional<Value>& value) { return value ? add(*value) : add("-"); }
    template <class Value> Words& addAll(const std::vector<Value>& values) {
        for (const Value& value : values) add(value);
        return *this;
    }

    std::string text() const;
    /** Is this what a line of a record says? Numbers may be off by a millionth; `inexact` counts those that are off at all. */
    bool matches(std::string_view expected, int& inexact) const;

private:
    struct Word {
        std::string text;
        std::optional<double> number;
    };
    std::vector<Word> words;
};

std::vector<std::string_view> split(std::string_view line);

using Lines = std::map<std::string, Words, std::less<>>;
void addLines(const kombat::Battle& battle, Lines& lines);
void addLines(const kombat::Campaign& campaign, Lines& lines);

Words wordsOf(const kombat::Order& order);
Words wordsOf(const kombat::Event& event);
Words wordsOf(const kombat::Forecast& forecast, const kombat::Weapon& weapon);

/** The other way: an order from its words in a record. */
kombat::Order orderFrom(std::string_view line);

} // namespace record
