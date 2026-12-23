import unittest
import torch
import opennpu_sim as npu


class BackendTests(unittest.TestCase):
    def setUp(self):
        torch.manual_seed(7)
        npu.stats(reset=True)

    def test_integer_tails_and_split_k(self):
        a = torch.randint(-128,128,(65,481),dtype=torch.int8)
        b = torch.randint(-128,128,(129,481),dtype=torch.int8).t()
        ref = a.int()@b.int()
        for clocked in (False,True):
            self.assertTrue(torch.equal(npu.integer_mm(a,b,clocked),ref))
        self.assertEqual(npu.stats()["submissions"],16)
        with self.assertRaises(ValueError):
            npu.integer_mm(a,a)

    @torch.no_grad()
    def test_dense_graph(self):
        model = torch.nn.Sequential(torch.nn.Linear(8,12),torch.nn.GELU(),torch.nn.Linear(12,5)).eval()
        x = torch.randn(2,3,8)
        for backend in ("opennpu","opennpu-sim"):
            npu.stats(reset=True)
            compiled = torch.compile(model,backend=backend,fullgraph=True)
            result = compiled(x)
            torch.testing.assert_close(result,model(x),rtol=0.03,atol=0.008)
            self.assertEqual(npu.stats()["matrix_products"],2)
            self.assertEqual(bool(npu.stats()["cycles"]),backend=="opennpu-sim")
            self.assertGreater(npu.stats()["host_calls"],0)

    @torch.no_grad()
    def test_broadcast_and_zero(self):
        def fn(x,y):
            return x@y
        compiled = torch.compile(fn,backend="opennpu-sim",fullgraph=True)
        a,b = torch.randn(2,1,3,7),torch.randn(1,3,7,5)
        torch.testing.assert_close(compiled(a,b),fn(a,b),atol=.07,rtol=.04)
        self.assertTrue(torch.equal(compiled(a*0,b),fn(a*0,b)))
        self.assertEqual(npu.stats()["matrix_products"],12)

    def test_autograd_stays_on_host(self):
        net = torch.nn.Linear(5,3)
        x = torch.randn(2,5,requires_grad=True)
        torch.compile(net,backend="opennpu-sim")(x).sum().backward()
        self.assertIsNotNone(x.grad)
        self.assertNotIn("matrix_products",npu.stats())
