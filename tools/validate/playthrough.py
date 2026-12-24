#!/usr/bin/env python3
"""Drive and summarize unattended Eustia story playthroughs.

Uses the real Apple engine host (engine/openbgi/tools/apple/hosttest.c) with
the game's own Ctrl fast-forward and real option clicks.  No game script is
patched.  Runs must be sequential: the Apple audio/Metal host cannot run two
engines in one desktop session (a second process exits immediately).

  python3 tools/validate/playthrough.py --only route1
  python3 tools/validate/playthrough.py                 # all planned routes
  python3 tools/validate/playthrough.py --summary-only  # parse existing logs

Evidence is written under the git-ignored build/validation/<id>/ directory:
run.log, shots/choice-NN.png, shots/final.png and save/.  Paths never leave
the project and no game data is copied into the repository.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "build", "validation")
HOST = os.path.join(ROOT, "engine", "openbgi", "bin", "openbgi-hosttest")
GAME = os.path.join(ROOT, "build", "game")

# Choices are one digit per actual menu, in story order.  The first six are
# shared; route-specific digits follow.  Encountering fewer menus than the
# plan has digits is normal when a route ends early.
ROUTES = [
    {
        "id": "fione",
        "choices": "1112221",
        "ending": "aiy10290",
        "marker": None,
        "note": "菲奥奈线：前三项选 1/1/1；三项好感选择 2/2/2；最终选择 1。",
    },
    {
        "id": "eris",
        "choices": "1111112111",
        "ending": "aiy20250",
        "marker": None,
        "note": "艾莉斯线：共同选择全 1；艾莉斯线选择 2/1/1/1。",
    },
    {
        "id": "route3a",
        "choices": "11111121212",
        "ending": "aiy30310",
        "marker": "aiy30290",
        "note": "第三路线出口 A：共同全 1；艾莉斯线 2/1/2；第三线 1/2。",
    },
    {
        "id": "route3b",
        "choices": "11111121222",
        "ending": "aiy30310",
        "marker": "aiy30300",
        "note": "第三路线出口 B：艾莉斯线 2/1/2；第三线 2/2。",
    },
    {
        "id": "licia",
        "choices": "11111121221111",
        "ending": "aiy40450",
        "marker": None,
        "note": "第四路线：艾莉斯线 2/1/2；第三线 2/1；第四线 1/1/1（累计 4 点，>=3）。",
    },
    {
        "id": "true-route",
        "choices": "111111212212221",
        "ending": "aiy50320",
        "marker": None,
        "note": "第五路线：艾莉斯线 2/1/2；第三线 2/1；第四线 2/2/2；第五线 1。",
    },
]

SCENE_RE = re.compile(r"^load data01xxx\.arc:(aiy\d+) ", re.M)
CHOICE_RE = re.compile(
    r"hosttest autoplay: ([\d.]+)s choice (\d+) menu (?:gold=\(([^)]+)\)|border=\(([^)]+)\)) -> option (\d)"
)
STOP_RE = re.compile(
    r"hosttest autoplay: stopped at ([\d.]+)s, menus=(\d+), used (\d+) of (\d+) digits, engineEnded=(-?\d+), failed=(\d+)"
)
ERROR_RE = re.compile(
    r"undefined|not implemented|invalid pointer|out of memory|assertion failed|segmentation fault|"
    r"hosttest autoplay: .*?(?:stuck|no planned choice|retry click)|hosttest: the engine did not start|"
    r"bgi:\s*(?:fatal|error)",
    re.I,
)


def scan(route):
    run_dir = os.path.join(OUT, route["id"])
    log_path = os.path.join(run_dir, "run.log")
    result = {
        "id": route["id"],
        "choices": route["choices"],
        "expectedEnding": route["ending"],
        "note": route["note"],
        "runDir": os.path.relpath(run_dir, ROOT),
    }
    if not os.path.exists(log_path):
        result["status"] = "not_run"
        return result
    text = open(log_path, "r", encoding="utf-8", errors="replace").read()
    scenes = []
    for name in SCENE_RE.findall(text):
        if name not in scenes:
            scenes.append(name)
    choices = []
    for t, n, gold, border, o in CHOICE_RE.findall(text):
        # Older traces report four gold-region counts; newer traces report the
        # 60-point border template matches.  Both are retained as signal.
        choices.append({"time": float(t), "menu": int(n), "signal": gold or border, "option": int(o)})
    errors = sorted(set(m.group(0) for m in ERROR_RE.finditer(text)))
    stop_matches = STOP_RE.findall(text)
    stop = None
    if stop_matches:
        t, menus, used, planned, ended, failed = stop_matches[-1]
        stop = {
            "seconds": float(t),
            "menus": int(menus),
            "used": int(used),
            "planned": int(planned),
            "engineEnded": int(ended),
            "failed": bool(int(failed)),
        }
    ending = route["ending"] in scenes
    marker_ok = not route["marker"] or route["marker"] in scenes
    result.update(
        {
            "scenes": scenes,
            "choicesMade": choices,
            "errorLines": errors,
            "stop": stop,
            "endingLoaded": ending,
            "markerLoaded": marker_ok,
            "shots": len([n for n in os.listdir(os.path.join(run_dir, "shots")) if n.endswith(".png")])
            if os.path.isdir(os.path.join(run_dir, "shots"))
            else 0,
        }
    )
    if stop and stop["engineEnded"] == 0 and not stop["failed"] and ending and marker_ok and not errors:
        result["status"] = "ending_reached"
    elif ending and marker_ok and not errors and not stop:
        # The route reached its ending script and the parent runner stopped it
        # during the long post-ending content (or a person archived a trace).
        # This proves ending reachability, not a natural engine exit.
        result["status"] = "ending_reached_process_stopped"
    elif errors or (stop and (stop["failed"] or stop["engineEnded"] != 0)):
        result["status"] = "needs_attention"
    elif stop:
        result["status"] = "ended_without_expected_ending"
    else:
        result["status"] = "running_or_interrupted"
    return result


def run(route, duration, stop_after_ending):
    run_dir = os.path.join(OUT, route["id"])
    if os.path.exists(run_dir):
        shutil.rmtree(run_dir)
    os.makedirs(os.path.join(run_dir, "shots"))
    os.makedirs(os.path.join(run_dir, "save"))
    env = os.environ.copy()
    env["BGI_LOAD_TRACE"] = "1"
    cmd = [
        HOST,
        GAME,
        "--save=" + os.path.join(run_dir, "save"),
        "--seconds=" + str(duration),
        "--autoplay=" + route["choices"],
        "--autoplay-dir=" + os.path.join(run_dir, "shots"),
    ]
    log = open(os.path.join(run_dir, "run.log"), "wb")
    print(f"[{time.strftime('%H:%M:%S')}] start {route['id']} ({route['note']})", flush=True)
    proc = subprocess.Popen(cmd, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT)
    ending_seen_at = None
    stopped_by_runner = False
    log_path = os.path.join(run_dir, "run.log")
    try:
        while proc.poll() is None:
            if stop_after_ending >= 0:
                try:
                    text = open(log_path, "r", encoding="utf-8", errors="replace").read()
                except OSError:
                    text = ""
                if ("data01xxx.arc:" + route["ending"] + " ") in text:
                    if ending_seen_at is None:
                        ending_seen_at = time.monotonic()
                        print(
                            f"  ending {route['ending']} observed; allowing {stop_after_ending}s of post-ending content",
                            flush=True,
                        )
                    elif time.monotonic() - ending_seen_at >= stop_after_ending:
                        # Documented validation stop: keep the ending evidence
                        # but do not let a many-minute epilogue block the
                        # remaining routes.
                        proc.terminate()
                        try:
                            proc.wait(timeout=3)
                        except subprocess.TimeoutExpired:
                            proc.kill()
                        stopped_by_runner = True
                        print("  runner stopped the host after the ending grace period", flush=True)
                        break
            time.sleep(0.5)
        rc = proc.wait()
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        log.close()
    if stopped_by_runner:
        with open(log_path, "a", encoding="utf-8") as f:
            f.write(
                "\nrunner: stopped after ENDING observed plus post-ending grace period; "
                "this run proves the ending was reached, not natural engine exit\n"
            )
    return rc


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--only", help="comma-separated route ids from ROUTES")
    p.add_argument("--duration", type=int, default=10800, help="per-route timeout in seconds")
    p.add_argument(
        "--stop-after-ending",
        type=int,
        default=90,
        metavar="SECONDS",
        help="stop the host this long after the expected ending script is logged; negative waits for natural exit",
    )
    p.add_argument("--summary-only", action="store_true")
    a = p.parse_args()
    wanted = ROUTES
    if a.only:
        ids = set(a.only.split(","))
        wanted = [r for r in ROUTES if r["id"] in ids]
        missing = ids - {r["id"] for r in wanted}
        if missing:
            p.error("unknown route id(s): " + ", ".join(sorted(missing)))
    os.makedirs(OUT, exist_ok=True)
    if not a.summary_only:
        for r in wanted:
            rc = run(r, a.duration, a.stop_after_ending)
            print(f"  host exit code {rc}", flush=True)
    results = [scan(r) for r in ROUTES]
    report = {"generatedAt": time.strftime("%Y-%m-%d %H:%M:%S %z"), "routes": results}
    with open(os.path.join(OUT, "summary.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    print("\n=== playthrough summary ===")
    for r in results:
        print(f"{r['id']:18s} {r['status']:28s} scenes={len(r.get('scenes', [])):3d} choices={len(r.get('choicesMade', [])):2d}")
        if r["status"] == "needs_attention":
            print("   errors:", r["errorLines"][:4])
            print("   stop:", r["stop"])
    return 0 if all(r["status"] in ("ending_reached", "ending_reached_process_stopped", "not_run") for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
