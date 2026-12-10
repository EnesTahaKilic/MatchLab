#include "ChronologicalEvaluator.h"

#include "GoalExpectationModel.h"
#include "League.h"
#include "PoissonOutcomeModel.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <tuple>

namespace {

constexpr double probabilityFloor = 1e-15;

void addScore(EvaluationMetrics& metrics,
              const OutcomeProbabilities& probabilities,
              const Match& actual) {
    const double observed[] = {
        actual.getHomeGoals() > actual.getAwayGoals() ? 1.0 : 0.0,
        actual.getHomeGoals() == actual.getAwayGoals() ? 1.0 : 0.0,
        actual.getHomeGoals() < actual.getAwayGoals() ? 1.0 : 0.0,
    };
    const double predicted[] = {
        probabilities.homeWin, probabilities.draw, probabilities.awayWin,
    };
    const double values[] = {observed[0], observed[1], observed[2]};
    double squaredError = 0.0;
    for (std::size_t i = 0; i < 3; ++i) {
        const double p = std::clamp(predicted[i], probabilityFloor, 1.0);
        if (values[i] == 1.0) {
            metrics.logLoss -= std::log(p);
        }
        const double difference = predicted[i] - values[i];
        squaredError += difference * difference;
    }
    metrics.brierScore += squaredError;
    ++metrics.evaluatedMatches;
}

void averageMetrics(EvaluationMetrics& metrics) {
    if (metrics.evaluatedMatches == 0) {
        throw std::invalid_argument("No test matches had sufficient prior results to evaluate");
    }
    const double count = static_cast<double>(metrics.evaluatedMatches);
    metrics.logLoss /= count;
    metrics.brierScore /= count;
}

} // namespace

ChronologicalEvaluation ChronologicalEvaluator::evaluate(const std::vector<Match>& matches,
                                                          double testFraction) {
    if (matches.size() < 2) {
        throw std::invalid_argument("At least two matches are required for chronological evaluation");
    }
    if (!std::isfinite(testFraction) || testFraction <= 0.0 || testFraction >= 1.0) {
        throw std::invalid_argument("Test fraction must be greater than 0 and less than 1");
    }

    std::vector<Match> ordered = matches;
    for (const Match& match : ordered) {
        if (match.getKickoffTime() <= 0 || match.getResultAvailableTime() <= 0) {
            throw std::invalid_argument("Evaluation requires positive kickoff and result-availability times");
        }
        if (match.getResultAvailableTime() <= match.getKickoffTime()) {
            throw std::invalid_argument("A result must become available after its match kickoff");
        }
    }
    std::sort(ordered.begin(), ordered.end(), [](const Match& left, const Match& right) {
        return std::make_tuple(left.getKickoffTime(), left.getHomeTeam(), left.getAwayTeam()) <
               std::make_tuple(right.getKickoffTime(), right.getHomeTeam(), right.getAwayTeam());
    });

    std::set<std::string> teamNames;
    for (const Match& match : ordered) {
        teamNames.insert(match.getHomeTeam());
        teamNames.insert(match.getAwayTeam());
    }
    League league;
    for (const std::string& name : teamNames) {
        league.addTeam(name);
    }
    league.addMatches(ordered);

    const std::size_t testCount = std::max<std::size_t>(
        1, static_cast<std::size_t>(std::ceil(ordered.size() * testFraction)));
    const std::size_t testStart = ordered.size() - testCount;
    ChronologicalEvaluation result;
    result.trainingCandidates = testStart;
    result.testCandidates = testCount;

    for (std::size_t i = testStart; i < ordered.size(); ++i) {
        const Match& actual = ordered[i];
        // Integer Unix seconds make kickoff - 1 a strict pre-kickoff cutoff.
        const std::int64_t asOf = actual.getKickoffTime() - 1;
        try {
            const ExpectedGoals expected = GoalExpectationModel::predict(
                league, actual.getHomeTeam(), actual.getAwayTeam(), asOf);
            const OutcomeProbabilities modelProbabilities = PoissonOutcomeModel::predict(expected);

            const std::vector<Team> standings = league.getStandings(asOf);
            int homeGoals = 0;
            int awayGoals = 0;
            int homeMatches = 0;
            int awayMatches = 0;
            for (const Team& team : standings) {
                homeGoals += team.getHomeGoalsFor();
                awayGoals += team.getAwayGoalsFor();
                homeMatches += team.getHomePlayed();
                awayMatches += team.getAwayPlayed();
            }
            if (homeMatches == 0 || awayMatches == 0) {
                throw std::invalid_argument("Insufficient prior matches for league-average baseline");
            }
            const ExpectedGoals leagueAverage{
                static_cast<double>(homeGoals) / homeMatches,
                static_cast<double>(awayGoals) / awayMatches,
            };
            const OutcomeProbabilities baselineProbabilities =
                PoissonOutcomeModel::predict(leagueAverage);
            addScore(result.poissonModel, modelProbabilities, actual);
            addScore(result.leagueAverageBaseline, baselineProbabilities, actual);
        } catch (const std::invalid_argument&) {
            // Early fixtures may not yet have enough prior results for either model.
        }
    }

    // The two models must be scored on exactly the same fixtures.
    if (result.poissonModel.evaluatedMatches != result.leagueAverageBaseline.evaluatedMatches) {
        throw std::logic_error("Evaluation models were not scored on the same matches");
    }
    averageMetrics(result.poissonModel);
    averageMetrics(result.leagueAverageBaseline);
    return result;
}
