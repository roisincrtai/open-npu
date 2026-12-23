#include "functional.hpp"

Bytes read_file(const char* path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    require(input.good(), "cannot open input");
    const auto size = input.tellg();
    require(size >= 0, "cannot size input");
    Bytes data(static_cast<size_t>(size));
    input.seekg(0);
    if (size) input.read(reinterpret_cast<char*>(data.data()), size);
    require(input.good(), "cannot read input");
    return data;
}

int main(int argc, char** argv) {
    try {
        require(argc == 4, "usage: open-npu QUEUE HOST_IN HOST_OUT");
        const auto queue = read_file(argv[1]);
        auto host = read_file(argv[2]);
        Bytes local(128 * 1024);
        require(!queue.empty() && queue.size() % 32 == 0, "invalid queue length");
        for (size_t pc = 0; pc < queue.size(); pc += 32) {
            try {
                execute(queue, pc, host, local);
            } catch (const std::runtime_error& error) {
                std::cerr << "command " << pc / 32 << ": ";
                throw;
            }
        }
        std::ofstream output(argv[3], std::ios::binary);
        output.write(reinterpret_cast<const char*>(host.data()), host.size());
        output.close();
        require(output.good(), "cannot write output");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
