#pragma once
#include <string>
#include <map>
namespace opennpu {
// Functional schemas only. Never rewrite a mutating or out= overload.
inline const std::map<std::string,std::string> schemas={
    {"linear","a,b,bias"}, {"matmul","a,b"}, {"mm","a,b"}, {"bmm","a,b"},
    {"addmm","bias,a,b,beta,alpha"}, {"addmv","bias,a,b,beta,alpha"},
    {"addbmm","bias,a,b,beta,alpha"}, {"baddbmm","bias,a,b,beta,alpha"},
    {"addr","bias,a,b,beta,alpha"}, {"mv","a,b"}, {"dot","a,b"}, {"vdot","a,b"},
    {"inner","a,b"}, {"outer","a,b"}, {"ger","a,b"},
    {"conv2d","a,b,bias,stride,pad,dilation,groups"},
    {"scaled_dot_product_attention","q,k,v,mask,dropout,causal,scale,gqa"}
};
}
