"""Run a local Hugging Face checkpoint through PyTorch and both OpenNPU paths."""
import argparse
import json
import torch
from transformers import AutoModelForCausalLM, AutoTokenizer
import opennpu_sim as npu


@torch.inference_mode()
def generate():
    parser = argparse.ArgumentParser()
    parser.add_argument("checkpoint")
    parser.add_argument("--prompt",default="Once upon a time")
    parser.add_argument("--tokens",type=int,default=3)
    args = parser.parse_args()
    if args.tokens < 1:
        parser.error("--tokens must be positive")
    torch.set_num_threads(1)
    tokenizer = AutoTokenizer.from_pretrained(args.checkpoint,local_files_only=True)
    model = AutoModelForCausalLM.from_pretrained(args.checkpoint,local_files_only=True,
                weights_only=True,attn_implementation="eager").eval()
    ids = tokenizer(args.prompt,return_tensors="pt").input_ids
    fast = torch.compile(model,backend="opennpu",dynamic=False)
    clock = torch.compile(model,backend="opennpu-sim",dynamic=False)
    counters = []
    for _ in range(args.tokens):
        def logits(fn):
            return fn(ids,use_cache=False,return_dict=False)[0][:,-1].float()
        eager = logits(model)
        npu.stats(reset=True)
        reference = logits(fast)
        functional = npu.stats(reset=True)
        result = logits(clock)
        stats = npu.stats(reset=True)
        if not stats.get("cycles") or stats["submissions"] != functional.get("submissions"):
            raise RuntimeError("no matching accelerator submissions")
        torch.testing.assert_close(result,reference,atol=0,rtol=0)
        token = result.argmax(dim=1,keepdim=True)
        cosine = torch.nn.functional.cosine_similarity(result,eager).item()
        if not torch.isfinite(result).all() or cosine < .9:
            raise RuntimeError("unexpected quantization error")
        stats.update(token=token.item(),eager_top=eager.argmax().item(),cosine=cosine)
        counters.append(stats)
        print(json.dumps(stats),flush=True)
        ids = torch.cat((ids,token),dim=1)
    print(tokenizer.decode(ids[0]))
    print("RTL cycles",sum(item["cycles"] for item in counters))


if __name__=="__main__":
    generate()
