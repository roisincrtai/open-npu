# Linux workload tests

Follow the [visible VM and device-only C++ setup](../../simulator/src/Scriptable-MacVM/endpoint/README.md). The simulator runs compiled RTL and firmware on macOS. The Linux client sends jobs to the driver via ioctl. Run from the visible guest console as root in /root/opennpu-client.

```sh
export LIBTORCH=$PWD/build/torch
make -f driver/linux/guest.mk install-stats
bash tests/pytorch/data.sh
bash tests/pytorch/run.sh
bash tests/pytorch/show-results.sh
```

The download script checks the [CIFAR-10 binary archive](https://www.cs.toronto.edu/~kriz/cifar.html) against the publisher's checksum and verifies model SHA-256 digests from pinned [GPT-2](https://huggingface.co/openai-community/gpt2/tree/607a30d783dfa663caf39e06633721c8d4cfcd7e) and [SmolLM](https://huggingface.co/HuggingFaceTB/SmolLM-135M/tree/1d461723eec654e65efdc40cf49301c89c0c92f4) revisions. It extracts safetensors metadata with jq. No model or dataset is redistributed.

## CIFAR-10

Each input is reduced to 48 RGB features by averaging non-overlapping 8 × 8 patches. The 48 → 16 → 10 MLP uses ReLU, cross-entropy and one epoch of SGD at learning rate 0.07, seed 483. Batch size is 64 with a final batch of 16. Each of four threads uses its own PCI slot, consumes a disjoint shard and submits five matrix products per step. The two forward products, hidden gradient and two weight gradients run as INT8 products with INT32 accumulation. Linux handles the loss, activation, quantization, bias gradients, reduction and FP32 master weight updates. The barrier before updating parameters ensures all replicas read the same weights. This tests data parallelism over PCI. It does not use a peer-to-peer collective.

The program prints cumulative training loss and top-1 accuracy every 100 batches, the test metrics before and after the epoch and actual per-slot RTL cycles. Evaluation runs on a single device. The test requires all five products per shard and lower held-out loss. From build/workloads use `../mlp 1` for one slot or `../mlp 4` for four.

## CNN and tiny vision transformer

The two vision tests take the first 4,096 CIFAR-10 training images and first 1,024 test images. Average pooling gives 4 × 4 RGB inputs. A shared 2 × 2 stride-two filter produces eight channels. The CNN flattens the four ReLU activations per channel for the ten-class head. Tiny ViT uses the filter as patch embedding, adds learned positions and applies a pre-normalized, single-head residual attention block and an 8 → 16 → 8 GELU feed-forward block. The flattened four patch tokens feed the classifier.

Both tests use seed 483, one pass, batch size 64 and four independent groups of 16. The SGD learning rates are 0.08 and 0.025 respectively. Each device executes matrix operations during the forward pass and LibTorch backward pass. Linux combines gradients and updates the shared parameters. The tests require finite gradients, active device counters and improved held-out loss. The reported counts include both evaluations. To rerun individually, use `../vision cnn` or `../vision vit` in build/workloads.

## Language models

Each matrix operation uses four PCI slots. Projections split output columns and attention splits heads. Linux concatenates each result in order. Aggregate cycles sum every slot, while critical cycles sum the longest slot at each barrier. Each adapter streams all layers of one pinned checkpoint. The two-token prompt is “Hello world”. The program calculates a single next-token distribution. Linux computes normalization, activations, masks, positional operations, softmax and sampling. All projection, attention and vocabulary matrix products go through PCI on the accelerated path. The second pass is compared with the same model in CPU FP32. The pass criterion requires finite logits, the expected product count, nonzero cycles and cosine similarity above 0.90. Greedy token identity is reported separately. This check is not an accuracy benchmark.

GPT-2 uses 12 layers, learned positions and GELU. SmolLM-135M uses 30 layers, rotary embeddings, grouped-query attention and gated SiLU. The adapters support these specific weight layouts. The separate TinyStories test generates three tokens.

Use the saved Linux output with `bash tests/pytorch/show-results.sh`. The [combined log capture](../../docs/screenshots/linux-inference.png) and the [main results](../../README.md#linux-end-to-end-results) show the hardware query, training run and inference logs. They come from an ARM64 Ubuntu guest with 4 GiB RAM.
