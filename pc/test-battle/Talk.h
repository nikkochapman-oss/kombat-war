// How a test page and its rules talk: lines of words go in, JSON comes out.
#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>

#include "Kombat/Map.h"

/** Writes one JSON value after another, and the commas between them. */
class Json {
public:
    Json& open(char bracket) { comma(); text += bracket; isFirst = true; return *this; }
    Json& close(char bracket) { text += bracket; isFirst = false; return *this; }
    Json& key(std::string_view name) { comma(); quote(name); text += ':'; isFirst = true; return *this; }
    Json& value(std::string_view words) { comma(); quote(words); return *this; }
    Json& value(const char* words) { return value(std::string_view(words)); }
    Json& value(bool truth) { comma(); text += truth ? "true" : "false"; return *this; }
    Json& value(int number) { comma(); text += std::to_string(number); return *this; }
    Json& value(std::size_t number) { return value(static_cast<int>(number)); }
    Json& value(double number) {
        comma();
        char digits[32];
        const auto end = std::to_chars(digits, digits + sizeof digits, std::round(number * 1000) / 1000).ptr;
        text.append(digits, end);
        return *this;
    }
    template <class Value> Json& pair(std::string_view name, const Value& what) { return key(name).value(what); }
    Json& at(kombat::Point point) { return pair("x", point.x).pair("z", point.z); }
    std::string text;

private:
    void comma() {
        if (!isFirst) text += ',';
        isFirst = false;
    }
    void quote(std::string_view words) {
        text += '"';
        for (const char letter : words) {
            if (letter == '"' || letter == '\\') text += '\\';
            text += letter;
        }
        text += '"';
    }
    bool isFirst = true;
};

/** The words of a command, one after the other. */
class Words {
public:
    explicit Words(std::string_view line) : rest(line) {}
    std::string_view word() {
        const std::size_t end = std::min(rest.find(' '), rest.size());
        const std::string_view found = rest.substr(0, end);
        rest.remove_prefix(std::min(end + 1, rest.size()));
        return found;
    }
    int number() { return std::atoi(std::string(word()).c_str()); }
    double real() { return std::strtod(std::string(word()).c_str(), nullptr); }
    kombat::Point point() {
        const double x = real();
        return {x, real()};
    }
    bool isEmpty() const { return rest.empty(); }

private:
    std::string_view rest;
};
