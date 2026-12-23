import math
import subprocess
import unittest
from verification.reference.integer import projection


def quant(x):
    return min(127,max(-128,round(x)))


def norm(x):
    result = []
    for row in x:
        mean = sum(row)/len(row)
        scale = 8/math.sqrt(sum((a-mean)**2 for a in row)/len(row)+1e-5)
        result.append([quant(scale*(a-mean)) for a in row])
    return result


def linear(x,n,seed):
    w = [[(13*i+7*j+5*i*j+seed)%11-5 for j in range(n)] for i in range(len(x[0]))]
    return projection(x,w,[0]*n,3)


def add(x,y):
    return [[quant(a+b) for a,b in zip(u,v)] for u,v in zip(x,y)]


def gelu(x):
    t = x/8
    return quant(x*(1+math.tanh(math.sqrt(2/math.pi)*(t+0.044715*t**3)))/2)


def reference(causal):
    if causal:
        x = [[(token*(j+3)+j)%17-8 for j in range(8)] for token in (2,5,1,7)]
    else:
        patches = [[base+offset-8 for offset in (0,1,4,5)] for base in (0,2,8,10)]
        x = [[1]*8] + linear(patches,8,10)
    x = [[a+(i+j)%5-2 for j,a in enumerate(r)] for i,r in enumerate(x)]
    q,k,v = [linear(norm(x),8,i) for i in (1,2,3)]
    context = []
    for i,query in enumerate(q):
        row = []
        size = i+1 if causal else len(x)
        for start in (0,4):
            scores = [sum(a*b for a,b in zip(query[start:start+4],key[start:start+4]))/128
                      for key in k[:size]]
            weights = [math.exp(s-max(scores)) for s in scores]
            for j in range(start,start+4):
                row.append(quant(sum(w*r[j] for w,r in zip(weights,v))/sum(weights)))
        context.append(row)
    hidden = add(x,linear(context,8,4))
    ff = [[gelu(a) for a in row] for row in linear(norm(hidden),32,5)]
    out = norm(add(hidden,linear(ff,8,6)))
    logits = linear([out[-1 if causal else 0]],17 if causal else 5,7)
    return sum(context+hidden+out+logits,[])


class ModelTests(unittest.TestCase):
    def test_patch_and_causal(self):
        rows = subprocess.check_output(["build/models"], text=True).splitlines()
        self.assertEqual(len(rows),2)
        for line,kind in zip(rows,("ViT","GPT-2")):
            name,*values = line.split()
            self.assertEqual(name,kind)
            self.assertEqual(list(map(int,values)),reference(kind=="GPT-2"))
