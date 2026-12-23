// Select one checked-in hardware implementation for the requested product.
#include <fstream>
#include <iostream>
#include <string>

int main(int argc,char** argv) {
    std::string type=argc==2 ? argv[1] : "";
    if(type!="1" && type!="1.58" && type!="3" && type!="4" && type!="8" && type!="16" && type!="32") {
        std::cerr<<"Invalid precision\n";
        return 2;
    }
    std::ifstream rtl("rtl/compute/packed/"+type+".sv");
    if(!rtl || !(std::cout<<rtl.rdbuf())) return 1;
}
