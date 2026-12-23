# PyTorch integration

| Path | Responsibility |
|---|---|
| [backend/src/core](backend/src/core/) | Shared graph rewriting, operator lowering, autograd and tiling |
| [backend/opennpu](backend/opennpu/src/core/transport.hpp) | PCI submissions to the Linux driver |
| [backend/opennpu-sim](backend/opennpu-sim/src/core/transport.hpp) | Direct execution against compiled RTL |
| [tools/src/core](tools/src/core/) | Model CLI and dispatch coverage inventory |
| [tests/pytorch](../tests/pytorch/) | Operator tests, training and pretrained inference |

See the [backend guide](backend/README.md) for build, execution and numerical limits.
