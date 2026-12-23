#!/bin/bash
set -euxo pipefail
export LIBTORCH=${LIBTORCH:-$PWD/build/torch}
make -f testing/linux/Makefile.inc -j2 build/mlp build/decoder
cd build/workloads
head -5 gpt2.tsv
run_model() {
    OPENNPU_DEVICE=$1 ../decoder "$2" $(jq -r '.model.vocab | .Hello,."Ġworld"' "$2.json") | tee "$2.log"
    token=$(sed -n 's/.*next_id=\([0-9]*\).*/\1/p' "$2.log")
    jq --argjson token "$token" '.model.vocab | to_entries[] | select(.value==$token)' "$2.json"
}
OPENNPU_DEVICE=0 ../mlp 4 | tee training.log
run_model 1 gpt2 &
gpt=$!
run_model 2 smol &
smol=$!
status=0
for task in "$gpt" "$smol"; do wait "$task" || status=1; done
exit "$status"
