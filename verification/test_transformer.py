import math
import subprocess
import unittest
from verification.reference.integer import projection


def linear(x, n, seed):
    w = [[(7*i+3*j+i*j+seed)%9-4 for j in range(n)] for i in range(len(x[0]))]
    return projection(x, w, [0]*n, 2)


def add(x, y):
    return [[a+b for a,b in zip(u,v)] for u,v in zip(x,y)]


class TransformerTests(unittest.TestCase):
    def test_layer_outputs(self):
        x = [[1,3,-2,4],[-2,1,1,2],[4,3,-1,0]]
        q,k,v = (linear(x,4,i) for i in range(3))
        context = []
        for i, query in enumerate(q):
            weights = [math.exp(sum(a*b for a,b in zip(query,key))/2) for key in k[:i+1]]
            context.append([round(sum(a*b for a,b in zip(weights,col))/sum(weights))
                            for col in zip(*v[:i+1])])
        residual = add(x,linear(context,4,3))
        relu = [[max(0,y) for y in row] for row in linear(residual,9,4)]
        output = add(residual,linear(relu,4,5))
        expected = dict(q=q,k=k,v=v,residual=residual,relu=relu,output=output)
        result = subprocess.check_output(["build/transformer"], text=True)
        for line in result.splitlines():
            label,*values = line.split()
            self.assertEqual(list(map(int,values)),sum(expected.pop(label),[]))
        self.assertFalse(expected)
