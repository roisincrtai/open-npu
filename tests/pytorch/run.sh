#!/bin/bash
set -euxo pipefail
export LIBTORCH=${LIBTORCH:-$PWD/build/torch}
make -f tests/pytorch/Makefile.inc -j2 build/mlp build/decoder
(cd build/workloads && OPENNPU_DEVICE=0 ../mlp 4 | tee training.log)
bash tests/pytorch/infer.sh gpt2
bash tests/pytorch/infer.sh smol
