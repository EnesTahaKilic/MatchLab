# MatchLab

A C++17 football analytics project for recording match results, managing
teams, and calculating league standings.

## Features

- Match results with optional kickoff and result availability timestamps
- Team statistics for wins, draws, losses, and goals
- League standings sorted by points, goal difference, goals scored, then name
- Automated tests for standings and invalid match handling
- CSV import for completed match results
- Time-aware expected-goals baseline with shrinkage toward league averages
- Independent Poisson outcome probabilities and likely scorelines
- Chronological backtest with log loss and Brier score against a league baseline
- Local Turkish web interface for maintaining fixtures and viewing predictions

## Technologies

- C++17
- CMake
- Git
- GitHub

## Build and test

Requirements: CMake 3.20 or newer and a C++17 compiler.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

If CMake is unavailable, the core tests can be compiled directly with a
C++17 compiler from the project root:

```sh
c++ -std=c++17 -Wall -Wextra -Wpedantic -I include \
    src/Match.cpp src/Team.cpp src/League.cpp tests/LeagueTests.cpp \
    -o matchlab_tests
./matchlab_tests
```

## Project Status

The C++ core and a CSV reader are implemented. The reader expects the
header `home_team,away_team,home_goals,away_goals,kickoff_time,result_available_time`,
with kickoff and result availability expressed as Unix timestamps in seconds.
Team names may be quoted when they contain commas. A quote inside a quoted
name is written twice, for example `"The ""Reds"""`. Each non-empty data row
must contain exactly six fields. Invalid headers, scores, timestamps, and
malformed quoted fields cause `std::invalid_argument`, and no partial vector
is returned.
Historical analysis, prediction models, and an initial chronological evaluation
are implemented.

An example input file is available at `data/matches.csv`. The reader returns
`std::vector<Match>` and does not add records to a league automatically. For
example:

```cpp
#include "CsvMatchReader.h"

#include <fstream>

std::ifstream input("data/matches.csv");
const std::vector<Match> matches = CsvMatchReader::read(input);
```

## Learning roadmap

Each day below represents one focused learning session. A session is complete
when its code, tests, and short review are done. The order can change when a
session exposes a prerequisite.

## First usable version

The first version will be a locally runnable website that shows predictions
for upcoming fixtures from a maintained CSV file. It will display home/draw/away
probabilities, expected goals, likely scorelines, the data cutoff, and measured
historical performance. Automatic fixture updates and a live external API are
outside this first version.

Estimated focused work is about **24–36 hours**, with the largest uncertainty
being historical data preparation and the connection between the C++ model and
the web page.

| Work block | Deliverable | Estimate |
| --- | --- | ---: |
| Historical data preparation | A documented season dataset with chronological cutoffs and data-quality checks | 4–6 h |
| Backtesting | Date-ordered holdout evaluation with log loss and Brier score | 4–6 h |
| Baseline review | Compare the Poisson model with a simple reference and correct issues revealed by evaluation | 3–5 h |
| Prediction interface | A small C++ prediction entry point and a local web page showing selected fixtures | 6–9 h |
| Integration and tests | End-to-end fixture-to-prediction checks, invalid-input handling, and repeatable local run steps | 4–6 h |
| GitHub presentation | README cleanup, repository description/topics, architecture diagram, and a real site screenshot | 2–4 h |

The estimates are for focused development time and do not include waiting for
user input, provider access, or long data cleanup. If we add automatic fixture
updates to the first version, estimate another **5–10 hours** after choosing a
provider and checking its terms. A model that beats a reference is an evaluation
result, not a guaranteed outcome.

### Completed sessions

1. **C++ core and league table** — Match, Team, League, validation, statistics,
   standings, and initial tests.
2. **Time-aware match data** — kickoff and result availability timestamps.
3. **Testable CMake project** — core library, CTest target, and README build steps.
4. **First CSV reader** — strict six-column input, validation, and sample data.
5. **CSV quoting** — team names can contain commas and escaped quotes; malformed
   quoting is rejected with a line number.
6. **League import** — imported matches preserve both timestamps, update team
   statistics, and are applied atomically when validation fails.
7. **Time-aware standings** — results are included only at or before their
   result availability timestamp; records with timestamp `0` are treated as
   unknown and excluded from historical standings.
8. **Home and away statistics** — team totals now preserve match venue and
   remain correct in both current and time-filtered standings.
9. **Recent form** — form includes only results available by the query time,
   returns outcomes oldest to newest, and keeps all matches tied at its cutoff.
10. **Historical CSV sample** — ten Premier League 2024/25 results were imported
    and checked. Source kickoff times are converted from Europe/London to Unix
    seconds; unknown result availability remains `0`.
11. **Baseline expected goals** — home and away goal expectations use venue-
    specific scoring and conceding rates, a five-match prior, and only results
    available by the prediction timestamp.
12. **Outcome probabilities** — independent Poisson goal distributions produce
    home-win, draw, away-win, and most-likely-scoreline probabilities.
13. **Chronological evaluation** — the full 380-match 2024/25 season is tested
    on its final 20% in kickoff order. The evaluator uses only results available
    strictly before each kickoff and compares the team model with a league
    goal-average baseline. It reports log loss and multiclass Brier score.
14. **Prediction website** — a local Turkish interface saves upcoming fixtures,
    calls the C++ prediction executable, and shows 1X2 probabilities, expected
    goals, likely scores, data cutoff, and backtest results.

