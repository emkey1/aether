#!/bin/bash
# cv1b-20261212, the solve on the scoring Mac: cv1-20261212/run.sh with this batch's tasks (the same card, coverage
# note, asks, solvers and grader). Re-run to continue.
#   bash training/distill/cv1b-20261212/run.sh
BATCH=cv1b-20261212 exec bash "$(dirname "$0")/../cv1-20261212/run.sh" "$@"
