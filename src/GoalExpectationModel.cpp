#include "GoalExpectationModel.h"

#include <stdexcept>
#include <vector>

namespace {

constexpr double priorMatches = 5.0;

const Team& findTeam(const std::vector<Team>& teams, const std::string& name) {
    for (const Team& team : teams) {
        if (team.getName() == name) {
            return team;
        }
    }

    throw std::invalid_argument("Team not found");
}

double smoothedStrength(int goals,
                        int matches,
                        double leagueAverage,
                        double priorMatchCount) {
    const double smoothedRate =
        (static_cast<double>(goals) + priorMatchCount * leagueAverage) /
        (static_cast<double>(matches) + priorMatchCount);
    return smoothedRate / leagueAverage;
}

} // namespace

ExpectedGoals GoalExpectationModel::predict(const League& league,
                                            const std::string& homeTeamName,
                                            const std::string& awayTeamName,
                                            std::int64_t asOfTime) {
    if (homeTeamName == awayTeamName) {
        throw std::invalid_argument("A team cannot play against itself");
    }

    const std::vector<Team> standings = league.getStandings(asOfTime);
    const Team& homeTeam = findTeam(standings, homeTeamName);
    const Team& awayTeam = findTeam(standings, awayTeamName);

    int totalHomeMatches = 0;
    int totalAwayMatches = 0;
    int totalHomeGoals = 0;
    int totalAwayGoals = 0;
    for (const Team& team : standings) {
        totalHomeMatches += team.getHomePlayed();
        totalAwayMatches += team.getAwayPlayed();
        totalHomeGoals += team.getHomeGoalsFor();
        totalAwayGoals += team.getAwayGoalsFor();
    }

    if (totalHomeMatches == 0 || totalAwayMatches == 0) {
        throw std::invalid_argument("At least one available result is required to predict goals");
    }

    const double averageHomeGoals = static_cast<double>(totalHomeGoals) / totalHomeMatches;
    const double averageAwayGoals = static_cast<double>(totalAwayGoals) / totalAwayMatches;

    if (averageHomeGoals == 0.0 || averageAwayGoals == 0.0) {
        throw std::invalid_argument("Available results do not provide a positive league goal average");
    }

    const double homeAttack = smoothedStrength(homeTeam.getHomeGoalsFor(),
                                              homeTeam.getHomePlayed(),
                                              averageHomeGoals,
                                              priorMatches);
    const double awayDefense = smoothedStrength(awayTeam.getAwayGoalsAgainst(),
                                               awayTeam.getAwayPlayed(),
                                               averageHomeGoals,
                                               priorMatches);
    const double awayAttack = smoothedStrength(awayTeam.getAwayGoalsFor(),
                                               awayTeam.getAwayPlayed(),
                                               averageAwayGoals,
                                               priorMatches);
    const double homeDefense = smoothedStrength(homeTeam.getHomeGoalsAgainst(),
                                                homeTeam.getHomePlayed(),
                                                averageAwayGoals,
                                                priorMatches);

    return {
        averageHomeGoals * homeAttack * awayDefense,
        averageAwayGoals * awayAttack * homeDefense
    };
}
