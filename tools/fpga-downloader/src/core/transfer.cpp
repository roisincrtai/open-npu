#include "rtl.hpp"
#include <termios.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>

class UART {
    fpga_uart dut{};
    opennpu_board board{};
    bool integrated=false;
    int fd=-1;
    termios saved{};
    void tick(int level,int n) {
        if(integrated) {
            board.rx=level;
            while(n--) { board.eval(); board.edge(); }
            board.eval();
            dut.tx=board.tx;
            return;
        }
        dut.rx=level;
        while(n--) { dut.eval(); dut.edge(); }
        dut.eval();
    }
    void send(unsigned byte) {
        if(fd>=0) {
            uint8_t c=byte;
            if(write(fd,&c,1)!=1) throw std::runtime_error("serial write");
            return;
        }
        tick(0,217);
        for(int i=0;i<8;++i) tick((byte>>i)&1,217);
        tick(1,217);
    }
    unsigned receive() {
        if(fd>=0) {
            pollfd ready{fd,POLLIN,0};
            uint8_t c;
            if(poll(&ready,1,1000)!=1 || read(fd,&c,1)!=1) throw std::runtime_error("UART timeout");
            return c;
        }
        if(dut.tx) throw std::runtime_error("missing start bit");
        unsigned b=0;
        for(int i=0;i<8;++i) { tick(1,217); b|=dut.tx<<i; }
        tick(1,217);
        if(!dut.tx) throw std::runtime_error("missing stop bit");
        tick(1,217);
        return b;
    }
public:
    explicit UART(const std::string& port) {
        if(port=="board-rtl") {integrated=true;tick(1,4);board.reset_n=1;tick(1,4);return;}
        if(port=="rtl") {dut.reset=1;tick(1,4);dut.reset=0;return;}
        if(port.rfind("/dev/",0)!=0) throw std::runtime_error("expected serial device");
        fd=open(port.c_str(),O_RDWR|O_NOCTTY|O_CLOEXEC);
        if(fd<0 || tcgetattr(fd,&saved)) throw std::runtime_error("cannot open serial port");
        auto t=saved;
        cfmakeraw(&t);
        cfsetspeed(&t,B115200);
        t.c_cflag|=CLOCAL|CREAD;
        t.c_cflag&=~(CSTOPB|CRTSCTS);
        if(tcsetattr(fd,TCSAFLUSH,&t)) throw std::runtime_error("serial configuration");
    }
    ~UART() {if(fd>=0){tcsetattr(fd,TCSANOW,&saved);close(fd);}}
    unsigned execute() {
        send('G');
        if(receive()!=6) throw std::runtime_error("board did not accept GO");
        for(unsigned i=0;i<10000;++i) {
            send('S');
            auto status=receive();
            if(status==0xa5 || status==0xe1) return status;
            if(status!=1) throw std::runtime_error("bad board status");
        }
        throw std::runtime_error("board did not finish");
    }
    unsigned get(unsigned addr) {send('R');send(addr>>8);send(addr);return receive();}
    void put(unsigned addr,uint8_t byte) {
        send('W');send(addr>>8);send(addr);send(byte);
        if(receive()!=6 || get(addr)!=byte) throw std::runtime_error("write/read mismatch");
    }
};
static std::string arg(const char* key,const char* fallback="") {
    return getenv(key)?getenv(key):fallback;
}
int main() try {
    auto mode=arg("FPGA_MODE","test"), path=arg("FPGA_FILE");
    if(mode=="test") {
        UART uart("rtl");
        for(unsigned addr:{0u,254u,255u,256u,32767u,65535u})
            for(unsigned byte:{0,1,87,128,255}) uart.put(addr,byte);
        for(unsigned i=0;i<256;++i) uart.put(256+i,i);
        for(unsigned i=0;i<256;++i) if(uart.get(256+i)!=i) return 1;
        std::cout<<"PASS compiled FPGA UART upload, readback and download, 25 MHz / 115200 baud\n";
        return 0;
    }
    if(mode=="image-test") {
        std::ifstream in(path,std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
        if(bytes.size()!=8193+16 || bytes[8192]!=4) throw std::runtime_error("bad projection image");
        UART board("board-rtl");
        // Unused descriptor slots need no initialization. Every meaningful
        // byte enters via the physical RX signal and is read back over TX.
        for(unsigned i=0;i<bytes.size();++i)
            if(i<32*5 || i>=8192) board.put(i,bytes[i]);
        if(board.execute()!=0xa5 || board.get(8193)!=6 || board.get(8194)!=254)
            throw std::runtime_error("compiled serial projection mismatch");
        std::cout<<"PASS oncc FPGA image -> serial loader -> fused projection -> TX [6,-2]\n";
        return 0;
    }
    if(mode=="board-test") {
        UART board("board-rtl");
        // Program a LOAD, a signed INT8 GEMM and a STORE over the actual RX pin.
        uint32_t commands[]={1,0,0,0,2,0,0,0, 3,4,0,1,1,1,1,0, 2,0,4,0,4,0,0,0};
        for(unsigned i=0;i<sizeof(commands);++i)
            board.put(i,commands[i/4]>>(8*(i%4)));
        board.put(8192,2);
        board.put(8193,254); board.put(8194,3);
        if(board.execute()!=0xa5 || board.get(8193)!=250 || board.get(8194)!=255 ||
            board.get(8195)!=255 || board.get(8196)!=255) throw std::runtime_error("serial GEMM failed");
        board.put(32,99);
        if(board.execute()!=0xe1) throw std::runtime_error("invalid opcode accepted");
        board.put(32,3);board.put(8193,7);board.put(8194,6);
        if(board.execute()!=0xa5 || board.get(8193)!=42 || board.get(8194)!=0)
            throw std::runtime_error("serial recovery failed");
        std::cout<<"PASS serial board RTL, signed GEMM -6, rejected opcode and recovery 42\n";
        return 0;
    }
    auto port=arg("FPGA_PORT");
    if(port=="rtl" || port=="board-rtl" || port.empty()) throw std::invalid_argument("select a physical UART");
    if(mode=="run") {
        UART uart(port);
        if(uart.execute()!=0xa5) throw std::runtime_error("board reported a fault");
        std::cout<<"Board completed the staged command queue\n";
    } else if(mode=="upload") {
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        auto n=in.tellg();
        if(n<=0 || n>65536) throw std::invalid_argument("expected 1 to 65536 bytes");
        in.seekg(0);
        std::vector<uint8_t> data(n);
        if(!in.read(reinterpret_cast<char*>(data.data()),n)) return 1;
        UART uart(port);
        for(unsigned i=0;i<data.size();++i) uart.put(i,data[i]);
        std::cout<<"Verified "<<n<<" uploaded bytes\n";
    } else if(mode=="download") {
        size_t used=0;
        auto count=arg("FPGA_BYTES","256");
        auto n=std::stoul(count,&used);
        if(used!=count.size() || !n || n>65536) throw std::invalid_argument("byte count");
        UART uart(port);
        std::vector<uint8_t> data(n);
        for(unsigned i=0;i<n;++i) data[i]=uart.get(i);
        int fd=open(path.c_str(),O_CREAT|O_EXCL|O_WRONLY,0600);
        if(fd<0 || write(fd,data.data(),n)!=ssize_t(n) || close(fd)) throw std::runtime_error("use a new output file");
        std::cout<<"Downloaded "<<n<<" bytes\n";
    } else return 2;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
