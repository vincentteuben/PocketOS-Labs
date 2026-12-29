"""Find the actual last successful Pages release; skip no-op deployment jobs."""
import os
from datetime import datetime
import re
from publish import gh, REPO

DEPLOY_STEPS = {
    "Deploy browser app with verified shareware",
    "Publish STK renderer probe, not the game",
    "Deploy verified playable candidate",
    "Publish only verified app overlays",
}

def inspect(run_id):
    jobs=gh(f"repos/{REPO}/actions/runs/{run_id}/jobs?per_page=100")["jobs"]
    steps=[step for job in jobs for step in job.get("steps",[])
           if step["name"] in DEPLOY_STEPS and step.get("conclusion")=="success"]
    if not steps:
        return None
    artifacts=gh(f"repos/{REPO}/actions/runs/{run_id}/artifacts?per_page=100")["artifacts"]
    matches=[a for a in artifacts if a["name"]=="github-pages" and not a["expired"]]
    return {"run":run_id,"available":len(matches)==1,"ended":max(s.get("completed_at") or "" for s in steps)}

def resolve():
    for deployment in gh(f"repos/{REPO}/deployments?environment=github-pages&per_page=100"):
        statuses=gh(f"repos/{REPO}/deployments/{deployment['id']}/statuses")
        status=next((s for s in statuses if s["state"]=="success"),None)
        if not status:continue
        urls=" ".join(status.get(key) or "" for key in ("log_url","target_url"))
        match=re.search(r"/actions/runs/(\d+)",urls)
        if match:
            release=inspect(int(match.group(1)))
            if not release:continue
        else:
            # Fallback only when the deployment can be correlated with the
            # actual completed deploy step. Same SHA alone is insufficient:
            # owner previews and no-op jobs may all run at the same main SHA.
            runs=gh(f"repos/{REPO}/actions/runs?head_sha={deployment['sha']}&per_page=100")["workflow_runs"]
            possible=[]
            for run in runs:
                if run.get("status")!="completed":continue
                data=inspect(run["id"])
                if data and data["ended"] and deployment["created_at"]<=data["ended"] and abs((datetime.fromisoformat(data["ended"].replace("Z","+00:00"))-datetime.fromisoformat(status["created_at"].replace("Z","+00:00"))).total_seconds())<=120:
                    possible.append(data)
            if not possible:
                # A no-op publisher environment may have success but no actual
                # Pages deployment. Do not select an arbitrary same-SHA artifact.
                continue
            if len(possible)!=1:raise RuntimeError("Ambiguous published Pages baseline")
            release=possible[0]
        if not release["available"]:raise RuntimeError("Last deployed Pages artifact missing/expired; preserve live site and recover backup")
        return {"deployment":deployment["id"],"sha":deployment["sha"],"run":release["run"]}
    raise RuntimeError("No verifiable successful Pages baseline; refusing to replace live site")

if __name__=="__main__":
    result=resolve()
    with open(os.environ["GITHUB_OUTPUT"],"a") as out:
        for key,value in result.items():print(f"{key}={value}",file=out)
    print("Current successful Pages baseline:",result)
