#!/bin/bash
set -e
cd "$(dirname "$0")"
: "${SBND_DATA:?SBND_DATA is not set}"
mkdir -p "$SBND_DATA/hyperons/dev/selection"
root -b -l -q 'selection.C()'