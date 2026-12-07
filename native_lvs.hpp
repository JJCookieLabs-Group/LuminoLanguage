#pragma once
// Shared LVS type IDs and unboxed VM register representation.
namespace lumino_lvs {
enum class TypeID: uint8_t {Void=0,SmallInt=1,BigInt=2,Float=3,String=4,Bool=5,List=6,Tuple=7,Set=8,Bytes=9,Dict=10,Complex=11,Native=12,Function=13,Class=14,Instance=15,Module=16,Enum=17,EnumValue=18,Unset=19,Named=20,StringView=21,WebCallback=22,WebElement=23};
// The bank/structure determines the type, so no redundant per-value tag.
struct SmallInt {static constexpr TypeID type_id=TypeID::SmallInt;int64_t value=0;};
struct BigInt {static constexpr TypeID type_id=TypeID::BigInt;cpp_int value;};
struct StringValue {static constexpr TypeID type_id=TypeID::String;std::string value;};
struct Float {static constexpr TypeID type_id=TypeID::Float;double value=0;};
struct Bool {static constexpr TypeID type_id=TypeID::Bool;bool value=false;};
// BigInt allocated only on demand. Demotion releases its allocation.
struct IntRegister {
    SmallInt small;
    std::unique_ptr<BigInt> large;
    TypeID type_id() const {return large?TypeID::BigInt:TypeID::SmallInt;}
    bool wide() const {return bool(large);}
    cpp_int value() const {return large?large->value:cpp_int(small.value);}
    void set(int64_t n){small.value=n;large.reset();}
    void set(cpp_int n){
        if(n>=INT64_MIN&&n<=INT64_MAX)set(n.convert_to<int64_t>());
        else if(large)large->value=std::move(n);
        else large=std::make_unique<BigInt>(BigInt{std::move(n)});
    }
};
}