### Upcoming sessions

15. **External data API** — investigate provider terms and data shape, then add
    an optional importer for upcoming fixtures and current results.

At the start of a session, review the day's goal and concepts. At the end, run
the tests, summarize the design decisions, and commit a few related completed
sessions together when they form a coherent change.

The full historical season in `data/epl_2024-25.csv` and its source snapshot in
`data/source/openfootball_epl_2024-25.json` come from
[OpenFootball's Premier League 2024/25 data](https://github.com/openfootball/football.json/blob/master/2024-25/en.1.json),
dedicated to the public domain under [CC0-1.0](https://github.com/openfootball/football.json/blob/master/LICENSE.md).
Regenerate the CSV with `python3 scripts/prepare_openfootball_dataset.py`.
Kickoff date and time are converted from Europe/London to Unix seconds. The
source does not provide result publication timestamps, so this dataset uses a
conservative proxy: the next Europe/London local midnight after each match
date. This excludes every result from the same local calendar day as a target
fixture. The timestamp is inferred, not observed, so the backtest is a useful
leakage-aware first check but cannot reproduce the exact historical moment each
result became public. The smaller `data/epl_2024-25_sample.csv` intentionally
retains `0` for unknown availability and is excluded from time-aware analysis.

Run the evaluator from the project root with:

```sh
./build/matchlab_evaluate
```

It sorts fixtures by kickoff, reserves the final 20% as a chronological test
period, and evaluates each fixture using an expanding history of results
available strictly before kickoff. Log loss rewards probability assigned to
the actual outcome; the multiclass Brier score averages squared probability
errors across home win, draw, and away win. Lower is better for both. The
baseline applies the same Poisson calculation to league-wide home and away goal
averages available at that kickoff. On this season, the first run produced:

| Model | Test matches | Log loss | Brier score |
| --- | ---: | ---: | ---: |
| Team-specific Poisson | 76 | 1.0109 | 0.6071 |
| League-average baseline | 76 | 1.0764 | 0.6526 |

These are results from one season and one holdout period using proxy availability
times. They do not establish future accuracy; repeat evaluation across seasons
and calibration checks are still needed.

The baseline predicts expected goals by multiplying the league's home or away
goal average by the relevant team attack and opponent defense strengths. Each
strength blends team rates with five league-average matches, which keeps small
samples closer to the league baseline. The sample dataset's unknown result
availability remains useful for parser examples, while the full season's
documented availability proxy supports the first chronological evaluation.

The outcome model treats home and away goals as independent Poisson variables.
It calculates score probabilities over a range that covers the expected-goal
rate plus a wide tail, then sums those scores into home-win, draw, and away-win
probabilities. It also returns the most likely individual scorelines.

## Local prediction website

Build the C++ programs and start the local site from the project root:

```sh
cmake --build build
python3 scripts/serve_matchlab.py
```

Open `http://127.0.0.1:8000`. Choose teams from the historical season, enter a
future kickoff in Türkiye time, and add the fixture. Fixtures are saved in
`data/fixtures.csv`; selecting one shows expected goals, 1X2 probabilities,
likely scorelines, the prediction cutoff, and the season backtest metrics.
Delete a fixture from its row when it is no longer needed. Stop the server with
Ctrl+C. The web server uses only Python's standard library and stays bound to
localhost by default. Prediction calculations run through the C++17 model.

The current interface uses the 2024/25 Premier League results as its entire
history. It is a usable local prototype for entering fixtures and exploring
model output; team rosters and historical performance are not refreshed, so
predictions for current seasons should be treated as a software demonstration,
not current betting or sports advice.

### Import current Premier League fixtures

The “Güncel fikstürleri internetten getir” button downloads the current season's
JSON from [OpenFootball](https://github.com/openfootball/football.json), a
public-domain CC0 dataset. It needs no account or API key. The importer reads
scheduled matches for the next 28 days, converts kickoff times from
Europe/London to Unix seconds, preserves existing local fixtures, and adds only
new matches. The source is community maintained, so its updates may lag schedule
changes.

It skips teams absent from the 2024/25 training data because the model cannot
yet estimate them. A current fixture list does not make the predictions current:
MatchLab still needs recent match results for newly promoted/current teams.

## Architecture

```mermaid
flowchart LR
    CSV[Historical CSV] --> Reader[CsvMatchReader]
    Reader --> Matches[Match records]
    Matches --> League[League]
    League --> Filter[Results available by prediction time]
    Filter --> Form[Standings and recent form]
    Form --> Goals[GoalExpectationModel]
    Goals --> Expected[Home and away expected goals]
    Expected --> Poisson[PoissonOutcomeModel]
    Poisson --> Output[Outcome probabilities and likely scorelines]
    Output --> Evaluation[Chronological evaluator]
    Evaluation --> Metrics[Log loss and Brier score]
    Baseline[League-average reference] --> Evaluation
    Fixtures[Local fixtures CSV] --> Web[Python localhost server]
    Web --> PredictCLI[C++ prediction executable]
    Reader --> PredictCLI
    PredictCLI --> Goals
    PredictCLI --> Poisson
    Output --> Web
```

## Goals

The goal of MatchLab is to build a modular football analysis application
that can later support historical data import, statistical analysis, and
carefully evaluated match predictions.
