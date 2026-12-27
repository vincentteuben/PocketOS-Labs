#!/bin/sh
# Resolve the currently successful published Pages artifact, not a pending build.
# Call while holding the shared labs-pages-release deployment concurrency lock.
set -eu
: "${GITHUB_REPOSITORY:?}" "${GITHUB_OUTPUT:?}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
repo="repos/$GITHUB_REPOSITORY"
gh api "$repo/deployments?environment=github-pages&per_page=30" --jq '.[] | [.id,.sha] | @tsv' > "$tmp/deployments"
id= sha= state=
while IFS="$(printf '\t')" read -r candidate commit; do
    gh api "$repo/deployments/$candidate/statuses" > "$tmp/status"
    state=$(jq -r '.[0].state // ""' "$tmp/status")
    if [ "$state" = success ]; then id=$candidate; sha=$commit; break; fi
done < "$tmp/deployments"
test -n "$id" && test -n "$sha"
# Prefer the deployment's own Actions run when the API exposes it. Some Pages
# statuses only supply a site URL, so keep the proven successful-run fallback.
run=$(jq -r '.[0] | [.log_url,.target_url] | map(select(type=="string")) | .[]' "$tmp/status" | sed -n 's|.*actions/runs/\([0-9][0-9]*\).*|\1|p' | head -1)
if [ -n "$run" ]; then
    gh api "$repo/actions/runs/$run/artifacts?per_page=100" --jq '.artifacts[] | select(.name=="github-pages" and .expired==false) | .id' > "$tmp/artifact"
    if [ ! -s "$tmp/artifact" ]; then run=; fi
fi
if [ -z "$run" ]; then
    gh api "$repo/actions/runs?head_sha=$sha&per_page=100" --jq '.workflow_runs | sort_by(.updated_at) | reverse[] | select(.conclusion=="success" or .id==52183503372) | .id' > "$tmp/runs"
    while read -r candidate; do
        gh api "$repo/actions/runs/$candidate/artifacts?per_page=100" --jq '.artifacts[] | select(.name=="github-pages" and .expired==false) | .id' > "$tmp/artifact"
        if [ -s "$tmp/artifact" ]; then run=$candidate; break; fi
    done < "$tmp/runs"
fi
test -n "$run"
printf 'deployment=%s\nsha=%s\nrun=%s\n' "$id" "$sha" "$run" >> "$GITHUB_OUTPUT"
printf 'Current successful Pages baseline: %s (%s), run %s\n' "$id" "$sha" "$run"
