"""Measure a completed Native port PR run and all its attempts in seconds."""

import json
import re
import sys
from datetime import datetime

from verify_pr import JOBS, require


def timestamp(value):
    instant = datetime.fromisoformat(value[:-1] + "+00:00" if value.endswith("Z") else value)
    require(instant.tzinfo is not None, "Missing timestamp offset")
    return instant


def measure(run, attempts):
    try:
        require(run["path"] == ".github/workflows/port.yml" and run["event"] == "pull_request" and
                run["status"] == "completed" and run["conclusion"] == "success" and
                re.fullmatch("[0-9a-f]{40}", run["head_sha"]), "Expected a successful PR run")
        require(type(run["id"]) is int and run["id"] > 0 and type(run["run_attempt"]) is int and
                isinstance(attempts, list) and len(attempts) == run["run_attempt"] > 0, "Missing attempts")
        created = previous_end = timestamp(run["created_at"])
        starts = {}
        runner = {"Windows": 0, "Linux": 0}
        costs = []
        seen = set()
        for number, attempt in enumerate(attempts, 1):
            jobs = attempt["jobs"]
            require(isinstance(jobs, list) and type(attempt["total_count"]) is int and
                    attempt["total_count"] == len(jobs) == len(JOBS) == 6 and
                    {j["name"] for j in jobs} == JOBS, "Missing or duplicate jobs")
            outcomes = ("success",) if number == len(attempts) else ("success", "failure", "cancelled")
            times = {}
            for job in jobs:
                require(type(job["id"]) is int and job["id"] > 0 and job["id"] not in seen and
                        type(job["run_id"]) is int and job["run_id"] == run["id"] and
                        type(job["run_attempt"]) is int and job["run_attempt"] == number and
                        job["head_sha"] == run["head_sha"] and job["status"] == "completed" and
                        job["conclusion"] in outcomes, "Check job identity and outcome")
                seen.add(job["id"])
                start, end = timestamp(job["started_at"]), timestamp(job["completed_at"])
                require(previous_end <= start <= end, "Overlapping attempts or reversed job times")
                times[job["name"]] = start, end

            # Parallel work adds runner time but overlaps in the platform span.
            cost = 0
            for platform in runner:
                host = times[platform + " host and September"]
                tu = times[platform + " TU"]
                gate = times[platform + " x86"]
                require(gate[0] >= max(host[1], tu[1]), "Gate started before its workloads finished")
                starts.setdefault(platform, min(host[0], tu[0]))
                seconds = sum((end - start).total_seconds() for start, end in (host, tu, gate))
                runner[platform] += seconds
                cost += seconds
            costs.append(cost)
            previous_end = max(times[p + " x86"][1] for p in runner)

        result = dict(elapsed=(previous_end - created).total_seconds(), runner=sum(costs), attempts=costs)
        for platform, start in starts.items():
            result[platform] = dict(span=(times[platform + " x86"][1] - start).total_seconds(),
                                    runner=runner[platform], queue=(start - created).total_seconds())
        return result
    except (KeyError, TypeError, AttributeError) as error:
        raise ValueError("Incomplete workflow timing data") from error


if __name__ == "__main__":
    try:
        data = json.load(sys.stdin)
        print(json.dumps(measure(data["run"], data["attempts"]), sort_keys=True))
    except (KeyError, TypeError, ValueError) as error:
        sys.exit(f"Workflow timing stopped. {error}")
