#pragma once
// Internal value representation; the public native module ABI still uses Val.
namespace lumino_lvs {
enum class TypeID: uint8_t {Void=0,SmallInt=1,BigInt=2,Float=3,String=4,Bool=5};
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
