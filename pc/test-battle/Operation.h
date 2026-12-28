// A battle that belongs to an operation of the campaign. The order comes in as text and the result goes out the same way, see
// Kombat/District/Save.h, so this page learns nothing about the campaign but what the battle needs.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Kombat/District/Battles.h"
#include "Kombat/District/Places.h"
#include "Kombat/District/Save.h"
#include "Kombat/TestBattle.h"

class Operation {
public:
    /** False if this is no order that can be fought. */
    bool open(std::string_view text) {
        order = kombat::district::loadOrder(text);
        if (order && !kombat::district::canBeFought(order->kind)) order.reset();
        return order.has_value();
    }
    void close() { order.reset(); }
    bool isOpen() const { return order.has_value(); }

    std::string_view name() const { return kombat::keyOf(order->kind); }
    bool isNight() const { return order->isNight; }
    kombat::MapId map() const { return kombat::district::placeOf(order->place).map; }
    kombat::Battle begin(kombat::MapPtr ground) const { return kombat::district::battleFor(std::move(ground), *order); }
    std::string result(const kombat::Battle& battle) const { return kombat::district::save(kombat::district::resultOf(battle, *order)); }

    /** Our people, as the page shows them. The names stay in the order. */
    std::vector<kombat::Person> people(const kombat::Battle& battle) const {
        std::vector<kombat::Person> people;
        for (std::size_t i = 0; i < order->people.size(); i++) {
            const kombat::PlannedUnit& unit = battle.plan->forces[0][i];
            people.push_back({unit.kind, order->people[i].name, unit.skill, "", unit.traits, unit.leads});
        }
        return people;
    }

private:
    std::optional<kombat::district::BattleOrder> order;
};
