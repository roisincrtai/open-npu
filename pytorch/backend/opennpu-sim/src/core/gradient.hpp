#pragma once
#include "backend.hpp"
#include <torch/csrc/autograd/custom_function.h>

namespace opennpu {
// Straight-through estimator. Quantize the two derivative products with the
// same policy as forward, then reduce any broadcast dimensions in LibTorch.
struct MatrixProduct : torch::autograd::Function<MatrixProduct> {
    using Context=torch::autograd::AutogradContext;
    using List=torch::autograd::variable_list;
    static Tensor forward(Context* ctx,Tensor a,Tensor b,Target target) {
        ctx->save_for_backward({a,b});
        ctx->saved_data["device"]=target==Target::device;
        return opennpu::matmul(a,b,target);
    }
    static List backward(Context* ctx,List grads) {
        auto mode=ctx->saved_data.at("device").toBool()?Target::device:Target::simulator;
        auto args=ctx->get_saved_variables();
        auto a=args[0], b=args[1], g=grads.at(0);
        Tensor da,db;
        if(ctx->needs_input_grad(0))
            da=opennpu::matmul(g,b.transpose(-2,-1),mode).sum_to_size(a.sizes());
        if(ctx->needs_input_grad(1)) {
            if(b.dim()==2 && a.dim()>2)
                db=opennpu::matmul(a.reshape({-1,a.size(-1)}).t(),g.reshape({-1,g.size(-1)}),mode);
            else db=opennpu::matmul(a.transpose(-2,-1),g,mode).sum_to_size(b.sizes());
        }
        return {da,db,Tensor()};
    }
};
}
