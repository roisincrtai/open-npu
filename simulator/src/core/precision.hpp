#pragma once
#include <array>
#include <cstdint>
#include <string>
namespace bits1 {
#include "products/1/product.hpp"
}
namespace bits1_58 {
#include "products/1.58/product.hpp"
}
namespace bits3 {
#include "products/3/product.hpp"
}
namespace bits4 {
#include "products/4/product.hpp"
}
namespace bits8 {
#include "products/8/product.hpp"
}
namespace bits16 {
#include "products/16/product.hpp"
}
namespace bits32 {
#include "products/32/product.hpp"
}

namespace cluster {
template<class Unit> uint64_t packed(uint32_t a,uint32_t b) {
    Unit lane{};
    lane.clear=1;
    lane.eval(); lane.edge();
    lane.clear=0; lane.enable=1; lane.a=a; lane.b=b;
    lane.eval();
    if(lane.invalid) throw std::runtime_error("invalid input");
    lane.edge();
    return lane.acc;
}
inline unsigned dot(const std::string& width) {
    if(width=="1") return packed<bits1::product>(~0u,~0u);
    if(width=="1.58") return packed<bits1_58::product>(242,242);
    if(width=="3") return packed<bits3::product>(0x09249249,0x09249249);
    if(width=="4") return packed<bits4::product>(0x11111111,0x11111111);
    if(width=="8") return packed<bits8::product>(0x01010101,0x01010101);
    if(width=="16") return packed<bits16::product>(65537,65537);
    if(width=="32") return packed<bits32::product>(1,1);
    throw std::invalid_argument("precision");
}
}
