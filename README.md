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
Historical analysis, prediction models, and model evaluation remain planned.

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

### Upcoming sessions

13. **Chronological evaluation** — split historical matches by time and report
    log loss and Brier score against a simple baseline.
14. **Prediction website** — build a web interface for selecting upcoming
    matches and displaying home/draw/away probabilities, expected goals,
    likely scorelines, the data cutoff, and backtesting results. The first
    version reads a maintained local fixture file.
15. **External data API** — investigate provider terms and data shape, then add
    an optional importer for upcoming fixtures and current results.

At the start of a session, review the day's goal and concepts. At the end, run
the tests, summarize the design decisions, and commit a few related completed
sessions together when they form a coherent change.

The real historical sample in `data/epl_2024-25_sample.csv` comes from
[OpenFootball's Premier League 2024/25 data](https://github.com/openfootball/football.json/blob/master/2024-25/en.1.json),
dedicated to the public domain under [CC0-1.0](https://github.com/openfootball/football.json/blob/master/LICENSE.md).
The source gives local kickoff date and time but no result publication time, so
the sample keeps `result_available_time` at `0`. Time-filtered analytics omit
those rows until a reliable availability time is supplied.

The baseline predicts expected goals by multiplying the league's home or away
goal average by the relevant team attack and opponent defense strengths. Each
strength blends team rates with five league-average matches, which keeps small
samples closer to the league baseline. The sample dataset's unknown result
availability means the model tests use explicitly timed fixture data until
reliable result availability is available for the historical season.

The outcome model treats home and away goals as independent Poisson variables.
It calculates score probabilities over a range that covers the expected-goal
rate plus a wide tail, then sums those scores into home-win, draw, and away-win
probabilities. It also returns the most likely individual scorelines.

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
    Output --> Evaluation[Chronological evaluation]
```

## Goals

The goal of MatchLab is to build a modular football analysis application
that can later support historical data import, statistical analysis, and
carefully evaluated match predictions.
