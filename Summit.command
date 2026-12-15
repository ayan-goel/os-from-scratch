#!/bin/sh
# Finder starts in the home directory and may omit Homebrew from PATH.
set -eu
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
exec make run
