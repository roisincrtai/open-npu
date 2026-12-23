"""Download the pinned TinyStories test data, never repository code."""
import hashlib
from pathlib import Path
import urllib.request

REVISION = "77f1b168e219585646439073245fe87e56b3023e"
ROOT = Path("build/models-data/tinystories")
FILES = {
    "config.json":"ff74c30d5ebb5ab1da0f2ea479adf7197c504b42b5522a858c334ab91ed4958c",
    "pytorch_model.bin":"07f9609ea882b8163ff3b23d40e2b82cb715d409631beb15c84b164f3877dae7",
    "special_tokens_map.json":"98412137ae43c77f8af52eb51b19c3536d3242cb55339167d841005fa94a23b7",
    "tokenizer.json":"f6ed3d307010c244c22aeffbde05f419cf277c23e64cf98b673cac5449cfeff5",
    "tokenizer_config.json":"3d76da0fd37493fbfcd3f0fa9757753d31f92e1779ebd9130809b45546a60261",
}


def fetch():
    ROOT.mkdir(parents=True,exist_ok=True)
    for name,digest in FILES.items():
        path = ROOT/name
        if not path.exists():
            url = f"https://huggingface.co/roneneldan/TinyStories-1M/resolve/{REVISION}/{name}"
            with urllib.request.urlopen(url,timeout=90) as response:
                data = response.read()
            if hashlib.sha256(data).hexdigest()!=digest:
                raise RuntimeError(f"download mismatch for {name}")
            path.write_bytes(data)
        if hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
            raise RuntimeError(f"unexpected local {name}")
    print("TinyStories-1M fixture verified",REVISION)


if __name__=="__main__":
    fetch()
