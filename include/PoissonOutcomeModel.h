#ifndef POISSON_OUTCOME_MODEL_H
#define POISSON_OUTCOME_MODEL_H

#include "GoalExpectationModel.h"

#include <cstddef>
#include <vector>

struct ScorelineProbability {
    int homeGoals;
    int awayGoals;
    double probability;
};

struct OutcomeProbabilities {
    double homeWin;
    double draw;
    double awayWin;
    std::vector<ScorelineProbability> likelyScorelines;
};

class PoissonOutcomeModel {
public:
    static OutcomeProbabilities predict(const ExpectedGoals& expectedGoals,
                                        std::size_t scorelineCount = 3);
};

#endif
