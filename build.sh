#!/bin/sh
set -eu

cd "$(dirname "$0")"
ROOT=$(pwd -P)
mkdir -p build

case "${1:-fast}" in
    fast)
        "${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror -pthread \
            tests/bridge_test.cpp src/apps/doomlab/bridge.cpp -o build/bridge-test
        "$ROOT/build/bridge-test"
        "${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror tests/euid_test.cpp -o build/euid-test
        "$ROOT/build/euid-test"
        "${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror -pedantic tests/todo_test.cpp -o build/todo-test
        "$ROOT/build/todo-test"
        "${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror -pedantic tests/registry_lifetime_test.cpp -o build/registry-lifetime-test
        "$ROOT/build/registry-lifetime-test"
        if [ -f build/runtime/PocketOS.wasm ]; then
            node tests/runtime_test.cjs
            node tests/mesh_test.cjs
            node tests/first_contact_test.cjs
            node tests/todo_mesh_test.cjs
            node tests/registry_cold_boot_test.cjs
        else
            node tests/runtime_test.cjs --schema-only
            node tests/mesh_test.cjs --schema-only
            node tests/first_contact_test.cjs --schema-only
            node tests/todo_mesh_test.cjs --schema-only
            node tests/registry_cold_boot_test.cjs --schema-only
        fi
        python3 tests/neverball/test_build.py
        python3 tools/shareware.py
        node tests/wad_cache_test.cjs
        node tests/web_audio_test.cjs
        node tests/riddim_test.cjs
        node tests/riddim_pcm_test.cjs
        node tests/riddim_unlock_test.cjs
        node tests/riddim_device_test.cjs
        python3 tools/build_riddim.py dsp
        node tests/permanent_contact_test.mjs
        node tests/radio_admin_test.mjs
        node tests/fortress_test.mjs
        ;;
    gravitom-fast|gravitom-native|gravitom-web)
        target=${1#gravitom-}
        python3 tools/build_gravitom.py "$target"
        ;;
    hekta-fast|hekta-native|hekta-web)
        target=${1#hekta-}
        shift
        python3 tools/build_hekta.py "$target" "$@"
        ;;
    supertuxkart-fast)
        sh tools/supertuxkart/fast.sh
        ;;
    neverball-fenix-web)
        python3 tools/neverball/fenix/build.py
        ;;
    neverball-web)
        shift
        python3 tools/neverball/build.py "$@"
        ;;
    riddim-fast)
        shift
        python3 tools/build_riddim.py test "$@"
        ;;
    riddim-web)
        shift
        python3 tools/build_riddim.py web "$@"
        ;;
    rizzista-fast)
        CXX="${CXX:-c++}" python3 tools/build_koper.py test
        build/koper/koper-test
        build/koper/koper-test --studio
        build/koper/koper-test --studio-portrait
        ;;
    rizzista-web)
        python3 tools/build_koper.py web
        ;;
    casibari-fast)
        python3 tools/build_casibari.py test
        ;;
    casibari-web)
        python3 tools/build_casibari.py web
        ;;
    yuana-fast)
        shift
        CXX="${CXX:-c++}" python3 tools/build_yuana.py test "$@"
        ;;
    yuana-web)
        python3 tools/build_yuana.py web
        ;;
    runtime)
        shift
        python3 tools/build_runtime.py "$@"
        ;;
    runtime-test)
        test -f build/runtime/PocketOS.wasm || sh build.sh runtime
        node tests/runtime_test.cjs
        node tests/mesh_test.cjs
        node tests/first_contact_test.cjs
        node tests/todo_mesh_test.cjs
        node tests/registry_cold_boot_test.cjs
        node tests/fortress_test.mjs
        ;;
    engine)
        shift
        python3 tools/build_engine.py "$@"
        ;;
    test-engine)
        sh build.sh fast
        test -x build/engine/doomgeneric-worker || sh build.sh engine
        "$ROOT/build/bridge-test" "$ROOT/build/engine/doomgeneric-worker"
        ;;
    run)
        shift
        if [ "$#" -lt 1 ]; then
            echo "Usage: sh build.sh run /path/to/your-authorized.wad [local-pocketos-checkout]" >&2
            exit 2
        fi

        WAD=$(realpath "$1")
        test -r "$WAD" && test -f "$WAD"
        test -x build/engine/doomgeneric-worker || sh build.sh engine

        # The developer's checkout is never modified. The overlay is applied
        # only to an ephemeral clone underneath this Labs working directory.
        POCKETOS_SOURCE=${2:-https://github.com/vincentteuben/PocketOS.git}
        python3 tools/prepare_pocketos.py "$POCKETOS_SOURCE"
        export POCKETOS_LAB_ENGINE="$ROOT/build/engine/doomgeneric-worker"
        export POCKETOS_LAB_WAD="$WAD"
        mkdir -p "$ROOT/build/engine-state"
        export POCKETOS_LAB_STATE="$ROOT/build/engine-state"

        if command -v ffmpeg >/dev/null 2>&1 && [ "${POCKETOS_LAB_MUSIC:-on}" != off ]; then
            ffmpeg -v error -y -i assets/iron-circuit.ogg -ac 1 -ar 22050 \
                -af 'afade=t=in:st=0:d=0.25,afade=t=out:st=23.75:d=0.25' -f s16le build/iron-circuit.pcm
            export POCKETOS_LAB_SCORE="$ROOT/build/iron-circuit.pcm"
        else
            unset POCKETOS_LAB_SCORE
        fi

        cd build/pocketos
        exec pio run -e raith_linux -t pocketos_run
        ;;
    hellyard-fast)
        shift
        CXX="${CXX:-c++}" python3 tools/build_hellyard.py test "$@"
        ;;
    hellyard-web)
        python3 tools/build_hellyard.py web
        ;;
    *)
        echo "Usage: sh build.sh {fast|gravitom-fast|gravitom-native|gravitom-web|hekta-fast|hekta-native|hekta-web|neverball-web|neverball-fenix-web|supertuxkart-fast|riddim-fast|riddim-web|rizzista-fast|rizzista-web|casibari-fast|casibari-web|yuana-fast|yuana-web|hellyard-fast|hellyard-web|runtime|runtime-test|engine|test-engine|run <wad> [checkout]}" >&2
        exit 2
        ;;
esac
