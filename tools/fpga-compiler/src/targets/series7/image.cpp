#include "device.hpp"
#include <filesystem>
#include <iomanip>

namespace series7 {
namespace {
using Frame=std::array<uint32_t,101>;
constexpr Id noop=0x20000000, sync=0xaa995566;
constexpr Id cmd=4, far=1, fdri=2, id=12;
constexpr Id type1=0x30000000, type2=0x50000000;

// Extended Hamming parity. The 101 words fill the non-parity addresses
// ending at 0xfff, with holes for the 0x400 and 0x800 parity columns.
unsigned ecc(const Frame& f) {
    unsigned code=0;
    for(unsigned w=0;w<101;++w) {
        uint32_t bits=f[w];
        if(w==50) bits&=~0x1fffu;
        unsigned base=32*w+(w<7?0x1320:w<38?0x1340:0x1360);
        while(bits) {
            unsigned bit=__builtin_ctz(bits);
            bits&=bits-1;
            code^=base+bit;
        }
    }
    return code^(__builtin_parity(code&4095)<<12);
}
// Each data word is followed by the low five register address bits.
Id update(Id crc,Id reg,Id word) {
    uint64_t bits=(uint64_t(reg&31)<<32)|word;
    for(int i=0;i<37;++i,bits>>=1)
        crc=(crc>>1)^(((bits^crc)&1)?0x82f63b78u:0);
    return crc;
}
struct Writer {
    std::ofstream out;
    Id crc=0;
    explicit Writer(const string& path):out(path,std::ios::binary) {
        out.exceptions(std::ios::badbit|std::ios::failbit);
    }
    void word(Id w) {
        unsigned char bytes[4]={uint8_t(w>>24),uint8_t(w>>16),uint8_t(w>>8),uint8_t(w)};
        out.write(reinterpret_cast<char*>(bytes),4);
    }
    void data(Id reg,Id w) {
        word(w);
        crc=(reg==cmd && w==7)?0:update(crc,reg,w);
    }
    void write(Id reg,Id w) {word(type1|(reg<<13)|1);data(reg,w);}
    void idle(int cycles) {while(cycles--) word(noop);}
};
Id read_word(std::istream& in) {
    unsigned char b[4];
    if(!in.read(reinterpret_cast<char*>(b),4)) throw runtime_error("truncated packet");
    return Id(b[0])<<24|Id(b[1])<<16|Id(b[2])<<8|b[3];
}
}

void Device::image(const string& binary,const string& report) {
    std::ofstream text(report+"/features.txt");
    text.exceptions(std::ios::badbit|std::ios::failbit);
    std::map<Id,Frame> used;
    for(auto& [t,key]:selected) {
        auto& tile=tiles[t];
        text<<tile.name<<"."<<key<<"\n";
        for(int code:tile.type->bits.at(key)) {
            unsigned loc=std::abs(code)-1,minor=loc/4096,offset=loc%4096;
            if(minor>=tile.frames || offset>=32*tile.words || tile.offset+offset/32>=101)
                throw runtime_error("invalid frame coordinate "+tile.name+"."+key);
            Id addr=tile.base+minor,word=tile.offset+offset/32,mask=1u<<(offset%32);
            auto& data=frames.at(addr)[word];
            auto& assigned=used[addr][word];
            if((assigned&mask) && bool(data&mask)!=(code>0))
                throw runtime_error("contradictory feature "+tile.name+"."+key+" "+to_string(code));
            assigned|=mask;
            if(code>0) data|=mask;
        }
    }
    text.close();
    vector<Id> addresses;
    Id last=none;
    for(auto& [addr,frame]:frames) {
        if(last!=none && (last>>17)!=(addr>>17)) addresses.insert(addresses.end(),2,none);
        if(frame[50]&0x1fff) throw runtime_error("feature in ECC field");
        frame[50]|=ecc(frame);
        addresses.push_back(addr);last=addr;
    }
    addresses.insert(addresses.end(),2,none);
    if(addresses.size()*101>0x7ffffff) throw runtime_error("configuration too large");
    Writer w(binary+".tmp");
    for(unsigned i=0;i<8;++i) w.word(~0u);
    w.word(0xbb);w.word(0x11220044);w.word(~0u);w.word(~0u);w.word(sync);w.idle(1);
    w.write(16,0); // WBSTAR
    w.write(cmd,0);w.idle(1);
    w.write(cmd,7);w.idle(2);
    w.write(17,0); // TIMER
    w.write(9,0x02003fe5);w.write(14,0); // COR0, COR1
    w.write(id,idcode);
    w.write(cmd,9);w.idle(1);
    w.write(6,0x401);w.write(5,0x501);
    w.write(6,0);w.write(24,0);w.idle(8);
    w.write(far,addresses.front());w.write(cmd,1);w.idle(1);
    w.word(type1|(fdri<<13));w.word(type2|Id(addresses.size()*101));
    Frame zero{};
    for(Id addr:addresses) for(auto word:addr==none?zero:frames.at(addr)) w.data(fdri,word);
    w.write(0,w.crc);w.idle(2);
    w.write(cmd,10);w.idle(1);w.write(cmd,3);w.idle(100);
    w.write(cmd,5);w.idle(1);w.write(0,w.crc);w.idle(2);
    w.write(cmd,13);w.idle(32);
    w.out.close();
    verify(binary+".tmp");
    std::cerr<<selected.size()<<" features, "<<frames.size()<<" configuration frames, "
             <<std::filesystem::file_size(binary+".tmp")<<" native bytes\n";
}

// Reparse the binary as packets. Independently walk the device frame map
// and compare every word, including inter-row padding and ECC fields.
void Device::verify(const string& file,bool compare) {
    std::ifstream in(file,std::ios::binary);
    for(unsigned i=0;i<13;++i) {
        Id expected=i==8?0xbb:i==9?0x11220044:i==12?sync:~0u;
        if(read_word(in)!=expected) throw runtime_error("invalid sync sequence");
    }
    Id crc=0,addr=none;
    bool part=false,armed=false,payload=false,start=false,done=false;
    unsigned checks=0,trailer=0;
    while(in.peek()!=EOF) {
        auto op=read_word(in);
        if(op==noop) {if(done) ++trailer;continue;}
        if(done || (op&0xf8000000)!=type1) throw runtime_error("invalid packet");
        Id reg=(op>>13)&0x3fff;
        if(reg==fdri) {
            auto bulk=read_word(in);
            if(!armed || !part || payload || (op&2047) || (bulk&0xf8000000)!=type2 || addr!=frames.begin()->first)
                throw runtime_error("invalid FDRI sequence");
            auto it=frames.begin();
            unsigned pad=0,count=bulk&0x7ffffff;
            if(count%101) throw runtime_error("incomplete frame");
            while(count) {
                Frame data{};
                for(auto& v:data) {v=read_word(in);crc=update(crc,fdri,v);}
                if(pad) {
                    if(data!=Frame{}) throw runtime_error("bad row padding");
                    --pad;
                } else {
                    if(it==frames.end() || ecc(data)!=(data[50]&8191))
                        throw runtime_error("invalid frame or ECC");
                    if(compare && data!=it->second)
                        throw runtime_error("frame readback mismatch");
                    it->second=data;
                    auto row=it->first>>17;
                    ++it;
                    if(it==frames.end() || (it->first>>17)!=row) pad=2;
                }
                count-=101;
            }
            if(it!=frames.end() || pad) throw runtime_error("missing frames");
            payload=true;
        } else {
            if((op&2047)!=1) throw runtime_error("bad register count");
            Id v=read_word(in);
            if(reg==0) {
                if(v!=crc || !payload) throw runtime_error("packet CRC mismatch");
                ++checks;
            }
            crc=reg==cmd && v==7?0:update(crc,reg,v);
            if(reg==id) {
                if(part || v!=idcode) throw runtime_error("invalid part ID");
                part=true;
            }
            if(reg==far) addr=v;
            if(reg==cmd && v==1) armed=true;
            if(reg==cmd && v==5) start=payload && checks==1;
            if(reg==cmd && v==13) {
                if(!start || checks!=2) throw runtime_error("premature DESYNC");
                done=true;
            }
        }
    }
    if(!done || checks!=2 || trailer!=32) throw runtime_error("missing startup sequence");
}
}
