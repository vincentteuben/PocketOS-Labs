#!/bin/sh
# Select exactly the last successful actual Pages release inside the shared lock.
set -eu
exec python3 tools/fastlane/baseline.py
