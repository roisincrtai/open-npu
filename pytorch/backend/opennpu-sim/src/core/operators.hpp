#pragma once
#include "backend.hpp"

namespace opennpu {
inline Tensor conv2d(const Tensor& x,const Tensor& w,const std::optional<Tensor>& bias,
                     at::IntArrayRef stride,at::IntArrayRef pad,at::IntArrayRef dilation,
                     int64_t groups,Target mode) {
    if(mode==Target::host || x.dim()!=4 || w.dim()!=4 || groups!=1 ||
       stride.size()!=2 || pad.size()!=2 || dilation.size()!=2)
        return at::conv2d(x,w,bias,stride,pad,dilation,groups);
    TORCH_CHECK(x.size(1)==w.size(1) && (!bias || (bias->dim()==1 && bias->size(0)==w.size(0))));
    auto patches=at::im2col(x,w.sizes().slice(2),dilation,pad,stride);
    auto out=opennpu::matmul(patches.transpose(1,2),w.flatten(1).t(),mode);
    if(bias) out=out+*bias;
    auto size=[&](int i) {
        return (x.size(i+2)+2*pad[i]-dilation[i]*(w.size(i+2)-1)-1)/stride[i]+1;
    };
    return out.transpose(1,2).reshape({x.size(0),w.size(0),size(0),size(1)});
}

inline Tensor attention(Tensor q,Tensor k,Tensor v,Target mode,bool causal=false) {
    TORCH_CHECK(q.dim()>=3 && q.size(-1)>0);
    auto logits=opennpu::matmul(q,k.transpose(-2,-1),mode)/std::sqrt(double(q.size(-1)));
    if(causal) {
        auto mask=at::ones({q.size(-2),k.size(-2)},q.options().dtype(at::kBool)).triu(1);
        logits=logits.masked_fill(mask,-INFINITY);
    }
    return opennpu::matmul(logits.softmax(-1),v,mode);
}
}
