#include "budget.hpp"
#include <iostream>
#include <iomanip>

int main(int argc,char** argv) {
    try {
        if (argc!=1 && argc!=8) throw std::invalid_argument(
            "usage: budget [clusters side GHz TB/s W mm2 compute_fraction]");
        std::cout << "Analytical limits only. No physical design data.\n"
                  << "lanes  TOPS  ps/cycle  um2/lane  pJ/MAC  ops/B  decode_TOPS  prefill_TOPS\n";
        auto report=[](study::Design d) {
            d.validate();
            std::cout << std::fixed << std::setprecision(4) << d.lanes() << "  " << d.tops()
                      << "  " << d.period_ps() << "  " << d.lane_um2() << "  " << d.mac_pj()
                      << "  " << d.balance() << "  " << d.cold_gemm(1,4096,4096)
                      << "  " << d.cold_gemm(512,4096,4096) << '\n';
        };
        if (argc==8) {
            auto positive=[](const char* text) -> unsigned {
                auto value=std::stoll(text);
                if (value<=0 || value>1000000) throw std::invalid_argument("invalid geometry");
                return unsigned(value);
            };
            report({positive(argv[1]),positive(argv[2]),std::stod(argv[3]),std::stod(argv[4]),
                    std::stod(argv[5]),std::stod(argv[6]),std::stod(argv[7])});
        } else {
            for(auto d:{study::Design{64,64,1.2,2,400,600,.5},study::Design{208,64,1.2,4,400,600,.5}}) {
                double lanes=d.clusters*4096., tops=lanes*.0024;
                auto near=[](double x,double y){return std::abs(x-y)<1e-7;};
                if(!near(d.lanes(),lanes) || !near(d.tops(),tops) || !near(d.period_ps(),1e6/1200.) ||
                   !near(d.lane_um2(),300e6/lanes) || !near(d.mac_pj(),400/tops) || !near(d.balance(),tops/d.bandwidth_tb))
                    throw std::logic_error("budget regression");
                for(unsigned m:{1,512}) {
                    double intensity=2.*m*4096*4096/(4096*4096+5*m*4096);
                    if(!near(d.cold_gemm(m,4096,4096),std::min(tops,intensity*d.bandwidth_tb)))
                        throw std::logic_error("intensity regression");
                }
            }
            report({64,64,1.2,2,400,600,.5});
            report({208,64,1.2,4,400,600,.5});
        }
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
