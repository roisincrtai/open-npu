#include "gates.hpp"
#include "chip.h"
#include <memory>
#include <fstream>
#include <map>
#include <array>
using Word=uint64_t;
struct Scan {
    Gates gates;
    struct Bit {std::string field; unsigned shift;};
    std::vector<Bit> inputs,outputs;
    std::map<std::string,Word> in,out;
    unsigned edges=0;
    std::unique_ptr<rtl_opennpu_device> rtl;
    Scan(const char* circuit,const char* ports,bool compare):gates(circuit) {
        if(compare) rtl=std::make_unique<rtl_opennpu_device>();
        std::ifstream file(ports);
        std::string kind,label;
        while(file>>kind>>label) {
            auto bracket=label.find('[');
            assert(bracket!=std::string::npos && (kind=="in" || kind=="out"));
            auto shift=std::stoul(label.substr(bracket+1));
            assert(shift<64);
            (kind=="in"?inputs:outputs).push_back({label.substr(0,bracket),unsigned(shift)});
        }
        assert(inputs.size()>100 && outputs.size()>100);
        in["reset"]=1;edge();in["reset"]=0;
    }
    void edge() {
        for(auto& p:inputs) gates.tick((in[p.field]>>p.shift)&1,0);
        unsigned value=gates.tick(0,1);
        out.clear();
        for(auto& p:outputs) {
            out[p.field]|=Word(value)<<p.shift;
            value=gates.tick(0,0);
        }
        if(rtl) {
            // Differential check on the combined top. Capture happens before
            // the rising edge, including while an AXI response is stalled.
#define DRIVE(p) rtl->p=in[#p]
            DRIVE(reset); DRIVE(req_valid); DRIVE(cpl_ready); DRIVE(bar_page);
            DRIVE(completer); DRIVE(req0); DRIVE(req1); DRIVE(req2); DRIVE(data);
            DRIVE(awready); DRIVE(wready); DRIVE(bvalid); DRIVE(arready);
            DRIVE(rvalid); DRIVE(rlast); DRIVE(bresp); DRIVE(rresp); DRIVE(rdata);
            DRIVE(local_id); DRIVE(remote_id); DRIVE(tx_lanes); DRIVE(tx_ready);
            DRIVE(rx_valid); DRIVE(rx_symbols); DRIVE(rx_width);
#undef DRIVE
            rtl_opennpu_device_eval(rtl.get());
#define CHECK(p) if(rtl->p!=out.at(#p)) throw std::runtime_error(std::string(#p)+" differs at edge "+std::to_string(edges))
            CHECK(req_ready); CHECK(cpl_valid); CHECK(cpl0); CHECK(cpl1); CHECK(cpl2);
            CHECK(payload); CHECK(complete); CHECK(error); CHECK(irq); CHECK(awvalid);
            CHECK(wvalid); CHECK(wlast); CHECK(bready); CHECK(arvalid); CHECK(rready);
            CHECK(awaddr); CHECK(araddr); CHECK(awlen); CHECK(arlen); CHECK(awsize);
            CHECK(arsize); CHECK(awprot); CHECK(arprot); CHECK(awburst); CHECK(arburst);
            CHECK(wdata); CHECK(wstrb); CHECK(tx_valid); CHECK(tx_symbols); CHECK(tx_width);
            CHECK(rx_ready);
#undef CHECK
            rtl_opennpu_device_edge(rtl.get());
        }
        ++edges;
    }
};
using Cmd=std::array<unsigned,8>;
const std::array<Cmd,3> job={Cmd{1,0,0,0,2},Cmd{3,4,0,1,1,1,1},Cmd{2,0,4,0,4}};
template<class Queue> void submit(Scan& s,const Queue& commands) {
    auto& d=s.in;
    d["cmd_valid"]=1;
    unsigned n=0;
    for(auto& q:commands) {
        unsigned i=0;
        for(auto key:{"op","dst","a","b","m","n","k","shift"}) d[std::string("cmd_")+key]=q[i++];
        d["cmd_last"]=++n==commands.size();
        s.edge();
        assert(s.out.at("cmd_ready"));
    }
    d["cmd_valid"]=0;
}
void compute(Scan& s,bool axi) {
    auto& d=s.in;
    auto& o=s.out;
    d["capacity"]=4096;d["tx_lanes"]=1;
    d["host_ready"]=1;d["arready"]=1;d["awready"]=1;d["wready"]=1;
    d["rdata"]=0x03fe;d["rlast"]=1;
    submit(s,job);
    Word result=0;
    unsigned bytes=0,reads=0;
    for(unsigned n=0;n<512;++n) {
        // The first two host reads are sequential, with no external stalls.
        d["host_byte"]=reads?3:254;
        s.edge();
        assert(!o.at("fault"));
        if(o.at("finished")) {
            assert(bytes==4 && uint32_t(result)==uint32_t(-6) && o.at("mac_steps")==1);
            return;
        }
        if(axi) {
            if(o.at("rready") && d["rvalid"]) d["rvalid"]=0;
            if(o.at("arvalid")) {assert(!o.at("araddr"));d["rvalid"]=1;}
            if(o.at("bready") && d["bvalid"]) d["bvalid"]=0;
            if(o.at("wvalid")) {
                assert(o.at("wstrb")==15 && o.at("wlast"));
                result=o.at("wdata");bytes+=4;d["bvalid"]=1;
            }
        } else {
            if(o.at("read_host")) ++reads;
            if(o.at("store_host")) {
                assert(o.at("host_addr")==bytes);
                result|=o.at("byte_out")<<(8*bytes++);
            }
        }
    }
    throw std::runtime_error("compute timeout");
}
// Hand-computed vectors. The tester only drives the byte DMA interface.
// The decoded queue, FMA, reduction and bias logic do the calculations.
void reductions(Scan& s,const std::string& width="8") {
    auto& d=s.in;
    auto& o=s.out;
    d["reset"]=1;s.edge();d["reset"]=0;
    std::vector<unsigned char> data={
        1,2,3,4,255,254,253,252, // A
        2,0,1, 0,1,0, 0,0,1, 1,1,1, // B
        2,0,0,0, 4,0,0,0, 254,255,255,255 // bias
    };
    // AB = [[6,6,8],[-6,-6,-8]]. Bias, then divide by two.
    std::vector<unsigned char> expected={4,5,3,254,255,251};
    std::vector<Cmd> program={{1,0,0,0,32},{3,32,0,8,2,3,4},{4,32,32,20,2,3},
                              {5,56,32,0,6,0,0,1},{2,0,56,0,6},{6,64,0,4,1},{2,6,64,0,8}};
    auto append=[](auto& bytes,Word word) {
        for(unsigned j=0;j<8;++j) bytes.push_back((word>>(8*j))&255);
    };
    // The packed operands are independent of the fixed INT8 tensor tile.
    // Use ones except for the low lane of A, which is -1.
    unsigned a=0,b=0;
    int result=0;
    if(width=="1.58") {a=240;b=242;result=3;}
    else {
        unsigned bits=std::stoul(width);
        unsigned lanes=32/bits;
        for(unsigned j=0;j<lanes;++j) b|=1u<<(bits*j);
        if(bits==1) a=b-1;
        else a=b|unsigned((Word(1)<<bits)-1);
        result=int(lanes)-2;
    }
    append(data,(Word(b)<<32)|a);
    program.insert(program.begin()+5,Cmd{1,0,32,0,8});
    append(expected,Word(result));
    struct Vector { Word a,b,product; };
    const Vector vectors[]={
        {0xc000,0x4200,0xc0c00000}, // -2 * 3, FP16 to FP32
        {0xc000,0x4040,0xc0c00000}, // BF16 to FP32
        {0xc0000001,0x40400000,0xc0c00000}, // TF32 input rounding
        {0xc0000000,0x40400000,0xc0c00000},
        {0xc000000000000000ull,0x4008000000000000ull,0xc018000000000000ull},
        {Word(-2),3,Word(-6)}
    };
    unsigned format=0;
    for(auto v:vectors) {
        program.push_back({1,72,unsigned(data.size()),0,16});
        append(data,v.a);append(data,v.b);
        program.push_back({9,88,72,80,1,++format});
        program.push_back({2,unsigned(expected.size()),88,0,8});
        append(expected,v.product);
    }
    submit(s,program);
    size_t read=0,written=0;
    for(unsigned n=0;n<4096;++n) {
        d["host_ready"]=(n%7)!=2;
        d["host_byte"]=read<data.size()?data[read]:0;
        s.edge();
        assert(!o.at("fault") && !o.at("trap"));
        if(o.at("read_host")) {
            assert(o.at("host_addr")==read && read<data.size());
            ++read;
        }
        if(o.at("store_host")) {
            assert(o.at("host_addr")==written && written<expected.size());
            assert(o.at("byte_out")==expected[written]);
            ++written;
        }
        if(o.at("finished")) {
            assert(written==expected.size() && read==data.size());
            std::cout<<"PASS 2x4x3 GEMM, bias, requantization, packed DOT, six WDOT modes and DMA stalls\n";
            return;
        }
    }
    throw std::runtime_error("reduction timeout");
}
void pci(Scan& s) {
    auto& d=s.in;
    d["completer"]=0x77;
    d["req1"]=0x0123ab0f;
    auto request=[&](bool write,unsigned addr,unsigned data) {
        d["req_valid"]=1;d["req2"]=0x80000000u+addr;
        d["req0"]=write?0x40000001:1;d["data"]=data;
        s.edge();assert(s.out.at("req_ready"));d["req_valid"]=0;
    };
    request(true,0x20000,0x03fe);
    unsigned count=0;
    for(auto q:job) {
        for(unsigned j=0;j<8;++j) request(true,32+4*j,q[j]);
        request(true,64,++count==3);
    }
    for(unsigned i=0;i<512;++i) {
        s.edge();assert(!s.out.at("error"));
        if(s.out.at("complete")) break;
    }
    assert(s.out.at("complete"));
    request(false,0x20000,0);
    s.edge();
    for(unsigned i=0;i<3;++i) {
        s.edge();
        assert(s.out.at("cpl_valid") && !s.out.at("req_ready"));
        assert(s.out.at("payload")==uint32_t(-6));
    }
}
void device(Scan& s) {
    auto& d=s.in;
    auto& o=s.out;
    constexpr unsigned base=0x94000000;
    d["bar_page"]=base>>18;
    d["completer"]=0x4567;
    d["tx_lanes"]=4;
    d["req1"]=0x1234ab0f;
    auto request=[&](unsigned off,bool write,unsigned value) {
        d["req_valid"]=1;d["req2"]=base+off;
        d["req0"]=write?0x40000001:1;d["data"]=value;
        s.edge();assert(o.at("req_ready"));d["req_valid"]=0;
    };
    auto write=[&](unsigned off,unsigned value) {request(off,true,value);};
    auto read=[&](unsigned off,unsigned expected,bool supported=true) {
        request(off,false,0);
        for(unsigned n=0;n<3;++n) {
            d["cpl_ready"]=n==2;s.edge();
            assert(o.at("cpl_valid") && !o.at("req_ready"));
            assert(o.at("cpl0")==(supported?0x4a000001:0x0a000000));
            assert(o.at("cpl1")==(supported?0x45670004:0x45672000));
            assert(o.at("cpl2")==(0x1234ab00|(supported?off&127:0)));
            assert(o.at("payload")==expected);
        }
        d["cpl_ready"]=0;
    };
    auto launch=[&] {
        unsigned count=0;
        for(auto q:job) {
            for(unsigned j=0;j<8;++j) write(32+4*j,q[j]);
            write(64,++count==job.size());
        }
    };
    read(0,0x55504e4f);read(28,0x10f0);read(76,80);read(80,8);
    read(0x40000,0,false);assert(o.at("error") && o.at("irq"));
    write(12,1);read(4,1);
    write(64,1);read(4,5);write(12,1);
    write(68,3);read(4,5);write(12,1);
    // Match the decimal GB limit used by the host backing store.
    constexpr Word capacity=80000000000ull;
    write(72,capacity>>32);write(68,unsigned(capacity));launch();
    for(unsigned n=0;n<256;++n) {
        s.edge();assert(!o.at("arvalid") && !o.at("awvalid"));
        if(o.at("error")) break;
    }
    assert(o.at("irq") && o.at("error"));
    write(12,1);read(4,1);
    // Last aligned beat. Stall AW until W has retired.
    constexpr Word address=capacity-8;
    write(72,address>>32);write(68,unsigned(address));
    read(72,address>>32);read(68,unsigned(address));
    launch();
    d["arready"]=1;d["wready"]=1;d["rdata"]=0x03fe;d["rlast"]=1;
    bool got_r=false,got_w=false,got_aw=false,got_b=false;
    for(unsigned n=0;n<512;++n) {
        s.edge();assert(!o.at("error"));
        if(o.at("complete")) break;
        if(o.at("arvalid")) {
            assert(!got_r && o.at("araddr")==address);
            d["rvalid"]=1;
        }
        if(o.at("rready") && o.at("arvalid")==0 && d["rvalid"]) {
            got_r=true;d["rvalid"]=0;
        }
        if(o.at("awvalid")) {
            assert(o.at("awaddr")==address && !got_aw);
            if(d["awready"]) {got_aw=true;d["bvalid"]=1;}
        }
        if(o.at("wvalid")) {
            assert(got_r && !got_w && !got_aw && o.at("wstrb")==15);
            assert(o.at("wdata")==uint32_t(-6) && o.at("wlast"));
            got_w=true;d["awready"]=1;
        }
        if(o.at("bready") && d["bvalid"]) {
            got_b=true;d["bvalid"]=0;
        }
    }
    assert(o.at("complete") && o.at("irq") && got_b && got_aw);
    read(4,2);read(16,6);read(20,1);
    write(12,1);read(4,1);assert(!o.at("irq"));
    std::cout<<"PASS relocated BAR to 38-bit AXI GEMM, bounds, IRQ, stalled completions and restart\n";
}
// Two instances of the same configured chip. Each owns a separate RAM,
// monitor and queue. A single registered wire stage connects TX to RX.
void peers(Scan& a,Scan& b) {
    auto issue=[](Scan& s,unsigned id,unsigned other,const std::vector<Cmd>& commands) {
        auto& d=s.in;
        d.clear();d["reset"]=1;s.edge();d["reset"]=0;
        d["local_id"]=id;d["remote_id"]=other;d["tx_lanes"]=4;
        d["bar_page"]=0x2000;d["req1"]=0x0123450f;d["req0"]=0x40000001;
        d["req_valid"]=1;
        unsigned n=0;
        for(auto& q:commands) {
            for(unsigned j=0;j<8;++j) {
                d["data"]=q[j];d["req2"]=0x80000020+4*j;s.edge();
                assert(s.out.at("req_ready"));
            }
            d["data"]=++n==commands.size();d["req2"]=0x80000040;s.edge();
            assert(s.out.at("req_ready"));
        }
        d["req_valid"]=0;
    };
    issue(a,7,9,{{1,0,0,0,2},{3,4,0,1,1,1,1},{7,0,4,0,4}});
    issue(b,9,7,{{8,0,32,0,4},{2,4,32,0,4}});
    auto& x=a.in;auto& y=b.in;
    x["arready"]=1;x["rdata"]=0x03fe;x["rlast"]=1;
    y["awready"]=1;y["wready"]=1;
    unsigned symbols=0;
    bool stored=false;
    for(unsigned n=0;n<768;++n) {
        x["tx_ready"]=!y["rx_valid"] && n%5!=0;
        a.edge();b.edge();
        assert(!a.out.at("error") && !b.out.at("error"));
        if(a.out.at("rready") && x["rvalid"]) x["rvalid"]=0;
        if(a.out.at("arvalid")) x["rvalid"]=1;
        if(b.out.at("rx_ready") && y["rx_valid"]) y["rx_valid"]=0;
        if(a.out.at("tx_valid") && x["tx_ready"]) {
            y["rx_width"]=a.out.at("tx_width");
            y["rx_symbols"]=a.out.at("tx_symbols");
            y["rx_valid"]=1;
            assert(y["rx_width"]==4);
            ++symbols;
        }
        if(b.out.at("bready") && y["bvalid"]) y["bvalid"]=0;
        if(b.out.at("wvalid")) {
            assert(!stored && b.out.at("awvalid") && !b.out.at("awaddr"));
            assert(b.out.at("wstrb")==240 && b.out.at("wdata")==0xfffffffa00000000ull);
            y["bvalid"]=1;stored=true;
        }
        if(a.out.at("complete") && b.out.at("complete")) {
            assert(stored && symbols==16 && a.out.at("irq") && b.out.at("irq"));
            std::cout<<"PASS two configured chips, PCIe queue to AXI read, GEMM, open-link and AXI write\n";
            return;
        }
    }
    throw std::runtime_error("peer timeout");
}
void rack(Scan& s) {
    auto& d=s.in;
    d["ports"]=8; d["chips"]=16;d["valid"]=1;
    d["header0"]=0x40000002; d["requester0"]=0x010000ff;
    d["window0"]=0x8007f000;d["frame0"]=0x007f0123456789abull;
    s.edge();
    assert(s.out.at("stalled")==128 && !s.out.at("accepted"));
    d["ready7"]=32768;s.edge();
    assert(s.out.at("accepted")==1 && s.out.at("delivered")==128);
    assert(s.out.at("out7")==d["frame0"] && s.out.at("addr7")==0x9000f000);
    d["window0"]=0;s.edge();assert(s.out.at("rejected")==1);
}
int main(int argc,char** argv) {
    assert(argc==4 || argc==5);
    std::string top=argv[1];
    Scan s(argv[2],argv[3],top=="opennpu_device");
    if(top=="opennpu") {compute(s,false);reductions(s,argc==5?argv[4]:"8");}
    else if(top=="opennpu_axi") compute(s,true);
    else if(top=="opennpu_pcie") pci(s);
    else if(top=="opennpu_device") {
        device(s);
        Scan peer(argv[2],argv[3],true);
        peers(s,peer);
    }
    else if(top=="rack_switch") rack(s);
    else return 2;
    std::cout<<"PASS reconstructed "<<top<<" via scan, "<<s.edges<<" functional edges\n";
}
