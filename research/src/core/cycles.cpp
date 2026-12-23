#include "system.hpp"
#include "budget.hpp"
#include <iomanip>
#include <cassert>

int main(int argc,char** argv) {
    bool comparison=argc>1 && std::string(argv[1])=="--compare";
    if(comparison) { ++argv; --argc; }
    double mhz=argc>1 ? std::stod(argv[1]) : 100.;
    if(!(mhz>0 && mhz<=10000)) return 1;
    for(auto d:{study::Design{1,8,.1,4,400,600,.5},study::Design{1,16,.15,4,400,600,.5},
                 study::Design{1,64,.25,4,400,600,.5},study::Design{64,64,1.2,2,400,600,.5},
                 study::Design{208,64,1.2,4,400,600,.5}}) {
        std::cout<<"Ideal lanes="<<d.lanes()<<" MHz="<<d.ghz*1000<<" peak_TOPS="<<d.tops()<<'\n';
    }
    std::cout<<"Compiled Micro RTL at assumed "<<mhz<<" MHz.\n"
             <<"M,N,K,cycles,MAC_steps,DMA_bytes,device_us,useful_GOPS";
    if(comparison) std::cout<<",A100_min_us,H100_min_us";
    std::cout<<'\n';
    for(unsigned m:{1,8,32,64}) {
        unsigned n=128,k=128,b=m*k,len=b+k*n,size=m*n*4;
        npu::Image image(std::max(len,size),1);
        npu::Device d;
        d.run({{1,0,0,0,len},{3,len,0,b,m,n,k},{2,0,len,0,size}},image);
        for(unsigned i=0;i<size;++i) assert(image[i]==(i%4?0:k));
        double ops=2.*m*n*k,time=d.cycles/mhz;
        assert(d.transferred==len+size && d.steps==((m+7)/8)*(n/8)*k);
        auto floor=[&](double tops,double tb){return std::max(ops/tops,d.transferred/tb)/1e6;};
        std::cout<<m<<','<<n<<','<<k<<','<<d.cycles<<','<<d.steps<<','<<d.transferred<<','
                 <<std::setprecision(9)<<time<<','<<ops/time/1000;
        if(comparison) std::cout<<','<<floor(624,2.039)<<','<<floor(1979,3.35);
        std::cout<<'\n';
    }
}
