#!/bin/bash
set -eu
exec "$(dirname "$0")/runtime/dispatch.sh" launch "$@"
