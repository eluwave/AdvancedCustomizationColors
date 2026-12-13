#define NOMINMAX
#include "bundle.hpp"
#include <cassert>
using namespace bundle;
int wmain(int argc,wchar_t** argv) {
    requireValid(argc==5);
    auto pak=read(argv[1]), sig=read(argv[2]);
    Key key{};
    random(key.data(),ULONG(key.size()));
    Bytes plain(4);
    auto n=ULONG(pak.size());
    memcpy(plain.data(),&n,4);
    plain.insert(plain.end(),pak.begin(),pak.end());
    plain.insert(plain.end(),sig.begin(),sig.end());
    auto sealed=crypt(key,plain,true);
    requireValid(crypt(key,sealed,false)==plain);
    for(size_t offset:{size_t(0),size_t(4),size_t(16),sealed.size()-1}){
        sealed[offset]^=1;
        bool rejected=false;
        try{crypt(key,sealed,false);}catch(const std::runtime_error&){rejected=true;}
        requireValid(rejected);
        sealed[offset]^=1;
    }
    write(argv[3],sealed.data(),sealed.size());
    std::ofstream header(argv[4]);
    header<<"static constexpr bundle::Key releaseKey={";
    for(auto byte:key)header<<unsigned(byte)<<",";
    header<<"};\n";header.close();requireValid(bool(header));
}
