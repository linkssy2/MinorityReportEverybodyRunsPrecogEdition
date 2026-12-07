#include "common/pc_save_text.h"
#include <cassert>
#include <cstdio>
#include <vector>
int main() {
    using namespace pc_save_text;
    std::vector<uint8_t> memory(address + sizeof(original) + 8, 0xa5);
    std::memcpy(memory.data()+address,original,sizeof(original));
    const auto before=memory;
    assert(Apply(memory.data()));
    assert(std::strcmp(reinterpret_cast<char*>(memory.data()+address),replacement)==0);
    for(size_t i=0;i<memory.size();++i)if(i<address||i>=address+sizeof(original))assert(memory[i]==before[i]);
    const auto patched=memory;assert(!Apply(memory.data())&&memory==patched);
    memory=before;memory[address]='X';const auto mismatch=memory;
    assert(!Apply(memory.data())&&memory==mismatch);
    std::puts("PASS exact original guard, PC replacement, neighboring bytes, idempotence and mismatched-build rejection.");
}
