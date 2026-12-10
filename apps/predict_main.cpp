#include "CsvMatchReader.h"
#include "GoalExpectationModel.h"
#include "League.h"
#include "PoissonOutcomeModel.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::string jsonEscape(const std::string& value) {
    std::string escaped;
    for (const unsigned char character : value) {
        if (character == '"' || character == '\\') {
            escaped.push_back('\\');
            escaped.push_back(static_cast<char>(character));
        } else if (character >= 0x20) {
            escaped.push_back(static_cast<char>(character));
        }
    }
    return escaped;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 5) {
        std::cerr << "Usage: matchlab_predict <history.csv> <home_team> <away_team> <kickoff_unix>\n";
        return 2;
    }

    try {
        const std::string homeTeam = argv[2];
        const std::string awayTeam = argv[3];
        std::size_t parsedCharacters = 0;
        const std::int64_t kickoff = std::stoll(argv[4], &parsedCharacters);
        if (parsedCharacters != std::string(argv[4]).size()) {
            throw std::invalid_argument("Kickoff timestamp must be an integer");
        }
        if (kickoff <= 1) {
            throw std::invalid_argument("Kickoff timestamp must be positive");
        }

        std::ifstream input(argv[1]);
        if (!input) {
            throw std::runtime_error("Could not open historical CSV");
        }
        const std::vector<Match> matches = CsvMatchReader::read(input);
        std::set<std::string> teams;
        for (const Match& match : matches) {
            teams.insert(match.getHomeTeam());
            teams.insert(match.getAwayTeam());
        }
        League league;
        for (const std::string& team : teams) {
            league.addTeam(team);
        }
        league.addMatches(matches);

        const std::int64_t asOf = kickoff - 1;
        const ExpectedGoals expected =
            GoalExpectationModel::predict(league, homeTeam, awayTeam, asOf);
        const OutcomeProbabilities probabilities = PoissonOutcomeModel::predict(expected, 5);
        std::int64_t latestAvailable = 0;
        for (const Match& match : matches) {
            if (match.getResultAvailableTime() <= asOf) {
                latestAvailable = std::max(latestAvailable, match.getResultAvailableTime());
            }
        }

        std::cout << std::fixed << std::setprecision(6)
                  << "{\"home_team\":\"" << jsonEscape(homeTeam)
                  << "\",\"away_team\":\"" << jsonEscape(awayTeam)
                  << "\",\"as_of\":" << asOf
                  << ",\"latest_result_available\":" << latestAvailable
                  << ",\"expected_goals\":{\"home\":" << expected.home
                  << ",\"away\":" << expected.away << "}"
                  << ",\"probabilities\":{\"home_win\":" << probabilities.homeWin
                  << ",\"draw\":" << probabilities.draw
                  << ",\"away_win\":" << probabilities.awayWin << "}"
                  << ",\"likely_scorelines\":[";
        for (std::size_t i = 0; i < probabilities.likelyScorelines.size(); ++i) {
            const ScorelineProbability& scoreline = probabilities.likelyScorelines[i];
            if (i != 0) std::cout << ',';
            std::cout << "{\"home\":" << scoreline.homeGoals
                      << ",\"away\":" << scoreline.awayGoals
                      << ",\"probability\":" << scoreline.probability << '}';
        }
        std::cout << "]}\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
