#include "system.hpp"
#include <fstream>
#include <iterator>

static npu::Image read_file(const char* name) {
    std::ifstream input(name,std::ios::binary);
    if (!input) throw std::runtime_error("input open failed");
    return {std::istreambuf_iterator<char>(input),{}};
}

int main(int argc,char** argv) {
    try {
        if (argc<4 || argc>6) throw std::invalid_argument("usage: npu-emu QUEUE INPUT OUTPUT [STALL_PERIOD [TRACE]]");
        auto bytes=read_file(argv[1]);
        auto host=read_file(argv[2]);
        if (bytes.size()%32) throw std::invalid_argument("partial descriptor");
        npu::Queue queue(bytes.size()/32);
        for (size_t i=0; i<bytes.size(); ++i)
            queue[i/32][i/4%8] |= uint32_t(bytes[i]) << (8*(i%4));
        npu::Device device;
        std::ofstream trace;
        if (argc==6) {
            trace.exceptions(std::ios::badbit | std::ios::failbit);
            trace.open(argv[5]);
        }
        device.run(queue,host,argc>=5 ? std::stoul(argv[4]) : 0,argc==6 ? &trace : nullptr);
        std::ofstream output(argv[3],std::ios::binary);
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output.write(reinterpret_cast<const char*>(host.data()),host.size());
        output.close();
        std::cout << "cycles=" << device.cycles << " bytes=" << device.transferred
                  << " steps=" << device.steps << " stalled=" << device.stalls << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
