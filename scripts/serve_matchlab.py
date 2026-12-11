#!/usr/bin/env python3
"""Serve the local MatchLab prediction page and call its C++ model executable."""

import argparse
import csv
import json
import re
import subprocess
import urllib.error
import urllib.request
import webbrowser
from datetime import datetime, timedelta, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse
from zoneinfo import ZoneInfo


ROOT = Path(__file__).resolve().parents[1]
HISTORY = ROOT / "data/epl_2024-25.csv"
FIXTURES = ROOT / "data/fixtures.csv"
WEB = ROOT / "web"
TURKEY = ZoneInfo("Europe/Istanbul")
LONDON = ZoneInfo("Europe/London")
FIXTURE_FIELDS = ["home_team", "away_team", "kickoff_time"]


def load_history():
    with HISTORY.open(encoding="utf-8-sig", newline="") as source:
        rows = list(csv.DictReader(source))
    teams = sorted({row[key] for row in rows for key in ("home_team", "away_team")})
    return rows, teams


def load_fixtures():
    if not FIXTURES.exists():
        FIXTURES.write_text("home_team,away_team,kickoff_time\n", encoding="utf-8")
    with FIXTURES.open(encoding="utf-8-sig", newline="") as source:
        rows = list(csv.DictReader(source))
    return [
        {
            "id": str(index),
            "home_team": row["home_team"],
            "away_team": row["away_team"],
            "kickoff_time": int(row["kickoff_time"]),
            "kickoff_iso": datetime.fromtimestamp(int(row["kickoff_time"]), TURKEY).isoformat(),
        }
        for index, row in enumerate(rows)
    ]


def save_fixtures(fixtures):
    temporary = FIXTURES.with_suffix(".csv.tmp")
    with temporary.open("w", encoding="utf-8", newline="") as target:
        writer = csv.DictWriter(target, fieldnames=FIXTURE_FIELDS)
        writer.writeheader()
        writer.writerows(fixtures)
    temporary.replace(FIXTURES)


