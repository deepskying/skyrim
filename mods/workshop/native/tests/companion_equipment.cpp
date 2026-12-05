#include "../../../../shared/companion-equipment.h"
#include "../../../durability-manager/native/src/equipment_identity.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <unordered_map>
#include <cstring>
#include <vector>

struct Stream {
    std::vector<char> bytes;
    std::size_t offset=0;
    template<class T> bool WriteRecordData(const T& value) {
        const auto* data=reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(),data,data+sizeof(T));return true;
    }
    template<class T> std::uint32_t ReadRecordData(T& value) {
        if(offset+sizeof(T)>bytes.size()) return 0;
        std::memcpy(&value,bytes.data()+offset,sizeof(T));offset+=sizeof(T);return sizeof(T);
    }
};

int main() {
    using namespace equipment_identity;
    const ItemKey player{0x12EB7, 1, 0x14}, lydia{0x12EB7, 1, 0xA2C94};
    std::unordered_map<ItemKey, float, ItemKeyHash> durability;
    durability[player]=70; durability[lydia]=25;
    assert(durability.size()==2 && durability.at(player)==70 && durability.at(lydia)==25);
    // Ownership is not part of the key: trading the same instance preserves its state.
    const auto transferred=Parse(ItemID(lydia));
    assert(transferred && *transferred==lydia && durability.at(*transferred)==25);
    const auto legacy=Parse("77495:1");
    assert(legacy && legacy->originFormID==0 && legacy->uniqueID==1);
    const ItemKey dynamic{UINT32_MAX,UINT16_MAX,UINT32_MAX};
    assert(Parse(ItemID(dynamic))==dynamic);
    Stream saved;
    assert(WriteKey(&saved,lydia));
    assert(saved.bytes.size()==10);
    assert(ReadKey(&saved,RecordVersion)==lydia);
    // The native loader uses this same reader: versions 1-3 consume exactly six identity bytes,
    // leaving the following durability fields untouched. Version 4 adds the four origin bytes.
    for(std::uint32_t version=1;version<=4;++version) {
        Stream record;
        assert(record.WriteRecordData(lydia.baseFormID));assert(record.WriteRecordData(lydia.uniqueID));
        if(version>=4) assert(record.WriteRecordData(lydia.originFormID));
        const auto identityBytes=record.bytes.size();
        const float wear=25.5F;assert(record.WriteRecordData(wear));
        const auto key=ReadKey(&record,version);
        assert(key && key->originFormID==(version>=4?lydia.originFormID:0));
        float restored=0;assert(record.ReadRecordData(restored)==sizeof(restored)&&restored==wear);
        for(std::size_t length=0;length<identityBytes;++length) {
            Stream truncated;truncated.bytes.assign(record.bytes.begin(),record.bytes.begin()+length);
            assert(!ReadKey(&truncated,version));
        }
    }
    for(const auto* invalid:{"", "1", "1:", ":1", "1:2:", "1:2:3:4", "1:65536", "4294967296:1", "1:1:4294967296", "1:-1", "1:2x", "1:2:3x"})
        assert(!Parse(invalid));
    companion_equipment::State state;
    assert(companion_equipment::Valid(state));
    state.enabled=1;state.count=2;state.members[0]={0xA2C94,1};state.members[1]={0xA2C95,0};
    assert(companion_equipment::Valid(state));
    assert(companion_equipment::Contains(state,0xA2C94,true));
    assert(companion_equipment::Contains(state,0xA2C95));
    assert(!companion_equipment::Contains(state,0xA2C95,true));
    assert(!companion_equipment::Contains(state,0x14));
    state.members[1]=state.members[0];assert(!companion_equipment::Valid(state));
    state.members[1]={0x14,1};assert(!companion_equipment::Valid(state));
    state.members[1]={0xA2C95,2};assert(!companion_equipment::Valid(state));
    state.members[1]={0xA2C95,0};state.count=65;assert(!companion_equipment::Valid(state));
    state.count=2;state.enabled=2;assert(!companion_equipment::Valid(state));
    state.enabled=1;state.version=2;assert(!companion_equipment::Valid(state));
}
