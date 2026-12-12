"""Report CI independently of release authorization; never authorizes release."""
import json
import os
from pathlib import Path

JOBS = ("PACKAGE_RESULT", "WINDOWS_RESULT", "DEFENDER_RESULT", "CLAMAV_RESULT")
ARCHES = ("win32-x86", "win64-x64")

def evaluate(jobs, defender):
    errors = [f"{name}={jobs.get(name, 'MISSING')}" for name in JOBS
              if jobs.get(name) != "success"]
    pending = []
    for arch in ARCHES:
        status = defender.get(arch, "MISSING")
        if status == "UNAVAILABLE":
            pending.append(f"Defender {arch}: UNAVAILABLE (not scanned)")
        elif status != "PASS":
            errors.append(f"Defender {arch}: {status}")
    pending += [
        "Final signed-binary Authenticode and two scanner reports required",
        "Clean Windows standard-user visual QA and independent reviewer required",
        "Strict release verification workflow must be completed separately",
    ]
    return {"schema": "gonome-ci-status-v1",
            "ci": "FAIL" if errors else "PASS",
            "release": "BLOCKED",
            "release_authorized": False,
            "technical_errors": errors,
            "outstanding_release_requirements": pending,
            "defender": defender,
            "jobs": jobs}

def main():
    statuses = {}
    for arch in ARCHES:
        p = Path("defender") / ("defender-evidence-" + arch) / "defender.json"
        try:
            e = json.loads(p.read_text(encoding="utf-8-sig"))
            status = e["status"]
            if status not in ("PASS", "UNAVAILABLE", "ERROR", "DETECTION"):
                status = "INVALID"
            if not isinstance(e.get("sha256"), str) or len(e["sha256"]) != 64:
                status = "INVALID"
            statuses[arch] = status
        except (OSError, ValueError, KeyError, TypeError):
            statuses[arch] = "MISSING_OR_INVALID"
    result = evaluate({name: os.environ.get(name, "MISSING") for name in JOBS}, statuses)
    result["commit"] = os.environ.get("GITHUB_SHA")
    result["run_id"] = os.environ.get("GITHUB_RUN_ID")
    Path("acceptance-status.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    report = ("## Technical CI: " + result["ci"] +
              "\n## Release: BLOCKED — NOT ACCEPTED\n" +
              "".join("- " + item + "\n" for item in
                      result["technical_errors"] + result["outstanding_release_requirements"]))
    print(report)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write(report)
    return int(result["ci"] != "PASS")

if __name__ == "__main__":
    raise SystemExit(main())
