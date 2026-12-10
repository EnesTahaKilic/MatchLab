#include "League.h"
#include "Match.h"
#include "CsvMatchReader.h"
#include "GoalExpectationModel.h"
#include "PoissonOutcomeModel.h"
#include "ChronologicalEvaluator.h"

#include <sstream>
#include <stdexcept>
#include <string>
#include <fstream>
#include <set>
#include <cmath>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void standingsFollowTieBreakRules() {
    League league;
    league.addTeam("Zulu");
    league.addTeam("Bravo");
    league.addTeam("Alpha");
    league.addTeam("Charlie");

    league.addMatch("Zulu", "Alpha", 2, 0);
    league.addMatch("Bravo", "Charlie", 1, 0);
    league.addMatch("Zulu", "Bravo", 1, 0);
    league.addMatch("Alpha", "Charlie", 2, 1);
    league.addMatch("Zulu", "Charlie", 1, 0);
    league.addMatch("Bravo", "Alpha", 2, 1);

    const auto standings = league.getStandings();
    require(standings.size() == 4, "Standings should include every team");
    require(standings[0].getName() == "Zulu", "Points should rank first");
    require(standings[1].getName() == "Bravo", "Goal difference should break a points tie");
    require(standings[2].getName() == "Alpha", "Goals scored should break a goal difference tie");
    require(standings[3].getName() == "Charlie", "Remaining tie should use team name");
}

void rejectedMatchDoesNotChangeStandings() {
    League league;
    league.addTeam("Home");
    league.addTeam("Away");
    league.addMatch("Home", "Away", 1, 0);

    const auto before = league.getStandings();
    try {
        league.addMatch("Home", "Unknown", 2, 0);
        throw std::runtime_error("Unknown team should be rejected");
    } catch (const std::invalid_argument&) {
    }

    const auto after = league.getStandings();
    require(after.size() == before.size(), "Rejected match must preserve teams");
    for (std::size_t i = 0; i < before.size(); ++i) {
        require(after[i].getName() == before[i].getName(), "Rejected match changed standings order");
        require(after[i].getPlayed() == before[i].getPlayed(), "Rejected match changed played count");
        require(after[i].getPoints() == before[i].getPoints(), "Rejected match changed points");
    }
}

void matchStoresKickoffTime() {
    Match legacyMatch("Home", "Away", 1, 0);
    Match datedMatch("Home", "Away", 1, 0, 1790000000);
    Match observedMatch("Home", "Away", 1, 0, 1790000000, 1790007200);

    require(legacyMatch.getKickoffTime() == 0, "Existing constructor calls should retain the default kickoff");
    require(datedMatch.getKickoffTime() == 1790000000, "Match should retain its kickoff timestamp");
    require(observedMatch.getResultAvailableTime() == 1790007200,
            "Match should retain when its result became available");
}

void teamStatisticsCoverWinsDrawsAndLosses() {
    Team team("Rovers");
    team.recordMatch(3, 1);
    team.recordMatch(2, 2);
    team.recordMatch(0, 1);

    require(team.getPlayed() == 3, "Team should count all recorded matches");
    require(team.getWins() == 1, "Team should count its win");
    require(team.getDraws() == 1, "Team should count its draw");
    require(team.getLosses() == 1, "Team should count its loss");
    require(team.getGoalsFor() == 5, "Team should total goals scored");
    require(team.getGoalsAgainst() == 4, "Team should total goals conceded");
    require(team.getGoalDifference() == 1, "Team should calculate goal difference");
    require(team.getPoints() == 4, "Team should award three points for a win and one for a draw");
}

void invalidTeamAndResultInputsAreRejected() {
    bool emptyNameRejected = false;
    try {
        Team team("");
    } catch (const std::invalid_argument&) {
        emptyNameRejected = true;
    }
    require(emptyNameRejected, "Empty team names should be rejected");

    Team team("Rovers");
    bool negativeScoreRejected = false;
    try {
        team.recordMatch(-1, 0);
    } catch (const std::invalid_argument&) {
        negativeScoreRejected = true;
    }
    require(negativeScoreRejected, "Negative goals should be rejected");
    require(team.getPlayed() == 0, "Rejected score should not change team statistics");
}

