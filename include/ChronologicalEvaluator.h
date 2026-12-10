#ifndef CHRONOLOGICAL_EVALUATOR_H
#define CHRONOLOGICAL_EVALUATOR_H

#include "Match.h"

#include <cstddef>
#include <vector>

struct EvaluationMetrics {
    std::size_t evaluatedMatches = 0;
    double logLoss = 0.0;
    double brierScore = 0.0;
};

struct ChronologicalEvaluation {
    std::size_t trainingCandidates = 0;
    std::size_t testCandidates = 0;
    EvaluationMetrics poissonModel;
    EvaluationMetrics leagueAverageBaseline;
};

class ChronologicalEvaluator {
public:
    // Evaluate the final fraction of matches in kickoff order using an
    // expanding history. Only results available strictly before kickoff count.
    static ChronologicalEvaluation evaluate(const std::vector<Match>& matches,
                                             double testFraction = 0.2);
};

#endif
