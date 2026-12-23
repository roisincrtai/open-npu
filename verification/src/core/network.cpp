#include "network.hpp"
#include "inference.hpp"
#include <cassert>

using namespace fabric;
static void rack() {
    // All directed off-node pairs through a single eight-port switch.
    unsigned checked=0;
    for(unsigned i=0;i<128;++i) for(unsigned j=0;j<128;++j) {
        auto p=posted_write({i,j,7,0xface},8,16);
        if(i/16==j/16) {assert(p.rejected && !p.forward);continue;}
        assert(p.forward && !p.rejected && p.egress==j/16 && p.translated==0x90000000+(j%16)*4096);
        for(unsigned bad=0;bad<6;++bad) {
            auto corrupted=p;
            if(bad==0) corrupted.dw0^=1;
            if(bad==1) corrupted.dw1^=1u<<24;
            if(bad==2) corrupted.dw2^=1u<<31;
            if(bad==3) corrupted.dw2|=4;
            if(bad==4) corrupted.payload^=1ull<<56;
            if(bad==5) corrupted.payload^=1ull<<48;
            corrupted.eval();
            assert(corrupted.rejected && !corrupted.forward && !corrupted.translated && !corrupted.data);
        }
        ++checked;
    }
    assert(checked==14336);
    auto invalid=posted_write({0,5,0,1},2,2);
    assert(invalid.rejected);
    Network rack(8,2);
    for(unsigned port=0;port<7;++port)
        for(unsigned i=0;i<4;++i) assert(rack.send({port*2,15,uint16_t(i),port}));
    for(unsigned i=0;i<28;++i) {
        rack.tick(false);
        assert(!rack.receive(15));
        rack.tick(true);
        auto word=rack.receive(15);
        assert(word && word->data==i%7 && word->sequence==i/7 && word->dst==15);
    }
    assert(rack.remote==28 && rack.blocked==28);
    std::cout<<"PASS PCIe NTB 14336 peer routes, isolation, stalls and seven-way fairness\n";
}
int main() {
    rack();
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
