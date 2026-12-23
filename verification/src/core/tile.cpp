#include "tile.hpp"
#include <cassert>
#include <iostream>
#include <random>

int main() {
    Tile tile;
    std::mt19937 rng(42);
    for (int m=1; m<=8; ++m) for (int n=1; n<=8; ++n) {
        int32_t reference[64]{};
        tile.tick(true,false,-1,-1,0);
        for (int k=0; k<17; ++k) {
            int8_t a[8]{}, b[8]{};
            for (int i=0; i<8; ++i) {
                if (i<m) a[i]=int8_t(rng());
                if (i<n) b[i]=int8_t(rng());
                tile.tick(false,false,i,-1,a[i]);
                tile.tick(false,false,-1,i,b[i]);
            }
            tile.tick(false,false,-1,-1,0);
            tile.tick(false,true,-1,-1,0);
            for (int i=0; i<64; ++i) {
                reference[i]+=a[i/8]*b[i%8];
                assert(tile.lanes[i].acc==uint32_t(reference[i]));
            }
        }
    }
    vector_lane v;
    v.data=0x7fffffff; v.capture=1; v.eval(); v.edge();
    v.capture=0; v.data=1; v.eval(); assert(v.sum==0x80000000u);
    tile.lanes[0].acc=0xffffffff;
    tile.tick(false,false,0,0,1);
    tile.tick(false,true,-1,-1,0);
    assert(tile.lanes[0].acc==0);
    std::cout << "8x8 tile: 64 edge shapes, 69632 partial sums, stalls and wrap passed\n";
}
