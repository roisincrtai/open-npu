"""Zero-copy pointers for the synchronous C++ inference bridge."""
from collections import Counter
import ctypes as ct
from functools import lru_cache
import os
from pathlib import Path
import threading
import torch

_counts = Counter()
_lock = threading.Lock()


def record(key, value=1):
    with _lock:
        _counts[key] += value


def stats(reset=False):
    with _lock:
        snapshot = dict(_counts)
        if reset:
            _counts.clear()
        return snapshot


@lru_cache(maxsize=1)
def _load():
    path = os.environ.get("OPENNPU_LIBRARY")
    if not path:
        path = next((p/"build/libopennpu.so" for p in Path(__file__).resolve().parents
                     if (p/"build/libopennpu.so").is_file()), None)
    if not path:
        raise RuntimeError("Run make torch and set OPENNPU_LIBRARY to build/libopennpu.so")
    fn = ct.CDLL(str(path)).opennpu_mm
    fn.argtypes = [ct.c_void_p]*3 + [ct.c_uint32]*3 + [ct.c_int, ct.POINTER(ct.c_uint64)]
    fn.restype = ct.c_int
    return fn


def integer_mm(a, b, clocked=True):
    if (a.ndim != 2 or b.ndim != 2 or a.shape[1] != b.shape[0] or
            any(t.device.type != "cpu" or t.dtype != torch.int8 for t in (a,b))):
        raise ValueError("expected compatible 2D CPU INT8 tensors")
    m,k = a.shape
    n = b.shape[1]
    if min(m,k,n) <= 0 or max(m,k,n) >= 2**32:
        raise ValueError("unsupported matrix size")
    a,b = a.contiguous(),b.contiguous()
    result = torch.empty((m,n),device="cpu",dtype=torch.int32)
    counts = (ct.c_uint64*2)()
    status = _load()(a.data_ptr(),b.data_ptr(),result.data_ptr(),m,k,n,clocked,counts)
    if status:
        raise RuntimeError(f"OpenNPU submission failed ({status})")
    record("cycles",counts[0])
    record("submissions",counts[1])
    record("matrix_products")
    return result


def multiply(x, y, clocked):
    # Apply one scale per activation row and one per weight column.
    a,b = x.float(),y.float()
    sx = a.abs().amax(dim=-1,keepdim=True)/127
    sy = b.abs().amax(dim=-2,keepdim=True)/127
    sx = torch.where(sx>0,sx,1.)
    sy = torch.where(sy>0,sy,1.)
    aq = (a/sx).round().clamp(-127,127).to(torch.int8)
    bq = (b/sy).round().clamp(-127,127).to(torch.int8)
    if b.ndim == 2:
        product = integer_mm(aq.reshape(-1,a.shape[-1]),bq,clocked)
        product = product.reshape(*a.shape[:-1],b.shape[-1])
    else:
        batch = torch.broadcast_shapes(a.shape[:-2],b.shape[:-2])
        lhs = aq.expand(*batch,*aq.shape[-2:]).flatten(0,-3)
        rhs = bq.expand(*batch,*bq.shape[-2:]).flatten(0,-3)
        product = torch.stack([integer_mm(l,r,clocked) for l,r in zip(lhs,rhs)])
        product = product.reshape(*batch,a.shape[-2],b.shape[-1])
    return (product.float()*sx*sy).to(x.dtype)
