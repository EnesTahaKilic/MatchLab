#include "PoissonOutcomeModel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

std::vector<double> probabilitiesForGoals(double expectedGoals) {
    if (!std::isfinite(expectedGoals) || expectedGoals < 0.0 || expectedGoals > 20.0) {
        throw std::invalid_argument("Expected goals must be finite and between 0 and 20");
    }

    const int maximumGoals = static_cast<int>(
        std::ceil(expectedGoals + 10.0 * std::sqrt(expectedGoals) + 10.0));
    std::vector<double> probabilities(maximumGoals + 1);
    probabilities[0] = std::exp(-expectedGoals);
    for (int goals = 1; goals <= maximumGoals; ++goals) {
        probabilities[goals] = probabilities[goals - 1] * expectedGoals / goals;
    }

    double totalProbability = 0.0;
    for (const double probability : probabilities) {
        totalProbability += probability;
    }
    for (double& probability : probabilities) {
        probability /= totalProbability;
    }

    return probabilities;
}

} // namespace

OutcomeProbabilities PoissonOutcomeModel::predict(const ExpectedGoals& expectedGoals,
                                                  std::size_t scorelineCount) {
    if (scorelineCount == 0) {
        throw std::invalid_argument("At least one likely scoreline must be requested");
    }

    const std::vector<double> homeGoals = probabilitiesForGoals(expectedGoals.home);
    const std::vector<double> awayGoals = probabilitiesForGoals(expectedGoals.away);

    OutcomeProbabilities result{0.0, 0.0, 0.0, {}};
    std::vector<ScorelineProbability> scorelines;
    scorelines.reserve(homeGoals.size() * awayGoals.size());

    for (std::size_t home = 0; home < homeGoals.size(); ++home) {
        for (std::size_t away = 0; away < awayGoals.size(); ++away) {
            const double probability = homeGoals[home] * awayGoals[away];
            scorelines.push_back({static_cast<int>(home), static_cast<int>(away), probability});

            if (home > away) {
                result.homeWin += probability;
            } else if (home == away) {
                result.draw += probability;
            } else {
                result.awayWin += probability;
            }
        }
    }

    std::sort(scorelines.begin(), scorelines.end(), [](const ScorelineProbability& left,
                                                       const ScorelineProbability& right) {
        if (left.probability != right.probability) {
            return left.probability > right.probability;
        }
        if (left.homeGoals != right.homeGoals) {
            return left.homeGoals < right.homeGoals;
        }
        return left.awayGoals < right.awayGoals;
    });

    const std::size_t resultCount = std::min(scorelineCount, scorelines.size());
    result.likelyScorelines.assign(scorelines.begin(), scorelines.begin() + resultCount);
    return result;
}
