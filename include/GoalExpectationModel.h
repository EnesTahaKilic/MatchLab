#ifndef GOAL_EXPECTATION_MODEL_H
#define GOAL_EXPECTATION_MODEL_H

#include "League.h"

#include <cstdint>
#include <string>

struct ExpectedGoals {
    double home;
    double away;
};

class GoalExpectationModel {
public:
    static ExpectedGoals predict(const League& league,
                                 const std::string& homeTeam,
                                 const std::string& awayTeam,
                                 std::int64_t asOfTime);
};

#endif
