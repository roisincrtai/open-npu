"""Extract a single ASCII pretoken and XS dimensions from the immutable fixture."""
import json
from pathlib import Path
import re
import subprocess
import unittest

ROOT = Path("submodules/miira-llm/share")


class MiiraTests(unittest.TestCase):
    def test_xs(self):
        config = (ROOT/"config/default/config_miira.yaml").read_text()
        block = config.split("\nmiira-xs:\n",1)[1].split("\n#",1)[0]
        fields = dict(re.findall(r"^  (\w+):\s+(\w+)",block,re.M))
        self.assertEqual(fields["lattice_modulus_map"],"cauchy")
        self.assertEqual(fields["lattice_argument_map"],"hyperbolic")
        shape = [fields[key] for key in ("d_model","lattice_d_e","lattice_d_r","lattice_d_m","lattice_K")]
        path = ROOT/"tokenizer/pretrained/tokenizer-bpe-qwen-3_5/bpe.json"
        vocab = json.loads(path.read_text())
        ranks = {(bytes(l),bytes(r)):i for i,(l,r) in enumerate(vocab["merges"])}
        pieces = [bytes([x]) for x in b"OpenNPU"]
        while len(pieces)>1:
            rank,i = min((ranks.get(pair,len(ranks)),i)
                         for i,pair in enumerate(zip(pieces,pieces[1:])))
            if rank == len(ranks):
                break
            pieces[i:i+2] = [pieces[i]+pieces[i+1]]
        ids = [vocab["vocabulary"][p.decode()] for p in pieces]
        self.assertEqual(ids,[4841,45,6126])
        subprocess.run(["build/miira-xs",*shape,*map(str,ids)], check=True, timeout=120)
