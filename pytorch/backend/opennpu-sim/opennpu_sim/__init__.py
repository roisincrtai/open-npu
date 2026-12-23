"""Import once to register both torch.compile inference targets."""
import operator
import torch
from torch.nn import functional as F
from .native import integer_mm, multiply, record, stats

__all__ = ["integer_mm", "stats"]


class Interpreter(torch.fx.Interpreter):
    def __init__(self, graph, clocked):
        super().__init__(graph)
        self.clocked = clocked

    def eligible(self, a, b):
        return (a.device.type == b.device.type == "cpu" and a.dtype == b.dtype and
                a.dtype in (torch.float32,torch.bfloat16,torch.float16) and
                a.numel() and b.numel() and
                not (torch.is_grad_enabled() and (a.requires_grad or b.requires_grad)) and
                torch.isfinite(a).all() and torch.isfinite(b).all())

    def call_function(self, target, args, kwargs):
        if target is F.linear and len(args)>=2:
            a,w = args[:2]
            if self.eligible(a,w):
                bias = args[2] if len(args)>2 else kwargs.get("bias")
                result = multiply(a,w.t(),self.clocked)
                return result if bias is None else result+bias
        if target in (operator.matmul,torch.matmul,torch.mm,torch.bmm) and len(args)==2 and not kwargs:
            a,b = args
            if a.ndim>=2 and b.ndim>=2 and self.eligible(a,b):
                return multiply(a,b,self.clocked)
        if target is torch.addmm and len(args)==3 and not kwargs:
            bias,a,b = args
            if self.eligible(a,b):
                return multiply(a,b,self.clocked)+bias
        record("host_calls")
        return super().call_function(target,args,kwargs)

    def call_method(self, target, args, kwargs):
        if target in ("matmul","mm","bmm") and len(args)==2 and not kwargs:
            return self.call_function(getattr(torch,target),args,{})
        return super().call_method(target,args,kwargs)


def _backend(clocked):
    def build(gm, example_inputs):
        record("graphs")
        def run(*args):
            return Interpreter(gm,clocked).run(*args)
        return run
    return build


torch._dynamo.register_backend(_backend(False),name="opennpu")
torch._dynamo.register_backend(_backend(True),name="opennpu-sim")
