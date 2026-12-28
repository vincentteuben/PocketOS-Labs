"""Build only affected apps. A new sprint compares against main, not all history."""
import argparse
import json
import os
from pathlib import Path
import subprocess
from registry import APPS, affected, matrix, preview_slug

def git(*args):
    return subprocess.check_output(["git", *args])

def changed(base, head):
    return [p.decode("utf-8") for p in git("diff", "--name-only", "-z", "--no-renames", base, head).split(b"\0") if p]

def select(event, kind, head, requested=None):
    if requested and requested != "auto":
        if requested == "all":
            return list(APPS)
        if requested not in APPS:
            raise ValueError("Unknown FAST LANE target")
        return [requested]
    if kind == "pull_request":
        base = event["pull_request"]["base"]["sha"]
        # The checkout is the actual PR merge commit.
        return affected(changed(base, head))
    if kind == "push":
        ref = event["ref"]
        if ref == "refs/heads/main":
            base = event["before"]
            if not base or base == "0"*40:
                raise ValueError("Unknown main baseline; dispatch an explicit target")
            return affected(changed(base, head), include_specialists=False)
        if preview_slug(ref.removeprefix("refs/heads/")) or ref.startswith(("refs/heads/claude/","refs/heads/dushi/")):
            before = event["before"]
            if before != "0"*40:
                # For subsequent pushes, include only new edits; the publisher
                # keeps current candidates for every other app on this branch.
                return affected(changed(before, head))
            base = git("merge-base", "origin/main", head).decode().strip()
            return affected(changed(base, head))
        return []
    raise ValueError("Choose an explicit app or all for manual integration")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", default="auto")
    parser.add_argument("--event", type=Path, default=os.environ.get("GITHUB_EVENT_PATH"))
    args = parser.parse_args()
    event = json.loads(args.event.read_text()) if args.event else {}
    names = select(event, os.environ.get("GITHUB_EVENT_NAME"), git("rev-parse","HEAD").decode().strip(), args.target)
    data = json.dumps(matrix(names), separators=(",",":"))
    print("FAST LANE targets:", ", ".join(names) or "none")
    with open(os.environ["GITHUB_OUTPUT"], "a") as out:
        print("matrix="+data, file=out)
        print("count="+str(len(names)), file=out)
if __name__ == "__main__":
    main()
