#!/usr/bin/env python3
"""Convert the bundled OpenFootball season JSON into MatchLab's CSV format.

The source does not publish result-availability timestamps. For historical
evaluation this script uses a conservative proxy: the next Europe/London
local midnight after the match date. This is inferred, not observed data.
"""

import csv
import json
from datetime import date, datetime, time, timedelta
from pathlib import Path
from zoneinfo import ZoneInfo


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "data/source/openfootball_epl_2024-25.json"
OUTPUT = ROOT / "data/epl_2024-25.csv"
LONDON = ZoneInfo("Europe/London")


def convert_match(match):
    match_date = date.fromisoformat(match["date"])
    hour, minute = (int(part) for part in match["time"].split(":"))
    kickoff = datetime.combine(match_date, time(hour, minute), LONDON)
    available = datetime.combine(match_date + timedelta(days=1), time.min, LONDON)
    home_goals, away_goals = match["score"]["ft"]
    return [
        match["team1"],
        match["team2"],
        home_goals,
        away_goals,
        int(kickoff.timestamp()),
        int(available.timestamp()),
    ]


def main():
    season = json.loads(SOURCE.read_text(encoding="utf-8"))
    matches = season["matches"]
    if len(matches) != 380:
        raise ValueError(f"Expected 380 Premier League matches, found {len(matches)}")

    rows = [convert_match(match) for match in matches]
    if any(row[5] <= row[4] for row in rows):
        raise ValueError("Every result availability proxy must be after kickoff")

    with OUTPUT.open("w", encoding="utf-8", newline="") as csv_file:
        writer = csv.writer(csv_file)
        writer.writerow([
            "home_team", "away_team", "home_goals", "away_goals",
            "kickoff_time", "result_available_time",
        ])
        writer.writerows(rows)
    print(f"Wrote {len(rows)} matches to {OUTPUT.relative_to(ROOT)}")
    print("Availability timestamps are next-local-midnight proxies, not source data.")


if __name__ == "__main__":
    main()
