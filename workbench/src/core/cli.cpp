#include <filesystem>
#include <unistd.h>
#include <iostream>
#include <set>
#include <string>
#include <vector>

int main(int argc,char** argv) try {
    namespace fs=std::filesystem;
    auto bin=fs::canonical(argv[0]).parent_path();
    std::string action=argc>1 ? argv[1] : "live";
    const std::set<std::string> targets={"oncc","cluster","verify","full-test","compile","cpu","soc","tile",
        "fpga-eval","eval-vpk180","eval-agilex7","eval-haps200","peer-test","pcie-test","fma-test","burst-test","uart-test","rack-test","products","firmware","network","demo","cycles","socket-test","guest-test","models",
        "torch-test","llm","model-run","transformer","fpga","transfer","budget","silicon","study"};
    if (action=="live" || action=="settings") {
        auto executable=bin/"Open-NPU.app/Contents/MacOS/npu";
        execl(executable.c_str(),executable.c_str(),action.c_str(),nullptr);
    } else if (action=="oncc" && argc>2) {
        auto executable=bin/"oncc";
        execv(executable.c_str(),argv+1);
    } else if (action=="compile" && argc>2) {
        auto executable=bin/"npu-vlog";
        execv(executable.c_str(),argv+1);
    } else if (action=="products" && argc==3) {
        fs::current_path(bin.parent_path());
        if (!std::set<std::string>{"1","1.58","3","4","8","16","32"}.count(argv[2])) return 2;
        execlp("make","make","product",("PRECISION="+std::string(argv[2])).c_str(),nullptr);
    } else if (targets.count(action) && argc==2) {
        fs::current_path(bin.parent_path());
        execlp("make","make",action.c_str(),nullptr);
    } else {
        std::cout<<"npu live settings";
        for(const auto& name:targets) std::cout<<" "<<name;
        std::cout<<"\n";
        return action=="--help" ? 0 : 2;
    }
    perror("launch");
    return 1;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
