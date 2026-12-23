#!/bin/bash
set -euxo pipefail
export LIBTORCH=${LIBTORCH:-$PWD/build/torch}
make -f tests/pytorch/Makefile.inc -j2 build/mlp build/decoder build/vision build/operator-chip
for slot in 0 1 2 3; do OPENNPU_DEVICE=$slot build/operator-chip opennpu; done
(cd build/workloads && OPENNPU_DEVICE=0 ../mlp 4 | tee training.log)
for model in cnn vit; do
    (cd build/workloads && ../vision "$model" | tee "$model.log")
done
bash tests/pytorch/infer.sh gpt2
bash tests/pytorch/infer.sh smol
