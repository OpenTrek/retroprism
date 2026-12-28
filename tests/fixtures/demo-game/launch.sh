#!/bin/bash
printf '%s|%s|%s\n' "$PWD" "$RETROPRISM_ENGINE" "${1:-}" >&2
