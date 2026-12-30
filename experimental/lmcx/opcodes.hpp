#pragma once
#include <cstdint>
#include <string>
#include <stdexcept>
#include <array>

// Official LVM identifiers; LMCX operands and semantics are experimental.
enum class Opcode : uint8_t {
    Const, Load, Unary, Binary, Truth, Jump, JumpFalse, JumpTrue, Pop,
    Format, List, Tuple, Dict, GetAttr, GetIndex, Slice, Call, Select, Closure,
    Store, SetIndex, SetAttr, Multi, Declare, Import, Define, Enum,
    IfBlock, While, For, Each, Special, Signal, Switch, Try, WebBlock,
    CallNamed, CompoundName, CallNamedDirect, LoadLocal, CompoundAttrName,
    Nop, ArgPack, Set, LoadMembers
};

enum class Form { None, Constant, Text, Count, Target, TextCount, TargetCount, Reserved };

struct OpInfo { const char* name; Form form; };
inline constexpr std::array<OpInfo,45> opInfo = {{
    {"CONST",Form::Constant},{"LOAD",Form::Text},{"UNARY",Form::Text},
    {"BINARY",Form::Text},{"TRUTH",Form::None},{"JUMP",Form::Target},
    {"JUMP_FALSE",Form::Target},{"JUMP_TRUE",Form::Target},{"POP",Form::None},
    {"FORMAT",Form::Count},{"LIST",Form::Count},{"TUPLE",Form::Count},
    {"DICT",Form::Count},{"GET_ATTR",Form::Text},{"GET_INDEX",Form::None},
    {"SLICE",Form::None},{"CALL",Form::TextCount},{"SELECT",Form::Reserved},
    {"CLOSURE",Form::Reserved},{"STORE",Form::Text},{"SET_INDEX",Form::None},
    {"SET_ATTR",Form::Text},{"MULTI",Form::Reserved},{"DECLARE",Form::Text},
    {"IMPORT",Form::Text},{"DEFINE",Form::Reserved},{"ENUM",Form::Reserved},
    {"IF_BLOCK",Form::Reserved},{"WHILE",Form::Reserved},{"FOR",Form::Reserved},
    {"EACH",Form::Reserved},{"SPECIAL",Form::Text},{"SIGNAL",Form::Text},
    {"SWITCH",Form::Reserved},{"TRY",Form::Reserved},{"WEB_BLOCK",Form::Reserved},
    {"CALL_NAMED",Form::TargetCount},{"COMPOUND_NAME",Form::Reserved},
    {"CALL_NAMED_DIRECT",Form::TargetCount},{"LOAD_LOCAL",Form::Count},
    {"COMPOUND_ATTR_NAME",Form::Reserved},{"NOP",Form::None},
    {"ARG_PACK",Form::Count},{"SET",Form::Count},{"LOAD_MEMBERS",Form::Reserved}
}};
inline const OpInfo& info(Opcode op) {
    auto i = static_cast<unsigned>(op);
    if (i >= opInfo.size()) throw std::runtime_error("Unknown opcode");
    return opInfo[i];
}
inline Opcode parseOpcode(const std::string& name) {
    for (size_t i=0; i<opInfo.size(); ++i)
        if (name == opInfo[i].name) return static_cast<Opcode>(i);
    throw std::runtime_error("Unknown instruction: " + name);
}
