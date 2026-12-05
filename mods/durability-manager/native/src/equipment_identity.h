#pragma once
#include <charconv>
#include <cstdint>
#include <optional>
#include <array>
#include <string>
#include <string_view>
namespace equipment_identity {
inline constexpr std::uint32_t RecordVersion = 4;
struct ItemKey
    {
        std::uint32_t baseFormID = 0;
        std::uint16_t uniqueID = 0;
        std::uint32_t originFormID = 0;

        [[nodiscard]] bool operator==(const ItemKey&) const = default;
    };

    struct ItemKeyHash
    {
        [[nodiscard]] std::size_t operator()(const ItemKey& a_key) const noexcept
        {
            return (static_cast<std::size_t>(a_key.baseFormID) << 16U) ^ a_key.uniqueID ^ (static_cast<std::size_t>(a_key.originFormID) << 1U);
        }
    };

    inline std::string ItemID(const ItemKey& key) {
        return std::to_string(key.baseFormID) + ":" + std::to_string(key.uniqueID) + ":" + std::to_string(key.originFormID);
    }

template<class Stream> bool WriteKey(Stream* stream, const ItemKey& key) {
    return stream && stream->WriteRecordData(key.baseFormID) && stream->WriteRecordData(key.uniqueID) && stream->WriteRecordData(key.originFormID);
}
template<class Stream> std::optional<ItemKey> ReadKey(Stream* stream, std::uint32_t version) {
    if(!stream || version<1 || version>RecordVersion) return std::nullopt;
    ItemKey key;
    if(stream->ReadRecordData(key.baseFormID)!=sizeof(key.baseFormID) ||
       stream->ReadRecordData(key.uniqueID)!=sizeof(key.uniqueID) ||
       (version>=4 && stream->ReadRecordData(key.originFormID)!=sizeof(key.originFormID))) return std::nullopt;
    return key;
}

inline std::optional<ItemKey> Parse(std::string_view a_value) {
        std::array<std::uint64_t,3> values{};
        std::size_t count=0;
        while (!a_value.empty() && count<values.size()) {
            const auto end=a_value.find(':');
            const auto part=a_value.substr(0,end);
            const auto result=std::from_chars(part.data(),part.data()+part.size(),values[count]);
            if(part.empty()||result.ec!=std::errc{}||result.ptr!=part.data()+part.size()) return std::nullopt;
            ++count;
            if(end==std::string_view::npos) {a_value={};break;}
            a_value.remove_prefix(end+1);
            if(a_value.empty()) return std::nullopt;
        }
        if(!a_value.empty()||count<2||values[0]>UINT32_MAX||values[1]>UINT16_MAX||values[2]>UINT32_MAX) return std::nullopt;
        return ItemKey{static_cast<std::uint32_t>(values[0]),static_cast<std::uint16_t>(values[1]),static_cast<std::uint32_t>(values[2])};
}
}
