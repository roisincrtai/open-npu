# PyTorch inference

Import [opennpu_sim](opennpu-sim/) to register two CPU inference backends with `torch.compile`. Both execute commands through the C++ shared library. `opennpu` runs the functional instruction simulator. `opennpu-sim` executes the same descriptors on the clocked RTL model. There is no physical device driver.

From the Open-NPU root, use `make torch-env torch` to install the pinned Python dependencies into `build/venv` using uv and build the native library. For a project-local import, add `pytorch/backend/opennpu-sim` to PYTHONPATH. Alternatively install the package with `uv pip install --python build/venv/bin/python -e pytorch/backend/opennpu-sim`. Set `OPENNPU_LIBRARY` to the absolute path of `build/libopennpu.so` if installed away from this source tree.

```python
import torch
import opennpu_sim

net = torch.nn.Sequential(torch.nn.Linear(8, 12), torch.nn.GELU(),
                          torch.nn.Linear(12, 5)).eval()
compiled = torch.compile(net, backend="opennpu-sim")
with torch.inference_mode():
    output = compiled(torch.randn(2, 8))
print(output, opennpu_sim.stats())
```

The FX interpreter lowers supported CPU linear, dense matrix multiply, batched multiply and simple addmm calls. It uses symmetric dynamic INT8 with a scale per left row and right column. C++ splits M, N and K into tiles, submits LOAD, GEMM and STORE and accumulates split reductions modulo 2³². PyTorch rescales the results, adds biases and handles unsupported operations. This is approximate floating-point inference. Integer tests compare raw INT32 results exactly. Grad-enabled operations requiring gradients remain on the host. `stats()` counts matrix products, submissions, simulated cycles and host function calls since the last `stats(reset=True)`. Graph breaks and operations outside captured graphs are outside these counters.

## Trained model run

```sh
make torch-test
make llm-data
make llm
make -j4 full-test
```

The data target retrieves the five checksum-pinned assets for [TinyStories-1M](https://huggingface.co/roneneldan/TinyStories-1M/tree/77f1b168e219585646439073245fe87e56b3023e) under ignored build storage. No model data is redistributed. The loader uses local files, a weights-only checkpoint and no remotely supplied implementation code. For another compatible local checkpoint run `make llm CHECKPOINT=/absolute/model/directory`. Model support depends on graph capture, CPU operators, available memory and quantization tolerance.

The validation script compares next-token logits for the same prefixes without a KV cache. The functional and clocked results must agree exactly. Eager logit cosine must exceed 0.9. With the default prompt the emulator generated “Once upon a time, there was”. The three greedy IDs matched eager PyTorch (11, 612, 373). The clocked path executed 705 submissions per step, 915 matrix products overall and 39,158,459 device cycles. This is evidence for one model and prompt. No wall-clock speedup or general accuracy result is implied.
