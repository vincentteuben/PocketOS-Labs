"""Trusted-main publisher; reconcile successful candidates under the shared Pages lock."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
from registry import APPS, OWNER_ID, affected, preview_slug
from plan import changed
from package import unpack_baseline, inventory, load_state, overlay, write_state, allowed_changes, verify_size

REPO=os.environ.get("GITHUB_REPOSITORY","vincentteuben/PocketOS-Labs")
WORKFLOW="web.yml"
WORKFLOW_NAME="Labs FAST LANE"

def gh(*args):
    return json.loads(subprocess.check_output(["gh","api",*args],text=True))

def git(*args):
    return subprocess.check_output(["git",*args],text=True).strip()

def permitted_run(run):
    if (run.get("name")!=WORKFLOW_NAME or run.get("conclusion")!="success"
        or run.get("event") not in {"push","workflow_dispatch"}
        or (run.get("head_repository") or {}).get("full_name")!=REPO):
        return False
    branch=run["head_branch"]
    return branch=="main" or (bool(preview_slug(branch)) and (run.get("actor") or {}).get("id")==OWNER_ID)

def branch_head(branch):
    # URL is assembled only from main or the strictly validated branch name.
    try:
        head=gh(f"repos/{REPO}/git/ref/heads/{branch}")["object"]["sha"]
        if subprocess.run(["git","cat-file","-e",head+"^{commit}"],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode:
            subprocess.run(["git","fetch","--no-tags","origin",head],check=True)
        return head
    except subprocess.CalledProcessError:
        # A deleted/renamed preview branch is not publishable.
        if branch=="main":raise
        return None

def current(candidate, head):
    if not head:return False
    sha=candidate["sha"]
    if sha==head:return True
    if candidate["branch"]!="main":return False # previews always exact branch head
    if subprocess.run(["git","merge-base","--is-ancestor",sha,head],stdout=subprocess.DEVNULL).returncode:
        return False
    paths=changed(sha,head)
    # A different publisher/build contract invalidates outstanding candidates;
    # previously published bytes remain intact until the next tested app build.
    if any(p.startswith("tools/fastlane/") or p==".github/workflows/web.yml" for p in paths):
        return False
    return candidate["app"] not in affected(paths)

def collect():
    # Successful workflow runs only; a second invocation can reconcile a
    # candidate whose publish job was superseded by Actions' single pending
    # concurrency slot. Never queue builds of unrelated apps.
    runs=gh(f"repos/{REPO}/actions/workflows/{WORKFLOW}/runs?status=success&per_page=100")["workflow_runs"]
    # One-time handoff: a legacy monolithic build already in flight can
    # still replace the whole site. Wait for its completion event before
    # ever overlaying a preview. No legacy builds are started by FAST LANE.
    for status in ("queued","in_progress","waiting","pending"):
        old=gh(f"repos/{REPO}/actions/workflows/{WORKFLOW}/runs?status={status}&per_page=100")["workflow_runs"]
        if any(r.get("name")=="Labs browser WASM" and r.get("head_branch")=="main" for r in old):
            print("One-time legacy release still in flight; reconcile when it completes.")
            return []
    heads={}
    chosen={}
    for run in sorted(runs,key=lambda r:r["id"],reverse=True):
        if not permitted_run(run):continue
        branch=run["head_branch"]
        if branch not in heads:heads[branch]=branch_head(branch)
        head=heads[branch]
        if not head or (branch!="main" and run["head_sha"]!=head):continue
        artifacts=gh(f"repos/{REPO}/actions/runs/{run['id']}/artifacts?per_page=100")["artifacts"]
        for artifact in artifacts:
            name=artifact["name"]
            if not name.startswith("fastlane-") or artifact["expired"]:continue
            app=name.removeprefix("fastlane-")
            if app not in APPS or (branch,app) in chosen:continue
            candidate={"branch":branch,"app":app,"sha":run["head_sha"],"run":int(run["id"])}
            if current(candidate,head):chosen[(branch,app)]=candidate
    return sorted(chosen.values(),key=lambda c:(c["branch"]!="main",c["branch"],c["app"]))

def release_record(state,c):
    if c["branch"]=="main": return state["stable"].get(c["app"])
    return state["previews"].get(preview_slug(c["branch"]),{}).get(c["app"])

def needs_apply(state,c):
    prev=release_record(state,c)
    return not prev or (prev["sha"]!=c["sha"] and prev["run"]<c["run"])

def output(name,value):
    with open(os.environ["GITHUB_OUTPUT"],"a") as out: print(f"{name}={value}",file=out)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command",choices=["collect","apply","check"])
    args=parser.parse_args()
    planfile=Path("fastlane-plan.json")
    appliedfile=Path("fastlane-applied.json")
    if args.command=="collect":
        candidates=collect()
        planfile.write_text(json.dumps(candidates))
        output("ready","true" if candidates else "false")
        print("Current tested candidates:",json.dumps(candidates))
        return
    if args.command=="check":
        for candidate in json.loads(appliedfile.read_text()):
            if not current(candidate,branch_head(candidate["branch"])):
                raise SystemExit("Candidate became stale before deployment")
        return
    site=Path("site")
    before=unpack_baseline(Path("previous/artifact.tar"),site)
    state=load_state(site)
    applied=[]
    for c in json.loads(planfile.read_text()):
        if not needs_apply(state,c):continue
        if not current(c,branch_head(c["branch"])):continue
        with tempfile.TemporaryDirectory() as folder:
            candidate=Path(folder)
            subprocess.run(["gh","run","download",str(c["run"]),"--repo",REPO,
                            "--name","fastlane-"+c["app"],"--dir",str(candidate)],check=True)
            link=overlay(site,candidate,c["app"],c["sha"],c["branch"],c["run"],state)
            applied.append(c)
            print("Publish tested candidate:",link,c["sha"])
            with open(os.environ["GITHUB_STEP_SUMMARY"],"a") as summary:
                print(f"- [{c['app']} ({c['branch']})](https://{REPO.split('/')[0]}.github.io/{REPO.split('/')[1]}/{link}) · `{c['sha'][:12]}`",file=summary)
    appliedfile.write_text(json.dumps(applied))
    if not applied:
        output("changed","false")
        print("No unpublished current candidate; preserve published Pages exactly.")
        return
    write_state(site,state)
    allowed_changes(before,inventory(site),[(c["app"],c["branch"]) for c in applied])
    size=verify_size(site)
    print(f"FAST LANE overlay PASS: preserved unrelated files, {size} bytes")
    output("changed","true")
if __name__=="__main__":
    main()
