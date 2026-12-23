#!/bin/bash
set -euo pipefail
cd /root/opennpu-client/build/workloads
for name in gpt2 smol; do
    case "$name" in
        gpt2) model="GPT-2 (124M)" ;;
        smol) model="SmolLM (135M)" ;;
    esac
    printf '\n\033[1;36m%s    /    4 PCI devices    /    Linux inference log\033[0m\n' "$model"
    jq -r '.model.vocab | "Prompt   Hello world     IDs   " + (.Hello|tostring) + "  " + (."Ġworld"|tostring)' "$name.json"
    test "$(grep -c '^/dev/opennpu[0-3] ' "$name.log")" -eq 4
    cat "$name.log"
    grep -q "^PASS $name PCI inference" "$name.log"
    token=$(sed -n 's/.*next_id=\([0-9]*\).*/\1/p' "$name.log")
    jq -r --argjson token "$token" '.model.vocab | to_entries[] | select(.value==$token) | "Next token   " + (.key|@json)' "$name.json"
done
