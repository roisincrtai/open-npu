#!/bin/bash
set -euo pipefail
cd build/workloads
case "${1:-}" in
    smol|gpt2) model=$1 ;;
    *) echo "usage: bash tests/pytorch/infer.sh gpt2|smol" >&2; exit 2 ;;
esac
opennpu-stats
echo "Prompt   Hello world"
read -r hello world < <(jq -er '.model.vocab | [.Hello,."Ġworld"] | @tsv' "$model.json")
../decoder "$model" "$hello" "$world" | tee "$model.log"
token=$(sed -n 's/.*next_id=\([0-9]*\).*/\1/p' "$model.log")
jq -er --argjson token "$token" '.model.vocab | to_entries[] | select(.value==$token) | "Next token   " + (.key|@json)' "$model.json"
opennpu-stats
