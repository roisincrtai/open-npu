#include "network.hpp"
#include "inference.hpp"
#include <cassert>

using namespace fabric;
int main() {
    for (unsigned lanes:{1,2,4,8}) {
        Network mesh(1,16,lanes);
        assert(mesh.pairs()==120);
        for (unsigned a=0;a<16;++a) for (unsigned b=0;b<16;++b)
            if (a!=b) assert(mesh.send({a,b,65535,0xdeadbeef}));
        for (unsigned i=0;i<200;++i) {
            mesh.tick(i%3!=0);
            for (unsigned d=0;d<16;++d) while (auto f=mesh.receive(d))
                assert(f->dst==d && f->src!=d && f->data==0xdeadbeef && f->sequence==65535);
        }
        assert(mesh.local==240 && !mesh.remote);
    }
    Network fabric(2);
    unsigned sent[16]{},received[16]{};
    for (int tick=0;tick<8000 && fabric.remote<192;++tick) {
        for (unsigned s=0;s<16;++s) if (sent[s]<12 && fabric.send({s,16,uint16_t(sent[s]),s+100})) ++sent[s];
        fabric.tick(tick>300 && tick%7!=2);
        while (auto f=fabric.receive(16)) {
            assert(f->src<16 && f->dst==16 && f->data==f->src+100);
            assert(f->sequence==received[f->src]++);
        }
    }
    assert(fabric.remote==192 && fabric.blocked);
    for (auto n:received) assert(n==12);
    std::cout << "open-link 120 pairs/node, open-switch delivered " << fabric.remote
              << " contended frames in " << fabric.cycles << " ticks\n";
    // Each NPU computes a disjoint output column and forwards the second shard.
    npu::Runtime left,right;
    npu::Matrix x={{4,-1},{2,3}};
    auto a=left.project(x,{{2},{3}},{1},0);
    auto b=right.project(x,{{-1},{5}},{2},0);
    for (unsigned i=0;i<2;++i) assert(fabric.send({16,0,uint16_t(i),uint8_t(b[i][0])}));
    for (int i=0;i<100;++i) fabric.tick();
    for (int i=0;i<2;++i) {
        auto f=fabric.receive(0);
        assert(f && f->sequence==i);
        a[i].push_back(int8_t(f->data));
    }
    assert(a==npu::Matrix({{6,-7},{14,15}}));
    std::cout << "Two-NPU sharded inference matched\n";
}
