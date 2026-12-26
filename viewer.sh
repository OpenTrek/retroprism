#!/bin/bash
set -eu
exec "$(dirname "$0")/games/dispatch.sh" viewer "$@"
