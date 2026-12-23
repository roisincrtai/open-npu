#pragma once
#include "lowering.hpp"
#include <charconv>
#include <istream>
namespace oncc {
inline Program parse(std::istream& source) {
    std::string op,precision,token;
    source>>op>>precision;
    if((op!="gemm" && op!="linear") || precision!="i8")
        throw std::invalid_argument("expected gemm i8 M K N or linear i8 M K N SHIFT");
    auto number=[&]() {
        uint32_t v=0;
        if(!(source>>token)) throw std::invalid_argument("missing dimension or shift");
        auto end=token.data()+token.size();
        auto r=std::from_chars(token.data(),end,v);
        if(r.ec!=std::errc{} || r.ptr!=end) throw std::invalid_argument("invalid integer "+token);
        return v;
    };
    auto m=number(), k=number(), n=number();
    std::optional<uint32_t> shift;
    if(op=="linear") shift=number();
    if(source>>token) throw std::invalid_argument("extra operand "+token);
    return lower(m,k,n,shift);
}
}
