#pragma once
#include <ATen/ATen.h>
#include <torch/csrc/jit/api/module.h>
// -1 restores the OPENNPU_DEVICE environment selection.
extern "C" int opennpu_select_device(int index);
namespace opennpu {
using at::Tensor;
enum class Target { host, simulator, device };
Target target(const std::string& name);
struct Stats { uint64_t cycles=0, submissions=0, products=0, ops=0, bytes=0; };
extern thread_local Stats stats;
Tensor integer_mm(Tensor a,Tensor b,Target target);
Tensor matmul(Tensor a,Tensor b,Target target);
torch::jit::Module compile(const torch::jit::Module&,Target);
}