void leagueRejectsInvalidTeamRegistration() {
    League league;
    league.addTeam("Rovers");

    bool duplicateRejected = false;
    try {
        league.addTeam("Rovers");
    } catch (const std::invalid_argument&) {
        duplicateRejected = true;
    }
    require(duplicateRejected, "Duplicate team names should be rejected");

    bool emptyNameRejected = false;
    try {
        league.addTeam("");
    } catch (const std::invalid_argument&) {
        emptyNameRejected = true;
    }
    require(emptyNameRejected, "Empty team names should be rejected by the league");
}

void csvReaderLoadsMatchAndTimestamps() {
    std::istringstream csv(
        "home_team,away_team,home_goals,away_goals,kickoff_time,result_available_time\n"
        "Rovers,City,2,1,1790000000,1790007200\n");

    const auto matches = CsvMatchReader::read(csv);
    require(matches.size() == 1, "CSV reader should load one match");
    require(matches[0].getHomeTeam() == "Rovers", "CSV reader should preserve the home team");
    require(matches[0].getAwayTeam() == "City", "CSV reader should preserve the away team");
    require(matches[0].getHomeGoals() == 2 && matches[0].getAwayGoals() == 1,
            "CSV reader should parse the score");
    require(matches[0].getKickoffTime() == 1790000000, "CSV reader should parse kickoff time");
    require(matches[0].getResultAvailableTime() == 1790007200,
            "CSV reader should parse result availability time");
}

void csvReaderHandlesWindowsLineEndingsAndWhitespace() {
    std::istringstream csv(
        "home_team,away_team,home_goals,away_goals,kickoff_time,result_available_time\r\n"
        " Rovers , City , 2 , 1 , 1790000000 , 1790007200 \r\n");

    const auto matches = CsvMatchReader::read(csv);
    require(matches.size() == 1, "CSV reader should handle Windows line endings");
    require(matches[0].getHomeTeam() == "Rovers" && matches[0].getAwayTeam() == "City",
            "CSV reader should trim surrounding whitespace");
}

void csvReaderParsesQuotedFields() {
    std::istringstream csv(
        "home_team,away_team,home_goals,away_goals,kickoff_time,result_available_time\n"
        "\"River Plate, Reserves\",\"The \"\"Reds\"\"\",1,0,1790000000,1790007200\n");

    const auto matches = CsvMatchReader::read(csv);
    require(matches.size() == 1, "CSV reader should parse a quoted row");
    require(matches[0].getHomeTeam() == "River Plate, Reserves",
            "CSV reader should keep commas inside quoted team names");
    require(matches[0].getAwayTeam() == "The \"Reds\"",
            "CSV reader should decode escaped quotes");
}