def make_handler(binary):
    class MatchLabHandler(BaseHTTPRequestHandler):
        server_version = "MatchLabLocal/1.0"

        def log_message(self, format_string, *args):
            print("MatchLab:", format_string % args)

        def send_json(self, data, status=200):
            payload = json.dumps(data, ensure_ascii=False).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(payload)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(payload)

        def send_file(self, filename, content_type):
            payload = (WEB / filename).read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(payload)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(payload)

        def do_GET(self):
            parsed = urlparse(self.path)
            if parsed.path == "/":
                return self.send_file("index.html", "text/html; charset=utf-8")
            if parsed.path == "/app.js":
                return self.send_file("app.js", "text/javascript; charset=utf-8")
            if parsed.path == "/styles.css":
                return self.send_file("styles.css", "text/css; charset=utf-8")
            if parsed.path == "/api/teams":
                return self.send_json(load_history()[1])
            if parsed.path == "/api/fixtures":
                return self.send_json(load_fixtures())
            if parsed.path == "/api/predict":
                return self.predict(parse_qs(parsed.query).get("id", [""])[0])
            if parsed.path == "/api/metrics":
                return self.metrics()
            if parsed.path == "/api/live-fixtures":
                return self.import_live_fixtures()
            return self.send_json({"error": "Sayfa bulunamadı."}, 404)

        def do_POST(self):
            if urlparse(self.path).path != "/api/fixtures":
                return self.send_json({"error": "Adres bulunamadı."}, 404)
            try:
                size = int(self.headers.get("Content-Length", "0"))
                if size > 4096:
                    raise ValueError("İstek boyutu sınırı aşıldı.")
                data = json.loads(self.rfile.read(size))
                home, away = data["home_team"], data["away_team"]
                if home == away:
                    raise ValueError("Ev sahibi ve deplasman takımları farklı olmalı.")
                if home not in load_history()[1] or away not in load_history()[1]:
                    raise ValueError("Takım geçmiş sezon verisinde bulunamadı.")
                local_time = datetime.fromisoformat(data["kickoff_local"]).replace(tzinfo=TURKEY)
                kickoff = int(local_time.timestamp())
                if kickoff <= int(datetime.now(timezone.utc).timestamp()):
                    raise ValueError("Maç başlangıcı gelecekte olmalı.")
                fixtures = [
                    {key: row[key] for key in FIXTURE_FIELDS}
                    for row in load_fixtures()
                ]
                fixtures.append({
                    "home_team": home,
                    "away_team": away,
                    "kickoff_time": kickoff,
                })
                save_fixtures(fixtures)
                fixture = load_fixtures()[-1]
                return self.send_json(fixture, 201)
            except (KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
                return self.send_json({"error": str(error) or "Fikstür bilgileri geçersiz."}, 400)

        def do_DELETE(self):
            parsed = urlparse(self.path)
            if parsed.path != "/api/fixtures":
                return self.send_json({"error": "Adres bulunamadı."}, 404)
            try:
                fixture_id = int(parse_qs(parsed.query).get("id", [""])[0])
                fixtures = load_fixtures()
                if fixture_id < 0 or fixture_id >= len(fixtures):
                    raise ValueError("Fikstür bulunamadı.")
                del fixtures[fixture_id]
                save_fixtures(fixtures)
                return self.send_json({"ok": True})
            except ValueError as error:
                return self.send_json({"error": str(error)}, 404)

        def predict(self, fixture_id):
            try:
                index = int(fixture_id)
                fixtures = load_fixtures()
                if index < 0 or index >= len(fixtures):
                    raise ValueError("Fikstür bulunamadı.")
                fixture = fixtures[index]
                output = subprocess.run(
                    [str(binary), str(HISTORY), fixture["home_team"],
                     fixture["away_team"], str(fixture["kickoff_time"])],
                    check=True, capture_output=True, text=True, timeout=20,
                )
                prediction = json.loads(output.stdout)
                prediction["kickoff_iso"] = fixture["kickoff_iso"]
                latest = prediction.pop("latest_result_available")
                prediction["latest_result_iso"] = datetime.fromtimestamp(latest, TURKEY).isoformat()
                return self.send_json(prediction)
            except (ValueError, subprocess.CalledProcessError, subprocess.TimeoutExpired,
                    json.JSONDecodeError) as error:
                message = error.stderr.strip() if isinstance(error, subprocess.CalledProcessError) else str(error)
                return self.send_json({"error": message or "Tahmin hesaplanamadı."}, 400)

        def metrics(self):
            try:
                completed = subprocess.run(
                    [str(ROOT / "build/matchlab_evaluate"), str(HISTORY)],
                    check=True, capture_output=True, text=True, timeout=25,
                )
                model = re.search(r"Poisson team model: matches=(\d+), log_loss=([\d.]+), brier_score=([\d.]+)", completed.stdout)
                baseline = re.search(r"League-average baseline: matches=(\d+), log_loss=([\d.]+), brier_score=([\d.]+)", completed.stdout)
                if not model or not baseline:
                    raise ValueError("Değerlendirme çıktısı okunamadı.")
                return self.send_json({
                    "matches": int(model.group(1)),
                    "model_log_loss": float(model.group(2)),
                    "model_brier": float(model.group(3)),
                    "baseline_log_loss": float(baseline.group(2)),
                    "baseline_brier": float(baseline.group(3)),
                })
            except (subprocess.CalledProcessError, subprocess.TimeoutExpired, ValueError) as error:
                return self.send_json({"error": str(error)}, 500)

        def import_live_fixtures(self):
            today = datetime.now(TURKEY).date()
            season_start = today.year if today.month >= 7 else today.year - 1
            season = f"{season_start}-{str(season_start + 1)[-2:]}"
            source_url = (
                "https://raw.githubusercontent.com/openfootball/football.json/"
                f"master/{season}/en.1.json"
            )
            request = urllib.request.Request(
                source_url,
                headers={"User-Agent": "MatchLab/1.0"},
            )
            try:
                with urllib.request.urlopen(request, timeout=15) as response:
                    payload = json.loads(response.read().decode("utf-8"))
                _, known_teams = load_history()
                known = {name.casefold(): name for name in known_teams}
                fixtures = [
                    {key: row[key] for key in FIXTURE_FIELDS}
                    for row in load_fixtures()
                ]
                existing = {
                    (
                        row["home_team"], row["away_team"],
                        datetime.fromtimestamp(int(row["kickoff_time"]), LONDON).date(),
                    )
                    for row in fixtures
                }
                imported = 0
                skipped = 0
                for match in payload.get("matches", []):
                    match_date = datetime.strptime(match["date"], "%Y-%m-%d").date()
                    if match_date < today or match_date > today + timedelta(days=28):
                        continue
                    # OpenFootball omits score for fixtures not yet completed.
                    if match.get("score", {}).get("ft") is not None:
                        continue
                    home = known.get(match.get("team1", "").casefold())
                    away = known.get(match.get("team2", "").casefold())
                    if not home or not away:
                        skipped += 1
                        continue
                    hour, minute = (int(part) for part in match["time"].split(":"))
                    local_kickoff = datetime(
                        match_date.year, match_date.month, match_date.day,
                        hour, minute, tzinfo=LONDON,
                    )
                    kickoff = int(local_kickoff.timestamp())
                    match_day = local_kickoff.date()
                    fixture_key = (home, away, match_day)
                    if fixture_key not in existing:
                        fixtures.append({
                            "home_team": home,
                            "away_team": away,
                            "kickoff_time": kickoff,
                        })
                        existing.add(fixture_key)
                        imported += 1
                if imported:
                    save_fixtures(fixtures)
                return self.send_json({
                    "imported": imported,
                    "skipped_unknown_teams": skipped,
                    "window_days": 28,
                    "source": "OpenFootball",
                })
            except urllib.error.HTTPError as error:
                return self.send_json({
                    "error": f"OpenFootball veri dosyasına ulaşılamadı (HTTP {error.code})."
                }, 502)
            except (urllib.error.URLError, TimeoutError, KeyError, ValueError) as error:
                return self.send_json({"error": f"Fikstür servisine ulaşılamadı: {error}"}, 502)

    return MatchLabHandler


def main():
    parser = argparse.ArgumentParser(description="MatchLab yerel tahmin web arayüzü")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--binary", type=Path, default=ROOT / "build/matchlab_predict")
    args = parser.parse_args()
    if not args.binary.exists():
        raise SystemExit(f"Tahmin uygulaması bulunamadı: {args.binary}. Önce cmake --build build çalıştırın.")
    FIXTURES.parent.mkdir(parents=True, exist_ok=True)
    load_fixtures()
    server = ThreadingHTTPServer((args.host, args.port), make_handler(args.binary.resolve()))
    print(f"MatchLab hazır: http://{args.host}:{args.port}")
    print("Durdurmak için Ctrl+C kullanın.")
    webbrowser.open(f"http://{args.host}:{args.port}")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nMatchLab kapatılıyor.")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
