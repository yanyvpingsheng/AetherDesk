// Offline build helper. Fingerprint the host contracts, never the PE image,
// timestamp or package version. A new payload may share the host's ABI.
#include "Contract.h"
#include "../scene/Api.h"
#include "../mods/ModApi.h"
#include <fstream>

int main(){
    constexpr uint32_t interfaces[]={
        sizeof(deskhot::contract),
        qscene::apiId,sizeof(qscene::Api),sizeof(qscene::Source),sizeof(qscene::Look),
        sizeof(qscene::Frame),sizeof(qscene::Eye),
        deskmod::Version,sizeof(deskmod::Api),sizeof(deskmod::Frame),
        sizeof(deskmod::Eye),sizeof(deskmod::Output)
    };
    std::ofstream output("hot/build/UpdateABI.bin",std::ios::binary|std::ios::trunc);
    output.write(reinterpret_cast<const char*>(interfaces),sizeof(interfaces));
    output.write(reinterpret_cast<const char*>(deskhot::contract),sizeof(deskhot::contract));
    output.close();
    return output?0:1;
}
