#!/bin/bash
set -euxo pipefail
mkdir -p build/workloads
cd build/workloads
download() {
    if [ ! -f "$2" ]; then
        curl -fL --retry 3 "$1" -o "$2.part"
        mv "$2.part" "$2"
    fi
}
download https://cave.cs.toronto.edu/kriz/cifar-10-binary.tar.gz cifar.tgz
echo 'c32a1d4ab5d03f1284b67883e8d87530  cifar.tgz' | md5sum -c -
tar -xzvf cifar.tgz
model() {
    base=https://huggingface.co/$2/resolve/$3
    download "$base/model.safetensors" "$1.safetensors"
    echo "$4  $1.safetensors" | sha256sum -c -
    download "$base/tokenizer.json" "$1.json"
    n=$(od -An -tu8 -N8 "$1.safetensors")
    test "$n" -lt 10000000
    tail -c+9 "$1.safetensors" | head -c "$n" > "$1.header" || test "$?" -eq 141
    jq -r 'to_entries[] | select(.key != "__metadata__") | [.key,.value.dtype,.value.data_offsets[],(.value.shape|length),.value.shape[]] | @tsv' "$1.header" > "$1.tsv"
    head -5 "$1.tsv"
    jq '.model.vocab | [.Hello,."Ġworld",."Ġis"]' "$1.json"
}
model gpt2 openai-community/gpt2 607a30d783dfa663caf39e06633721c8d4cfcd7e 248dfc3911869ec493c76e65bf2fcf7f615828b0254c12b473182f0f81d3a707
model smol HuggingFaceTB/SmolLM-135M 1d461723eec654e65efdc40cf49301c89c0c92f4 c7a387d6fe81ca6dd304aeb809bda3932ff1bbef3ca41c9484502f2f448dc093
