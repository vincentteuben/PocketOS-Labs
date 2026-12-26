#!/usr/bin/env bash
# The CI runner transports files; the persistent guest never gets network APIs.
set -euo pipefail
root=build/contact
mkdir -p "$root"/{in,out}

await_output() {
    local name="$1" deadline=$((SECONDS + 120))
    while [[ ! -s "$root/out/$name" ]]; do
        if [[ -s "$root/out/failed.json" ]] || (( SECONDS >= deadline )); then
            cat "$root/worker.log" >&2
            echo "First contact failed waiting for $name" >&2
            return 1
        fi
        sleep 0.2
    done
}

case "${1:-}" in
    start)
        case "${2:-}" in local|remote) ;; *) exit 2 ;; esac
        nohup node tools/first_contact.cjs "$2" "$root" build/runtime/PocketOS.wasm             >"$root/worker.log" 2>&1 </dev/null &
        echo "$!" > "$root/pid"
        await_output ready.json
        ;;
    await)
        case "${2:-}" in hello.bin|challenge.bin|response.bin|proof.json) ;; *) exit 2 ;; esac
        await_output "$2"
        ;;
    receive)
        case "${2:-}" in hello|challenge|response) ;; *) exit 2 ;; esac
        phase="$2"
        artifact="contact-${GITHUB_RUN_ATTEMPT:?}-$phase"
        deadline=$((SECONDS + 120))
        # An artifact is immutable and available while its producing job is
        # running. Exact run/attempt/name prevents old or unrelated input.
        while :; do
            tmp=$(mktemp -d)
            if timeout 15s gh run download "${GITHUB_RUN_ID:?}" --repo "${GITHUB_REPOSITORY:?}" --name "$artifact" --dir "$tmp" >"$root/download.log" 2>&1; then
                test -f "$tmp/$phase.bin" && test "$(wc -c < "$tmp/$phase.bin")" -le 4096
                test -s "$tmp/$phase.bin"
                if [[ $phase == response ]]; then
                    test -s "$tmp/evidence.json" && test "$(wc -c < "$tmp/evidence.json")" -le 16384
                    cp "$tmp/evidence.json" "$root/in/remote-evidence.json.tmp"
                    mv "$root/in/remote-evidence.json.tmp" "$root/in/remote-evidence.json"
                fi
                # Announce the complete file last, without a partial read race.
                cp "$tmp/$phase.bin" "$root/in/$phase.bin.tmp"
                mv "$root/in/$phase.bin.tmp" "$root/in/$phase.bin"
                rm -rf "$tmp"
                break
            fi
            rm -rf "$tmp"
            if (( SECONDS >= deadline )); then
                cat "$root/download.log" >&2
                echo "Timed out waiting for $artifact" >&2
                exit 1
            fi
            sleep 3
        done
        ;;
    stop)
        if [[ -f "$root/pid" ]]; then kill "$(cat "$root/pid")" 2>/dev/null || true; fi
        if [[ -f "$root/worker.log" ]]; then cat "$root/worker.log"; fi
        ;;
    *) exit 2 ;;
esac