void csvReaderRejectsMalformedQuotes() {
    const std::string header =
        "home_team,away_team,home_goals,away_goals,kickoff_time,result_available_time\n";
    const std::string badRows[] = {
        "\"Unclosed,City,1,0,1790000000,1790007200\n",
        "Rovers\" FC,City,1,0,1790000000,1790007200\n",
        "\"Rovers\" FC,City,1,0,1790000000,1790007200\n"
    };

    for (const std::string& row : badRows) {
        std::istringstream csv(header + row);
        bool rejected = false;
        try {
            CsvMatchReader::read(csv);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        require(rejected, "CSV reader should reject malformed quoted fields");
    }
}

void csvReaderLoadsRepositorySampleFile() {
    const std::string path = std::string(MATCHLAB_SOURCE_DIR) + "/data/matches.csv";
    std::ifstream csv(path);
    require(static_cast<bool>(csv), "Sample CSV file should be available");

    const auto matches = CsvMatchReader::read(csv);
    require(matches.size() == 2, "Sample CSV should contain two matches");
    require(matches[0].getHomeTeam() == "River Plate", "Sample CSV should retain team names");
    require(matches[1].getHomeGoals() == 0 && matches[1].getAwayGoals() == 0,
            "Sample CSV should retain a drawn result");
}

void fullSeasonDatasetCanBeEvaluatedChronologically() {
    const std::string path = std::string(MATCHLAB_SOURCE_DIR) + "/data/epl_2024-25.csv";
    std::ifstream csv(path);
    require(static_cast<bool>(csv), "Full season CSV should be available");
    const auto matches = CsvMatchReader::read(csv);
    require(matches.size() == 380, "Full season CSV should contain all 380 matches");
    for (const Match& match : matches) {
        require(match.getKickoffTime() > 0, "Full season should include kickoff timestamps");
        require(match.getResultAvailableTime() > match.getKickoffTime(),
                "Proxy result availability must follow kickoff");
    }

    const ChronologicalEvaluation evaluation = ChronologicalEvaluator::evaluate(matches);
    require(evaluation.trainingCandidates == 304 && evaluation.testCandidates == 76,
            "Default evaluation should reserve the final 20 percent chronologically");
    require(evaluation.poissonModel.evaluatedMatches == 76 &&
                evaluation.leagueAverageBaseline.evaluatedMatches == 76,
            "Both models should be scored on the same 76 holdout matches");
    require(std::isfinite(evaluation.poissonModel.logLoss) &&
                std::isfinite(evaluation.poissonModel.brierScore) &&
                std::isfinite(evaluation.leagueAverageBaseline.logLoss) &&
                std::isfinite(evaluation.leagueAverageBaseline.brierScore),
            "Evaluation metrics should be finite");
}

void leagueImportsMatchesAndPreservesTimestamps() {
    League league;
    league.addTeam("River Plate");
    league.addTeam("San Lorenzo");

    std::istringstream csv(
        "home_team,away_team,home_goals,away_goals,kickoff_time,result_available_time\n"
        "River Plate,San Lorenzo,2,1,1790000000,1790007200\n");
    const auto matches = CsvMatchReader::read(csv);
    league.addMatches(matches);

    const auto storedMatches = league.getMatches();
    require(storedMatches.size() == 1, "League should store the imported match");
    require(storedMatches[0].getKickoffTime() == 1790000000,
            "League should preserve the imported kickoff timestamp");
    require(storedMatches[0].getResultAvailableTime() == 1790007200,
            "League should preserve result availability");

    const auto standings = league.getStandings();
    require(standings[0].getPoints() == 3, "League import should update standings");
}

void leagueMatchImportIsAtomicOnUnknownTeam() {
    League league;
    league.addTeam("Rovers");
    league.addTeam("City");
    league.addMatch("Rovers", "City", 1, 0);
    const auto beforeStandings = league.getStandings();
    const auto beforeMatches = league.getMatches();

    const std::vector<Match> imported = {
        Match("Rovers", "City", 0, 1, 1790000000, 1790003600),
        Match("Rovers", "Unknown", 2, 0, 1790007200, 1790010800)
    };

    bool rejected = false;
    try {
        league.addMatches(imported);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "Import should reject matches with an unknown team");

    const auto afterStandings = league.getStandings();
    const auto afterMatches = league.getMatches();
    require(afterMatches.size() == beforeMatches.size(), "Failed import should add no match rows");
    require(afterStandings[0].getPoints() == beforeStandings[0].getPoints(),
            "Failed import should leave standings unchanged");
    require(afterStandings[1].getPoints() == beforeStandings[1].getPoints(),
            "Failed import should leave every team's points unchanged");
}

void standingsUseOnlyResultsAvailableByTimestamp() {
    League league;
    league.addTeam("Home");
    league.addTeam("Away");
    league.addTeam("Third");

    const std::vector<Match> matches = {
        Match("Home", "Away", 2, 0, 10, 100),
        Match("Away", "Third", 1, 1, 110, 200),
        Match("Third", "Home", 3, 0, 210, 300),
        Match("Home", "Third", 5, 0)
    };
    league.addMatches(matches);

    const auto beforeFirstResult = league.getStandings(99);
    require(beforeFirstResult[0].getPlayed() == 0,
            "No result should be counted before the first availability time");

    const auto atFirstResult = league.getStandings(100);
    require(atFirstResult[0].getName() == "Home" && atFirstResult[0].getPoints() == 3,
            "A result should be counted at its exact availability time");
    require(atFirstResult[1].getPlayed() == 0,
            "Later results and results without an availability timestamp should be excluded");

    const auto beforeSecondResult = league.getStandings(199);
    require(beforeSecondResult[1].getPlayed() == 0,
            "A result should not be counted before it becomes available");

    const auto atSecondResult = league.getStandings(200);
    require(atSecondResult[1].getPlayed() == 1,
            "The result should be counted at the inclusive cutoff");

    const auto currentStandings = league.getStandings();
    require(currentStandings[0].getPlayed() == 3,
            "The existing standings query should continue to include all recorded matches");
}

void standingsRejectNegativeTimestamp() {
    League league;
    bool rejected = false;
    try {
        league.getStandings(-1);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "Negative as-of timestamps should be rejected");
}

void leagueTracksHomeAndAwayPerformanceSeparately() {
    League league;
    league.addTeam("Home");
    league.addTeam("Away");
    league.addMatch("Home", "Away", 2, 1, 10, 20);
    league.addMatch("Away", "Home", 0, 0, 30, 40);

    const auto standings = league.getStandings();
    const Team& home = standings[0].getName() == "Home" ? standings[0] : standings[1];
    const Team& away = standings[0].getName() == "Away" ? standings[0] : standings[1];

    require(home.getHomePlayed() == 1 && home.getAwayPlayed() == 1,
            "League should separate a team's home and away match counts");
    require(home.getHomeGoalsFor() == 2 && home.getHomeGoalsAgainst() == 1,
            "League should track goals in the home role");
    require(home.getAwayGoalsFor() == 0 && home.getAwayGoalsAgainst() == 0,
            "League should track goals in the away role");
    require(away.getHomeGoalsFor() == 0 && away.getAwayGoalsFor() == 1,
            "League should assign each score to the correct venue role");

    const auto historical = league.getStandings(40);
    const Team& historicalHome = historical[0].getName() == "Home" ? historical[0] : historical[1];
    require(historicalHome.getHomePlayed() == 1 && historicalHome.getAwayPlayed() == 1,
            "Historical standings should also preserve venue-specific counts");
}

void recentFormUsesChronologicalAvailableResults() {
    League league;
    league.addTeam("Home");
    league.addTeam("Away");
    league.addTeam("Other");

    const std::vector<Match> matches = {
        Match("Home", "Away", 0, 1, 250, 300),
        Match("Home", "Away", 2, 0, 50, 100),
        Match("Other", "Home", 0, 1, 150, 200),
        Match("Away", "Home", 1, 1, 260, 300),
        Match("Home", "Other", 3, 0, 350, 400),
        Match("Other", "Home", 4, 0, 450, 500),
        Match("Home", "Other", 9, 0)
    };
    league.addMatches(matches);

    const TeamForm form = league.getRecentForm("Home", 2, 400);
    require(form.played == 3,
            "Recent form should extend past the requested limit when results tie at the cutoff");
    require(form.wins == 1 && form.draws == 1 && form.losses == 1,
            "Recent form should classify outcomes from the team's perspective");
    require(form.points == 4, "Recent form should total three points per win and one per draw");
    require(form.goalsFor == 4 && form.goalsAgainst == 2,
            "Recent form should total goals from the team's perspective");
    require(form.results[0] == MatchOutcome::Loss && form.results[1] == MatchOutcome::Draw &&
                form.results[2] == MatchOutcome::Win,
            "Recent form results should be returned from oldest to newest");

    const TeamForm beforeLastResult = league.getRecentForm("Home", 2, 350);
    require(beforeLastResult.played == 2,
            "Recent form should exclude results that were not yet available");
}

void recentFormRejectsInvalidQueries() {
    League league;
    league.addTeam("Home");

    bool zeroLimitRejected = false;
    try {
        league.getRecentForm("Home", 0, 100);
    } catch (const std::invalid_argument&) {
        zeroLimitRejected = true;
    }
    require(zeroLimitRejected, "Recent form should reject a zero match limit");

    bool unknownTeamRejected = false;
    try {
        league.getRecentForm("Unknown", 3, 100);
    } catch (const std::invalid_argument&) {
        unknownTeamRejected = true;
    }
    require(unknownTeamRejected, "Recent form should reject an unknown team");
}

void historicalSampleImportsAllRowsWithoutInventingAvailability() {
    const std::string path = std::string(MATCHLAB_SOURCE_DIR) + "/data/epl_2024-25_sample.csv";
    std::ifstream csv(path);
    require(static_cast<bool>(csv), "Historical CSV sample should be available");

    const auto matches = CsvMatchReader::read(csv);
    require(matches.size() == 10, "Historical sample should contain ten source matches");

    League league;
    std::set<std::string> teamNames;
    for (const Match& match : matches) {
        teamNames.insert(match.getHomeTeam());
        teamNames.insert(match.getAwayTeam());
        require(match.getKickoffTime() > 0, "Historical sample should include kickoff timestamps");
        require(match.getResultAvailableTime() == 0,
                "Historical sample should not invent result availability timestamps");
    }
    for (const std::string& teamName : teamNames) {
        league.addTeam(teamName);
    }
    league.addMatches(matches);

    require(league.getMatches().size() == 10, "League should import every historical sample row");
    const auto timeAwareStandings = league.getStandings(2000000000);
    for (const Team& team : timeAwareStandings) {
        require(team.getPlayed() == 0,
                "Unknown result availability should exclude sample rows from historical standings");
    }
}

void goalExpectationModelUsesOnlyPriorAvailableResults() {
    League league;
    league.addTeam("Home");
    league.addTeam("Away");
    league.addTeam("Other");
    league.addMatches({
        Match("Home", "Away", 2, 1, 10, 20),
        Match("Away", "Home", 0, 3, 30, 40),
        Match("Home", "Other", 8, 0, 50, 200)
    });

    const ExpectedGoals prediction = GoalExpectationModel::predict(league, "Home", "Away", 100);
    require(std::abs(prediction.home - (49.0 / 36.0)) < 0.000001,
            "Home expected goals should use smoothed home attack and away defense");
    require(std::abs(prediction.away - (121.0 / 72.0)) < 0.000001,
            "Away expected goals should use smoothed away attack and home defense");

    League withoutFutureResult;
    withoutFutureResult.addTeam("Home");
    withoutFutureResult.addTeam("Away");
    withoutFutureResult.addTeam("Other");
    withoutFutureResult.addMatches({
        Match("Home", "Away", 2, 1, 10, 20),
        Match("Away", "Home", 0, 3, 30, 40)
    });
    const ExpectedGoals baseline =
        GoalExpectationModel::predict(withoutFutureResult, "Home", "Away", 100);

    require(std::abs(prediction.home - baseline.home) < 0.000001 &&
                std::abs(prediction.away - baseline.away) < 0.000001,
            "A result that becomes available later must not change an earlier prediction");
}

void goalExpectationModelValidatesItsInputs() {
    League league;
    league.addTeam("Home");
    league.addTeam("Away");

    bool missingHistoryRejected = false;
    try {
        GoalExpectationModel::predict(league, "Home", "Away", 100);
    } catch (const std::invalid_argument&) {
        missingHistoryRejected = true;
    }
    require(missingHistoryRejected, "Goal model should require available historical results");

    bool sameTeamRejected = false;
    try {
        GoalExpectationModel::predict(league, "Home", "Home", 100);
    } catch (const std::invalid_argument&) {
        sameTeamRejected = true;
    }
    require(sameTeamRejected, "Goal model should reject a team playing itself");
}

void poissonModelProducesNormalizedOutcomesAndScorelines() {
    const OutcomeProbabilities outcomes = PoissonOutcomeModel::predict({1.5, 1.0});
    const double total = outcomes.homeWin + outcomes.draw + outcomes.awayWin;

    require(std::abs(total - 1.0) < 0.000001,
            "Home, draw, and away probabilities should sum to one");
    require(outcomes.homeWin > 0.0 && outcomes.draw > 0.0 && outcomes.awayWin > 0.0,
            "Poisson model should assign probability to every match outcome");
    require(outcomes.likelyScorelines.size() == 3,
            "Poisson model should return the requested number of likely scorelines");
    require(outcomes.likelyScorelines[0].probability >= outcomes.likelyScorelines[1].probability &&
                outcomes.likelyScorelines[1].probability >= outcomes.likelyScorelines[2].probability,
            "Likely scorelines should be ordered by probability");
}

void poissonModelRejectsInvalidExpectedGoals() {
    const ExpectedGoals invalidValues[] = {{-1.0, 1.0}, {1.0, 21.0}};
    for (const ExpectedGoals& expectedGoals : invalidValues) {
        bool rejected = false;
        try {
            PoissonOutcomeModel::predict(expectedGoals);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        require(rejected, "Poisson model should reject invalid expected goals");
    }

    bool zeroScorelinesRejected = false;
    try {
        PoissonOutcomeModel::predict({1.0, 1.0}, 0);
    } catch (const std::invalid_argument&) {
        zeroScorelinesRejected = true;
    }
    require(zeroScorelinesRejected, "Poisson model should require at least one scoreline");
}

void csvReaderRejectsMalformedInput() {
    std::istringstream badHeader("home,away,score\n");
    bool headerRejected = false;
    try {
        CsvMatchReader::read(badHeader);
    } catch (const std::invalid_argument&) {
        headerRejected = true;
    }
    require(headerRejected, "CSV reader should reject an unexpected header");

    std::istringstream badRow(
        "home_team,away_team,home_goals,away_goals,kickoff_time,result_available_time\n"
        "Rovers,City,two,1,1790000000,1790007200\n");
    bool rowRejected = false;
    try {
        CsvMatchReader::read(badRow);
    } catch (const std::invalid_argument&) {
        rowRejected = true;
    }
    require(rowRejected, "CSV reader should reject nonnumeric goal values");
}

} // namespace

int main() {
    standingsFollowTieBreakRules();
    rejectedMatchDoesNotChangeStandings();
    matchStoresKickoffTime();
    teamStatisticsCoverWinsDrawsAndLosses();
    invalidTeamAndResultInputsAreRejected();
    leagueRejectsInvalidTeamRegistration();
    csvReaderLoadsMatchAndTimestamps();
    csvReaderHandlesWindowsLineEndingsAndWhitespace();
    csvReaderParsesQuotedFields();
    csvReaderRejectsMalformedQuotes();
    csvReaderRejectsMalformedInput();
    csvReaderLoadsRepositorySampleFile();
    fullSeasonDatasetCanBeEvaluatedChronologically();
    leagueImportsMatchesAndPreservesTimestamps();
    leagueMatchImportIsAtomicOnUnknownTeam();
    standingsUseOnlyResultsAvailableByTimestamp();
    standingsRejectNegativeTimestamp();
    leagueTracksHomeAndAwayPerformanceSeparately();
    recentFormUsesChronologicalAvailableResults();
    recentFormRejectsInvalidQueries();
    historicalSampleImportsAllRowsWithoutInventingAvailability();
    goalExpectationModelUsesOnlyPriorAvailableResults();
    goalExpectationModelValidatesItsInputs();
    poissonModelProducesNormalizedOutcomesAndScorelines();
    poissonModelRejectsInvalidExpectedGoals();
}
