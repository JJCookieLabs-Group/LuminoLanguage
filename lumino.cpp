#include "lasm_bridge.hpp"
#define LUMINO_RUNTIME_ONLY 1
#include "task_control.hpp"
#include "native_values.hpp"
#include "native_conversions.hpp"
#include "smanip.hpp"
#include "rescon.hpp"
#include "lumino_vm.hpp"
#include "lce.hpp"
#include "lvm_compact.hpp"
#include <span>
#include "lvm_local.hpp"
#include "lvm_bytecode.hpp"
#include "debugger.hpp"
#include "multitasks.hpp"
#include "console_module.hpp"
#include <bit>
#include "lmc.hpp"
#include "code_extension.hpp"
#include "internal_lmc.hpp"
#include <optional>
#include "adaptive_cache.hpp"
#include "adaptive_disk.hpp"
#include "adaptive_profile.hpp"
#include "adaptive_lazy.hpp"
#include "diagnostics_stack.hpp"
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

struct LocatedError : Error {
    int source_line;
    vector<diagnostics_stack::Entry> observed_stack;
    LocatedError(const char* message,int at):Error(message),source_line(at),observed_stack(diagnostics_stack::snapshot()){}
};
static string runtime_error_text(const std::exception& e){
    string message=e.what();
    if(auto located=dynamic_cast<const LocatedError*>(&e);located){
        if(located->source_line>0)message+="\n  at line "+to_string(located->source_line);
        if(!located->observed_stack.empty()){
            message+="\n  Stack trace (observed calls, innermost first):";
            for(const auto& frame:located->observed_stack){
                message+="\n    "+frame.name;
                if(frame.call_line>0)message+=" (called at line "+to_string(frame.call_line)+")";
            }
        }
    }
    return message;
}
static void require_arity(const A& args,size_t low,size_t high,const char* name){
    if(args.size()<low||args.size()>high)throw Error(string("ArgumentError: ")+name+" expects "+to_string(low)+(low==high?"":" to "+to_string(high))+" argument(s), got "+to_string(args.size()));
}
static double exact_fsum(const A& values){
    static_assert(numeric_limits<double>::is_iec559&&sizeof(double)==sizeof(uint64_t));
    cpp_int sum=0;bool positive_inf=false,negative_inf=false,nan=false;
    for(const auto& value:values){
        task_control::tick();double x=real(value);
        if(isnan(x)){nan=true;continue;}if(isinf(x)){if(x>0)positive_inf=true;else negative_inf=true;continue;}
        uint64_t bits=std::bit_cast<uint64_t>(x);unsigned exponent=(bits>>52)&2047U;uint64_t mantissa=bits&((uint64_t(1)<<52)-1);
        if(exponent)mantissa|=uint64_t(1)<<52;
        cpp_int term=cpp_int(mantissa)<<(exponent?exponent-1:0);if(bits>>63)sum-=term;else sum+=term;
    }
    if(positive_inf&&negative_inf)throw Error("ValueError: math.fsum cannot sum opposite infinities");
    if(nan)return numeric_limits<double>::quiet_NaN();if(positive_inf)return INFINITY;if(negative_inf)return -INFINITY;
    if(sum==0)return 0.0;bool negative=sum<0;if(negative)sum=-sum;
    unsigned bits=boost::multiprecision::msb(sum)+1,shift=bits>53?bits-53:0;
    cpp_int rounded=sum>>shift;
    if(shift){cpp_int remainder=sum-(rounded<<shift),half=cpp_int(1)<<(shift-1);if(remainder>half||(remainder==half&&((rounded&1)!=0)))++rounded;}
    double result=std::ldexp(rounded.convert_to<double>(),int(shift)-1074);
    if(isinf(result))throw Error("OverflowError: math.fsum result out of range");
    return negative?-result:result;
}
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
// Lexer coordinates use one-based UTF-8 byte columns; the editor converts
// bytes to its UTF-16 column representation. No runtime or SDK ABI changes.
struct Tok{string s;string_view k;int line;size_t column;};
string syntax_location(const string& message,int line,size_t column,size_t length){
    return "line "+to_string(line)+": "+message+" [byte-column "+to_string(column)+", byte-length "+to_string(length)+"]";
}
string syntax_location(const string& message,const Tok& t){return syntax_location(message,t.line,t.column,t.k=="eof"?0:min(t.s.size(),t.s.find('\n')));}
bool ident0(char c){return isalpha((unsigned char)c)||c=='_';} bool identc(char c){return ident0(c)||isdigit((unsigned char)c);}
class CanonicalLexer {
    const string& s;size_t i=0,line_start=0;int origin_line,l;size_t origin_column;
public:
    CanonicalLexer(const string& source,int line=1,size_t column=1):s(source),origin_line(line),l(line),origin_column(column){}
    Tok next(){
    auto col=[&](size_t pos){return pos-line_start+(l==origin_line?origin_column:1);};
    auto advance=[&](){if(s[i++]=='\n'){++l;line_start=i;}};
    while(i<s.size()){
        char c=s[i];if(isspace((unsigned char)c)){advance();continue;}
        size_t j=i,start_col=col(j);int start=l;string_view k;
        auto at_start=[&](const string& m,size_t len=1){return syntax_location(m,start,start_col,len);};
        auto at_current=[&](const string& m,size_t len=1){return syntax_location(m,l,col(i),len);};
        if(c=='^'){
            ++i;while(i<s.size()&&s[i]!='^')advance();
            if(i==s.size())throw Incomplete(at_start("unterminated comment"));++i;continue;
        }
        if(c=='"'||c=='\''){
            k="str";++i;
            while(i<s.size()&&s[i]!=c){if(s[i]=='\\'){++i;if(i<s.size())advance();continue;}advance();}
            if(i>=s.size())throw Incomplete(at_start("unterminated string"));++i;
        }else if(s.compare(i,2,"//")==0||s.compare(i,2,"#[")==0){
            bool group=s.compare(i,2,"#[")==0;k=group?"groupref":"mod";i+=2;const string end=group?"]#":"//";
            while(i<s.size()&&s.compare(i,2,end)!=0){
                char x=s[i];if(!identc(x)&&!isspace((unsigned char)x)&&x!=','&&(group?x!='.':x!=':'))throw Error(at_current("invalid module list character"));advance();
            }
            if(i==s.size())throw Incomplete(at_current("expected closing "+end,0));i+=2;
        }else if(c=='#'&&i+1<s.size()&&s[i+1]=='"'){
            if(!lumino_legacy_syntax())throw Error(at_start("quoted member syntax removed; use module.pkgExtension.method(name, tuple)",2));
            k="qmember";i+=2;
            while(i<s.size()&&s[i]!='"'){if(s[i]=='\\'){++i;if(i<s.size())advance();continue;}advance();}
            if(i>=s.size())throw Incomplete(at_start("unterminated quoted member",2));++i;
            if(i>=s.size())throw Incomplete(at_current("expected closing # after quoted member",0));
            if(s[i]!='#')throw Error(at_current("expected closing # after quoted member"));++i;
        }else if(c=='#'){
            k="ref";++i;while(i<s.size()&&identc(s[i]))++i;
            if(i==s.size()||s[i]!='#')throw Error(at_start("invalid module reference",i-j));++i;
        }else if(ident0(c)){k="id";while(i<s.size()&&identc(s[i]))++i;}
        else if(isdigit((unsigned char)c)){k="num";while(i<s.size()&&isdigit((unsigned char)s[i]))++i;if(i<s.size()&&s[i]=='.'&&i+1<s.size()&&isdigit((unsigned char)s[i+1])){i++;while(i<s.size()&&isdigit((unsigned char)s[i]))i++;}if(i<s.size()&&(s[i]=='e'||s[i]=='E')){i++;if(i<s.size()&&(s[i]=='+'||s[i]=='-'))i++;while(i<s.size()&&isdigit((unsigned char)s[i]))i++;}}
        else {
            k="op";string p=s.substr(i,2);static set<string> ops={"==","!=","<=",">=","**","/%","++","--","+=","-=","*=","/=","%="};
            if(ops.count(p))i+=2;else if(string("+*/%<>=!.,:;(){}[]-").find(c)!=string::npos)++i;
            else{
                size_t len=1;
                // Include a whole UTF-8 group instead of emitting a broken byte.
                if((unsigned char)c>=128){while(i+len<s.size()&&((unsigned char)s[i+len]&0xc0)==0x80)++len;throw Error(at_start("unexpected non-ASCII character outside a string",len));}
                throw Error(at_start("unexpected character "+string(1,c)));
            }
        }
        return {s.substr(j,i-j),k,start,start_col};
    }
    return {"<EOF>","eof",l,col(i)};
    }
};
template<class Tokens=vector<Tok>> Tokens lex(const string&s,int origin_line=1,size_t origin_column=1){
    CanonicalLexer cursor(s,origin_line,origin_column);Tokens a;
    for(;;){auto t=cursor.next();bool end=t.k=="eof";a.push_back(std::move(t));if(end)return a;}
}
string unescape(const string&s){string r;for(size_t i=0;i<s.size();i++){if(s[i]!='\\'||i+1==s.size()){r+=s[i];continue;}char c=s[++i];switch(c){case 'n':r+='\n';break;case 't':r+='\t';break;case 'r':r+='\r';break;case 'f':r+='\f';break;case 'b':r+='\b';break;case '\\':case '\'':case '"':r+=c;break;default:r+='\\';r+=c;}}return r;}
string quoted(Tok t){if(t.k!="str")throw Error(syntax_location("expected quoted name",t));return unescape(t.s.substr(1,t.s.size()-2));}
inline thread_local size_t parse_depth=0,call_depth=0;
struct DepthGuard{size_t& depth;DepthGuard(size_t& d,size_t limit,const char* msg):depth(d){if(depth>=limit)throw Error(msg);++depth;}~DepthGuard(){--depth;}};
#include "adaptive_lexer.hpp"
bool reserved_default_name(const string& name){static const set<string> reserved={"function","class","dynamique","super","self","addm","as","from","use","load","var","const","tmp","global","list","dict","tuple","set","if","else","for","while","in","break","continue","return","pass","try","except","finally","raise","assert","exit","switch","case","default","extends","enum","lambda","AND","OR","NOT","BAND","BOR","XOR","BNOT","LSHIFT","RSHIFT","TRUE","FALSE","VOID","NULL"};return !lumino_legacy_syntax()&&reserved.count(name);}
struct Parser{
    struct Streaming {};
    struct Chunked {};
    struct MemoryStream {};
    struct StreamState {
        optional<AdaptiveLexer> lex;optional<CanonicalLexer> canonical;deque<Tok> tokens;size_t base=0;unordered_map<size_t,size_t> matches;
        explicit StreamState(const fs::path& path):lex(in_place,path){}
        explicit StreamState(const string& source):tokens(::lex<deque<Tok>>(source)){}
        StreamState(const string& source,MemoryStream):canonical(in_place,source){}
    };
    vector<Tok> ts;vector<size_t> matching;unique_ptr<StreamState> stream;
    size_t i=0;bool dot_syntax=false;string current_function;bool inside_function=false;vector<string> loop_targets;Parser(string s,int origin_line=1,size_t origin_column=1):ts(lex(s,origin_line,origin_column)),matching(ts.size(),size_t(-1)){
    vector<size_t> opens;
    for(size_t j=0;j<ts.size();++j)if(ts[j].k=="op"){if(ts[j].s=="(")opens.push_back(j);else if(ts[j].s==")"&&!opens.empty()){matching[opens.back()]=j;opens.pop_back();}}
}
    Parser(const fs::path& path,Streaming):stream(make_unique<StreamState>(path)){}
    Parser(string source,Chunked):stream(make_unique<StreamState>(source)){}
    Parser(const string& source,MemoryStream):stream(make_unique<StreamState>(source,MemoryStream{})){}
    const Tok& token(size_t pos){
        if(!stream)return ts[min(pos,ts.size()-1)];
        auto& q=*stream;
        if(pos<q.base)throw Error("instant-run: token released too early");
        while(pos-q.base>=q.tokens.size()){
            if(!q.tokens.empty()&&q.tokens.back().k=="eof")return q.tokens.back();
            q.tokens.push_back(q.canonical?q.canonical->next():q.lex->next());
        }
        return q.tokens[pos-q.base];
    }
    size_t close_of(size_t pos){
        if(!stream)return matching.at(pos);
        if(token(pos).k!="op"||token(pos).s!="(")return size_t(-1);
        auto& q=*stream;auto found=q.matches.find(pos);if(found!=q.matches.end())return found->second;
        vector<size_t> opens;
        for(size_t j=pos;;++j){
            const auto& t=token(j);
            if(t.k=="eof" ){for(auto k:opens)q.matches[k]=size_t(-1);return size_t(-1);}
            if(t.k=="op"&&t.s=="(")opens.push_back(j);
            else if(t.k=="op"&&t.s==")"&&!opens.empty()){
                q.matches[opens.back()]=j;opens.pop_back();if(opens.empty())return j;
            }
        }
    }
    void discard_consumed(){
        if(!stream)return;auto& q=*stream;
        while(q.base<i){q.tokens.pop_front();++q.base;}
        q.matches.clear();
    }
    string p(size_t n=0){return token(i+n).s;} void err_at(string s,const Tok& t){string m=syntax_location(s,t);if(t.k=="eof")throw Incomplete(m);throw Error(m);} void err(string s){err_at(s,token(i));} Tok take(){if(p()=="<EOF>")err("unexpected end of input");return token(i++);} bool accept(string s){if(p()==s){take();return true;}return false;}void need(string s){if(!accept(s))err("expected "+s+", got "+p());}string id(){if(token(i).k!="id")err("expected identifier");return take().s;}
void check_binding_id(const string& name,const Tok* token=nullptr){if(reserved_default_name(name)){if(token)err_at("reserved identifier "+name,*token);err("reserved identifier "+name);}}
string binding_id(){const auto& t=token(i);auto name=id();check_binding_id(name,&t);return name;}
N seq(string end="<EOF>"){DepthGuard guard(parse_depth,512,"Parser nesting limit exceeded");auto n=node("block");while(p()!=end){if(accept(";"))continue;int l=token(i).line;auto st=stmt();if(st->k()=="stmt_group"){for(auto& part:st->a()){part->line=l;n->a().push_back(part);}}else{st->line=l;n->a().push_back(st);}}if(end!="<EOF>")need(end);return n;}N block(){need(":");need("{");return seq("}");}
N loop_block(const string& kind){loop_targets.push_back(kind);auto body=block();loop_targets.pop_back();return body;}
void check_loop_target(const string& target){if(loop_targets.empty()||(!target.empty()&&find(loop_targets.begin(),loop_targets.end(),target)==loop_targets.end()))throw Error(syntax_location("loop control outside matching loop",token(i-1)));}

string type_spelling(){
    auto t=id();if(t=="systcm"&&accept("."))t+="."+id();
    if((t=="ptr"||t=="systcm.ptr")&&accept("(")){auto element=id();if(element=="systcm"&&accept("."))element+="."+id();if(!systcm_types::parse(element))err("expected fixed-width pointer element type");need(")");t+="("+element+")";}
    return t;
}
vector<string> types(){accept(":");need("(");vector<string> r;size_t invalid=size_t(-1);while(p()!=")"){size_t pos=i;r.push_back(type_spelling());if(invalid==size_t(-1)&&(r.back()=="list"||r.back()=="long"))invalid=pos;if(p()!=")")accept(",");}need(")");if(r.empty())err("missing type");set<string> q(r.begin(),r.end());int count=0;if(invalid!=size_t(-1))err_at("unknown type "+token(invalid).s,token(invalid));for(auto&t:r){if(t!="const"&&t!="tmp"&&t!="global")count++;}if(q.size()!=r.size()||count>1||(q.count("global")&&q.count("tmp")))err("invalid type modifiers");return r;}
N decl(){accept("var");auto n=node("decl",binding_id());n->names=p()==":"||p()=="("?types():vector<string>{"infer"};if(accept("="))n->a().push_back(expr());return n;}
N shortcut_decl(){
    string keyword=take().s;
    bool collection=has({"list","dict","tuple","set"},keyword);
    if(!collection&&p()=="var"&&token(i+1).k=="id")take();
    auto n=node("decl",binding_id());
    if(keyword=="dict"){
        if(p()==":"||p()=="(")err("dict declarations do not take a type");
        n->names={"dct"};
    }else if(collection){
        string kind=keyword=="list"?"lst":keyword;
        if(p()==":"||p()=="("){
            auto element=types();
            if(element.size()!=1||has({"const","tmp","global","infer"},element[0]))err("collection expects a single element type");
            n->names={element[0]=="any"?kind:kind+":"+element[0]};
        }else n->names={kind};
    }else{
        n->names=p()==":"||p()=="("?types():vector<string>{"infer"};
        if(has(n->names,keyword))err("duplicate modifier "+keyword);
        n->names.insert(n->names.begin(),keyword);
        if(has(n->names,"global")&&has(n->names,"tmp"))err("invalid type modifiers");
    }
    if(accept("=")){
        auto value=expr();
        if(keyword=="set"&&value->k()=="dct"&&value->a().empty())value=node("set");
        n->a().push_back(value);
    }else if(collection)n->a().push_back(node(keyword=="list"?"lst":keyword=="dict"?"dct":keyword));
    return n;
}
N parameter(){
bool d=accept("default");if(d)need("(");string collection;
if(has({"list","dict","tuple","set"},p())&&token(i+1).k=="id")collection=take().s;
auto a=node("param",binding_id());
if(collection.empty())a->names=p()==":"?types():vector<string>{"any"};
else{
    string kind=collection=="list"?"lst":collection=="dict"?"dct":collection;
    if(p()==":"||p()=="("){
        auto element=types();
        if(element.size()!=1||has({"const","tmp","global","infer"},element[0]))err("collection parameter expects one element type");
        if(kind=="dct"){
            if(element[0]!="dct"&&element[0]!="any")err("dictionary parameter type must be dct or any");
            a->names={"dct"};
        }else a->names={element[0]=="any"?kind:kind+":"+element[0]};
    }else a->names={kind};
}if(d){need("=");a->a().push_back(expr());need(")");}else if(accept(".")){need("default");need("(");a->a().push_back(expr());need(")");}
return a;
}
N native_definition(bool cls){
    take();auto n=node(cls?"class":"def",binding_id());
    if(cls){N parent;if(accept("extends"))parent=expr();n->a().push_back(parent);}
    else{
        need("(");auto params=node("params");
        if(p()!=";")while(true){params->a().push_back(parameter());if(!accept(","))break;if(p()==";")break;}
        need(";");need("return");auto ret=types();if(ret.size()!=1||has({"void","list","long","const","tmp","global","infer"},ret[0]))err("invalid return type");
        n->names={ret[0]};n->a().push_back(params);need(")");
    }
    auto saved_function=current_function;bool saved_inside=inside_function;
    inside_function=!cls;current_function=inside_function?n->t:string();auto saved_loops=std::move(loop_targets);loop_targets.clear();
    n->a().push_back(block());loop_targets=std::move(saved_loops);inside_function=saved_inside;current_function=saved_function;return n;
}
N stmt(){string q=p();
if(q=="function"&&token(i+1).k=="id")return native_definition(false);
if(q=="class"&&token(i+1).k=="id")return native_definition(true);
if(q=="dynamique"){take();auto n=node("decl",binding_id());n->names={"any"};need("=");n->a().push_back(expr());return n;}

if(q=="from"&&token(i+1).k=="mod"){
    take();auto t=take();Parser module(t.s.substr(2,t.s.size()-4),t.line,t.column+2);auto m=module.id();
    if(module.p()!="<EOF>")module.err("from-load expects exactly one module");
    need("load");need("{");auto n=node("load_members",m);set<string> seen;
    do{
        bool extension_name=token(i).k=="str";auto name=extension_name?quoted(take()):id();
        if(name.empty()||name[0]=='_')err("private or empty module member "+name);
        string alias;if(accept("as"))alias=binding_id();else{if(extension_name)err("quoted package method requires an alias");alias=name;}
        check_binding_id(alias);
        if(!seen.insert(alias).second)err("duplicate loaded member "+alias);
        n->names.push_back(alias);n->a().push_back(node(extension_name?"str":"name",name));
        if(!accept(",")||p()=="}")break;
    }while(true);
    need("}");return n;
}
if(has({"const","tmp","global","list","dict","tuple","set"},q)&&token(i+1).k=="id")return shortcut_decl();if(q=="addm"){
    take();auto t=take();if(t.k!="mod")err("expected //module//");
    Parser names(t.s.substr(2,t.s.size()-4),t.line,t.column+2);vector<string> mods;set<string> seen;
    do{auto m=names.id();if(!seen.insert(m).second)err("duplicate module "+m);mods.push_back(m);}while(names.accept(","));
    if(names.p()!="<EOF>")names.err("expected comma in module list");
    map<string,string> aliases;bool default_import=false,dot_import=false;
    if(accept("as")){
        t=take();if(t.k=="ref"&&t.s=="#default#")default_import=true;
        else if(t.s==".")dot_import=dot_syntax=true;
        else{
        if(t.k!="mod")err("expected //alias//, //module: alias//, . or #default#");
        Parser fields(t.s.substr(2,t.s.size()-4),t.line,t.column+2);auto first=fields.id();
        if(fields.p()=="<EOF>"&&mods.size()==1)aliases[mods.front()]=first;
        else{
            auto m=first;
            while(true){fields.need(":");auto alias=fields.binding_id();if(!seen.count(m))err("alias for module not in list: "+m);if(!aliases.emplace(m,alias).second)err("duplicate alias mapping for "+m);if(!fields.accept(","))break;m=fields.id();}
            if(fields.p()!="<EOF>")fields.err("expected comma in alias list");
        }
        }
    }
    auto group=node("stmt_group");set<string> bindings;
    for(auto& m:mods){auto n=node(default_import||dot_import?"import_default":"import",m);n->u=aliases.count(m)?aliases.at(m):m;check_binding_id(n->u);if(dot_import)n->u="."+m;if(!bindings.insert(n->u).second)err("duplicate module binding "+n->u);group->a().push_back(n);}
    return group->a().size()==1?group->a().front():group;
}
if(token(i).k=="groupref"){
    auto t=take();Parser names(t.s.substr(2,t.s.size()-4),t.line,t.column+2);auto group=node("stmt_group");set<string> seen;
    do{auto m=names.accept(".")?string("."):names.id();if(m==".")dot_syntax=true;if(!seen.insert(m).second)err("duplicate init target "+m);group->a().push_back(node("expr","",{node("call","",{node("attr","init",{node("name",m)})})}));}while(names.accept(","));
    if(names.p()!="<EOF>")names.err("expected comma in init list");need(".");need("init");need("(");need(")");return group;
}
if(q=="var"||(token(i).k=="id"&&p(1)==":"&&p(2)=="("))return decl();
if(q=="<"){
    take();string target=quoted(take());need(">");need(":");auto keyword=take();
    if(keyword.s=="return"){
        if(!inside_function||target!=current_function)err("return target mismatch: expected "+(inside_function?current_function:string("<function>"))+", got "+target);
        auto n=node("jump","return");
        if(p()!="}"&&p()!=";"&&p()!="<EOF>"&&token(i).line==keyword.line)n->a().push_back(expr());
        return n;
    }
    if(keyword.s=="break"||keyword.s=="continue"){
        if(target!="for"&&target!="while")err("invalid loop target "+target);check_loop_target(target);
        auto n=node("jump",keyword.s);n->u=target;return n;
    }
    err("expected return, break or continue after control target");
}
if(q=="break"||q=="continue"){take();auto n=node("jump",q);if(accept(":")){need("<");n->u=quoted(take());need(">");if(n->u!="for"&&n->u!="while")err("invalid loop target");}check_loop_target(n->u);return n;}
if(q=="pass"){take();return node("pass");}if(q=="return"){int l=take().line;auto n=node("jump","return");if(p()!="}"&&p()!=";"&&p()!="<EOF>"&&token(i).line==l)n->a().push_back(expr());return n;}
if(q=="raise"||q=="assert"||q=="exit"){take();need("(");return node("special",q,args(")"));}if(q=="repeat"||q=="do")err("removed instruction "+q);
if(q=="if"){take();auto n=node("if");need("(");n->a().push_back(expr());need(")");n->a().push_back(block());while(accept("else")){need("(");N c;if(accept("if")){need("(");c=expr();need(")");}need(")");n->a().push_back(c);n->a().push_back(block());if(!c)break;}return n;}
if(q=="while"){take();need("(");auto c=expr();need(")");return node("while","",{c,loop_block("while")});}
if(q=="for"){take();need("(");accept("var");auto d=node("decl",binding_id());d->names=types();if(accept("in")){auto v=expr();need(")");return node("each","",{d,v,loop_block("for")});}need("=");d->a().push_back(expr());need(",");auto c=expr();need(",");auto st=assignment(false);need(")");return node("for","",{d,c,st,loop_block("for")});}
if(q=="try"){take();auto n=node("try","",{block()});while(accept("except")){need("(");string t=p()==")"?"":id();need(")");n->a().push_back(node("except",t,{block()}));}if(accept("finally"))n->a().push_back(node("finally","",{block()}));if(n->a().size()==1)err("try requires except or finally");return n;}
if(q=="switch"){take();need("(");auto n=node("switch","",{expr()});need(")");need(":");need("{");while(accept("case")){need("(");auto c=expr();need(")");n->a().push_back(node("case","",{c,block()}));}if(accept("default"))n->a().push_back(node("default","",{block()}));need("}");return n;}
if(q=="enum"){take();auto n=node("enum",binding_id());need(":");need("{");n->names.push_back(binding_id());while(accept(","))n->names.push_back(binding_id());need("}");return n;}
if(p(1)=="."&&(p(2)=="defin"||p(2)=="class"||p(2)=="defclass")){string m=id();need(".");string k=id();need("(");bool sh=p()!="name";if(!sh){need("name");need(":");need("(");id();need(")");accept("=");}auto n=node(k=="defin"?"def":"class",quoted(take()));n->u=m;
if(k=="defin"){need(",");need("(");auto params=node("params");if(p()!=")")while(true){auto a=parameter();params->a().push_back(a);if(!accept(",")||p()==")")break;}need(")");need(",");string ret;if(accept("return"))ret=p()==":"?types().at(0):"VOID";else if(sh)ret=id();else err("expected return");if(ret=="void"||ret=="list"||ret=="long")err("invalid return type");n->names={ret};n->a().push_back(params);}
else{N parent;if(accept(",")){need("extends");need("=");parent=expr();}n->a().push_back(parent);}need(")");auto saved_function=current_function;bool saved_inside=inside_function;inside_function=(k=="defin");current_function=inside_function?n->t:string();auto saved_loops=std::move(loop_targets);loop_targets.clear();n->a().push_back(block());loop_targets=std::move(saved_loops);inside_function=saved_inside;current_function=saved_function;return n;}
return assignment(true);}
N assignment(bool multi){auto a=expr();string q=p();if(q=="++"||q=="--"){take();return node("assign",q=="++"?"+=":"-=",{a,node("num","1")});}if(q=="="||q=="+="||q=="-="||q=="*="||q=="/="||q=="%="){take();return node("assign",q,{a,expr()});}if(multi&&q==","){auto lhs=node("targets","",{a});while(accept(","))lhs->a().push_back(expr());need("=");auto rhs=node("values","",{expr()});while(accept(","))rhs->a().push_back(expr());return node("multi","",{lhs,rhs});}if(multi&&q==":"&&a->k()=="call")return node("webblock","",{a,block()});return node("expr","",{a});}
bool whole_group(size_t first,size_t last){
    if(first>=last||token(first).s!="(")return false;
    size_t depth=0;
    for(size_t j=first;j<last;++j){
        if(token(j).s=="(")++depth;
        else if(token(j).s==")"&&--depth==0)return j+1==last;
    }
    return false;
}
vector<N> args(string end,bool function_args=false){vector<N>a;if(p()!=end)while(true){if(token(i).k=="id"&&(p(1)=="="||p(1)==":")){auto k=id();vector<string> annotation;if(p()==":"&&p(1)=="("){auto saved=i;try{annotation=types();if(!accept("=")){i=saved;annotation.clear();}}catch(...){i=saved;annotation.clear();}if(i==saved)need(":");}else if(!accept("="))need(":");auto q=node("named",k,{expr()});q->names=annotation;a.push_back(q);}else{size_t first=i;auto x=expr();if(function_args&&a.size()==1&&x->k()!="tuple"&&whole_group(first,i)){if(x->k()=="num"||x->k()=="format"||x->k()=="literal"||x->k()=="lst"||x->k()=="dct"||x->k()=="lambda")x=node("tuple","",{x});else x=node("argpack","",{x});}a.push_back(x);}if(!accept(",")||p()==end)break;}need(end);return a;}
N str(Tok t){string r=t.s.substr(1,t.s.size()-2),part;auto n=node("format");size_t coordinate_offset=0;int inner_line=t.line;size_t inner_col=t.column;for(size_t j=0;j<r.size();){if(r.compare(j,3,"\\f{")==0){if(!part.empty()){n->a().push_back(node("str",unescape(part)));part.clear();}size_t b=j+3,e=b;int depth=1;char q=0;for(;e<r.size();e++){char c=r[e];if(q){if(c=='\\'){e++;continue;}if(c==q)q=0;}else if(c=='\''||c=='"')q=c;else if(c=='{')depth++;else if(c=='}'&&--depth==0)break;}if(e==r.size())throw Error(syntax_location("unterminated interpolation",t));// Nested coordinates start inside the original string token.
size_t origin=b+1;
for(;coordinate_offset<origin;++coordinate_offset){if(t.s[coordinate_offset]=='\n'){++inner_line;inner_col=1;}else ++inner_col;}
Parser inner(r.substr(b,e-b),inner_line,inner_col);auto a=inner.expr();if(inner.p()!="<EOF>")inner.err("invalid interpolation");n->a().push_back(a);j=e+1;}else{if(r[j]=='\\'&&j+1<r.size())part+=r[j++];part+=r[j++];}}if(!part.empty())n->a().push_back(node("str",unescape(part)));return n;}
N expr(int minp=0){DepthGuard guard(parse_depth,512,"Parser nesting limit exceeded");auto t=take();string q=t.s;if(q=="function"&&!lumino_legacy_syntax())err_at("use a direct function call or pkgExtension.method(name, tuple)",t);N a;static map<string,int> prec={{"OR",1},{"AND",2},{"==",4},{"!=",4},{"<",4},{">",4},{"<=",4},{">=",4},{"in",4},{"NOT in",4},{"BOR",5},{"XOR",6},{"BAND",7},{"LSHIFT",8},{"RSHIFT",8},{"+",9},{"-",9},{"*",10},{"/",10},{"/%",10},{"%",10},{"**",12}};
if(q=="NOT"||q=="!"||q=="+"||q=="-"||q=="BNOT")a=node("un",q,{expr(q=="NOT"||q=="!"?3:11)});else if(q=="lambda"){need("(");a=node("lambda");if(p()!=")"){a->names.push_back(binding_id());while(accept(","))a->names.push_back(binding_id());}need(")");need(":");a->a().push_back(expr());}else if(q=="("){size_t extra=0;
while(p()=="("&&close_of(i-1)!=size_t(-1)&&close_of(i)!=size_t(-1)&&close_of(i)+1==close_of(i-1)){take();++extra;}
if(accept(")"))a=node("tuple");else{a=expr();if(accept(",")){auto v=node("tuple","",{a});if(p()!=")")while(true){v->a().push_back(expr());if(!accept(",")||p()==")")break;}a=v;}need(")");}while(extra>0){need(")");--extra;}}else if(q=="[")a=node("lst","",args("]"));else if(q=="{"){
    a=node("dct");
    if(p()!="}"){
        auto first=expr();
        if(accept(":")){
            a->a().push_back(first);a->a().push_back(expr());
            while(accept(",")){a->a().push_back(expr());need(":");a->a().push_back(expr());}
        }else{
            a=node("set","",{first});
            while(accept(",")&&p()!="}")a->a().push_back(expr());
        }
    }
    need("}");
}else if(q=="."){dot_syntax=true;a=node("attr",id(),{node("name",".")});}else if(q=="from"){auto r=take();if(r.k!="ref")err("expected #module#");auto module=r.s.substr(1,r.s.size()-2);if(module.empty()||!ident0(module.front()))err_at("invalid module identifier",r);need("use");need("{");a=node("module",module,{expr()});need("}");}else if(t.k=="str")a=str(t);else if(t.k=="num")a=node("num",q);else if(q=="TRUE"||q=="FALSE"||q=="VOID"||q=="NULL")a=node("literal",q);else if(t.k=="id")a=node("name",q);else err_at("invalid expression "+q,t);
size_t chain=0;while(true){if(++chain>512)err("Expression chain limit exceeded");q=p();if(q=="."){if(dot_syntax&&token(i).line>token(i-1).line)break;take();if(token(i).k=="qmember"){auto t=take();auto name=unescape(t.s.substr(2,t.s.size()-4));if(name.empty())err("empty quoted member name");a=node("qattr",name,{a});}else a=node("attr",id(),{a});continue;}if(q=="("){if(a->k()=="name"&&a->t=="range")err("range() removed");take();bool function_args=(a->k()=="name"||a->k()=="attr")&&a->t=="function";auto v=args(")",function_args);if(function_args&&v.size()==2&&v[1]->k()=="lst")err("function arguments must be a tuple");v.insert(v.begin(),a);a=node("call","",move(v));continue;}if(q=="["){take();N b,c;if(p()!=":")b=expr();if(accept(":")){if(p()!="]")c=expr();a=node("slice","",{a,b,c});}else a=node("index","",{a,b});need("]");continue;}if(q=="NOT"&&p(1)=="in")q="NOT in";auto f=prec.find(q);if(f==prec.end()||f->second<minp)break;take();if(q=="NOT in")take();a=node("bin",q,{a,expr(f->second+(q=="**"?0:1))});}return a;}
};
// Normal mode remains eager: lex the complete source, compile a single
// program and execute nothing until the whole file has been validated.
// A large source uses reclaimable token chunks; ASTs are released after
// each complete top-level statement rather than retained beside bytecode.
static lvm::P compile_ordinary_source(string source){
    Parser parser=source.size()>=64*1024?Parser(std::move(source),Parser::Chunked{}):Parser(std::move(source));
    lvm::Compiler compiler;auto program=compiler.program();exception_ptr compile_error;
    if(parser.stream){
        // Reserving uninitialized instruction storage once avoids temporary
        // coexistence of two large vectors while growing the eager program.
        // Bound address-space reservation; tiny sources retain the old path.
        const auto hint=min<size_t>(parser.stream->tokens.size(),262144);
        try{program->ins.reserve(hint);}catch(const bad_alloc&){}
    }
    DepthGuard guard(parse_depth,512,"Parser nesting limit exceeded");
    while(parser.p()!="<EOF>"){
        if(parser.accept(";")){parser.discard_consumed();continue;}
        int line=parser.token(parser.i).line;auto st=parser.stmt();
        auto emit=[&](const N& node){
            node->line=line;if(compile_error)return;
            try{compiler.stmt(node,program);}catch(...){compile_error=current_exception();program.reset();}
        };
        if(st->k()=="stmt_group"){for(auto& part:st->a())emit(part);}else emit(st);
        parser.discard_consumed();
    }
    // As in the original eager path, a later parser error takes precedence
    // over an earlier compiler error. No source has been executed yet.
    if(compile_error)rethrow_exception(compile_error);
    return program;
}
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
#include "filemgr.hpp"
#include "os_module.hpp"
#include "systcm.hpp"
#include "native_loader.hpp"
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

// Only used in a scope-stable bytecode region. No Scope or Binding ABI
// change: native extensions, lazy resolvers and dynamic scopes fall back.
struct SlotCache {
    const Scope* scope=nullptr;
    const lvm::NameTable* symbols=nullptr;
    vector<Binding*> slots;
};
struct SlotCacheGuard {
    SlotCache*& active;
    SlotCache* previous;
    SlotCache cache;
    SlotCacheGuard(SlotCache*& active_,const S& s,const lvm::P& p,bool eligible)
        :active(active_),previous(active_){
        if(eligible&&!clvs_external_native&&p&&p->symbols&&!p->symbols->ids.empty()){
            for(auto q=s.get();q;q=q->parent_.get())if(q->resolver){eligible=false;break;}
            if(eligible){
                cache.scope=s.get();cache.symbols=p->symbols.get();
                cache.slots.resize(p->symbols->ids.size(),nullptr);
            }
        }
        active=cache.scope?&cache:nullptr;
    }
    ~SlotCacheGuard(){active=previous;}
    SlotCacheGuard(const SlotCacheGuard&)=delete;
    SlotCacheGuard& operator=(const SlotCacheGuard&)=delete;
};
// Flat lexical scopes with declarations can be recycled without leaking old
// bindings into the next iteration. Detached map nodes retain only unique
// scalar boxes, never observable aliases or heap objects. No Scope or Value
// ABI layout is changed. All other bodies keep the existing fresh-scope path.
[[gnu::noinline,gnu::cold]] static bool reusable_flat_frame(const lvm::P& p){
    if(!p||p->ins.size()>128)return false;
    bool declares=false;using O=lvm::Op;
    for(const auto& i:p->ins){
        if(i.fn||i.site||!i.blocks.empty())return false;
        switch(i.op){
        case O::Declare:{
            // Scope modifiers and non-scalar type contracts stay on the old path.
            if(has(i.names,"tmp")||has(i.names,"global")||!i.count)return false;
            const auto t=dtype(i.names);
            if(t!="int"&&t!="float"&&t!="bool"&&t!="any")return false;
            declares=true;break;
        }
        case O::Const:case O::Load:case O::Unary:case O::Binary:case O::Truth:
        case O::Jump:case O::JumpFalse:case O::JumpTrue:case O::Pop:
        case O::Store:case O::CompoundName:case O::Signal:case O::Nop:break;
        default:return false;
        }
    }
    return declares;
}
template<size_t Capacity>
struct BindingFrame {
    S scope;
    using Node=map<string,Binding>::node_type;
    boost::container::small_vector<Node,Capacity> spare;
    explicit BindingFrame(S child):scope(std::move(child)){}
    BindingFrame(const BindingFrame&)=delete;
    Node take(const string& name){
        for(size_t j=0;j<spare.size();++j)if(spare[j].key()==name){
            auto node=std::move(spare[j]);if(j+1<spare.size())spare[j]=std::move(spare.back());spare.pop_back();return node;
        }
        return {};
    }
    void bind(const string& name,const string& type,V value,bool c,bool tmp){
        if(scope->data.count(name))throw Error("already declared: "+name);
        auto checked=check(std::move(value),type);auto node=take(name);
        if(node.empty())scope->data.emplace(name,Binding{std::move(checked),type,c,tmp});
        else{node.mapped()=Binding{std::move(checked),type,c,tmp};scope->data.insert(std::move(node));}
    }
};
struct ReusableBodyFrame:BindingFrame<8> {
    using BindingFrame::BindingFrame;
    void recycle(){
        while(!scope->data.empty()){
            auto node=scope->data.extract(scope->data.begin());auto& v=node.mapped().v;
            if(v&&(v.use_count()!=1||(v->type_id!=LVSId::SmallInt&&v->type_id!=LVSId::Float&&v->type_id!=LVSId::Bool)))v.reset();
            spare.emplace_back(std::move(node));
        }
    }
};
// Escaping scopes are never recycled; idle call-frame nodes carry no Value references.
using CallFrameStorage=BindingFrame<16>;
struct CallFramePool {
    vector<unique_ptr<CallFrameStorage>> available;
    unique_ptr<CallFrameStorage> acquire(const S& parent){
        if(available.empty())return make_unique<CallFrameStorage>(scope(parent));
        auto f=std::move(available.back());available.pop_back();
        f->scope->parent_=parent;if(parent)f->scope->root=parent->root;else f->scope->root=f->scope;return f;
    }
    void release(unique_ptr<CallFrameStorage> f) noexcept {
        if(!f||!f->scope||f->scope.use_count()!=1||clvs_external_native||lumino_debug::active()||!lvs_gc_enabled||available.size()>=(adaptive_low_memory_enabled?4u:16u))return;
        try{
            auto& data=f->scope->data;
            while(!data.empty()){
                auto node=data.extract(data.begin());node.mapped().v.reset();
                if(f->spare.size()<(adaptive_low_memory_enabled?16u:64u))f->spare.emplace_back(std::move(node));
            }
            f->scope->resolver={};f->scope->parent_.reset();f->scope->root.reset();
            available.emplace_back(std::move(f));
        }catch(...){/* During unwinding allocation failure discards the cache, not the exception. */}
    }
};
struct CallFrameLease {
    CallFramePool& pool;CallFrameStorage*& active;CallFrameStorage* prev;unique_ptr<CallFrameStorage> frame;
    CallFrameLease(CallFramePool& p,CallFrameStorage*& a,const S& parent):pool(p),active(a),prev(a),frame(p.acquire(parent)){active=frame.get();}
    ~CallFrameLease(){active=prev;pool.release(std::move(frame));}
    CallFrameLease(const CallFrameLease&)=delete;
};
struct Runtime{CallFramePool call_frames;CallFrameStorage* active_call_frame=nullptr;unique_ptr<multitasks_impl::Manager> tasks;V local_builtin_set;uint64_t lvm_local_calls=0,lvm_local_ops=0,lvm_local_call_loops=0;bool lvm_local_enabled=true;rescon_impl::Controller resources;SlotCache* active_bindings=nullptr;uint64_t lvm_slot_hits=0,lvm_slot_misses=0,lvm_register_execs=0,lvm_register_calls=0,lvm_register_ops=0;bool vm_enabled;uint64_t vm_loops=0,lvm_instructions=0,lvm_generic_loops=0,lvm_fast_calls=0,lvm_tight_loops=0;map<string,shared_ptr<NativeModule>> extensions;S root;map<string,V> modules;set<string> loading;fs::path source,base;unique_ptr<mt19937_64> rng; mt19937_64& randomEngine(){if(!rng)rng=make_unique<mt19937_64>(random_device{}());return *rng;} void seedRandom(uint64_t seed){if(rng)rng->seed(seed);else rng=make_unique<mt19937_64>(seed);}int line=0;// A pooled worker shell retains only audited native function templates.
    // Every task gets fresh root/module wrappers/scopes, a fresh RNG seed,
    // a new resource epoch, and zeroed execution counters.
    map<weak_ptr<Value>,vector<weak_ptr<Scope>>,owner_less<weak_ptr<Value>>> default_imports;
    bool root_has_default=false;
    bool worker_shell=false;
    map<string,Binding> worker_builtins;
    map<string,map<string,Binding>> worker_module_templates;
    struct WorkerTag{};
    explicit Runtime(WorkerTag):vm_enabled(false),worker_shell(true){}
    Runtime(fs::path s,fs::path b,bool typed=lumino_vm::enabled()):vm_enabled(typed),source(s),base(b){const char* q=std::getenv("LUMINO_LVM_LOCAL");lvm_local_enabled=!q||string(q)!="0";lvs_gc_enabled=!clvs_external_native;root=scope();builtins(root);}
    ~Runtime(){tasks.reset();if(lvs_gc_enabled&&(root||!modules.empty())){root.reset();modules.clear();try{gc_collect();}catch(...){}}}
    void begin_worker(const fs::path& s,const fs::path& b,bool typed){
        vm_enabled=typed;source=s;base=b;resources=rescon_impl::Controller{};
        active_bindings=nullptr;active_call_frame=nullptr;call_frames.available.clear();generic_flow_cache.clear();generic_flow_clock=0;generic_frame_cache.clear();generic_ascii_chars.fill({});line=0;
        lvm_slot_hits=lvm_slot_misses=lvm_register_execs=lvm_register_calls=lvm_register_ops=0;
        vm_loops=lvm_instructions=lvm_generic_loops=lvm_fast_calls=lvm_tight_loops=0;lvm_local_calls=lvm_local_ops=lvm_local_call_loops=0;
        lvs_gc_enabled=!clvs_external_native;root=scope();builtins(root);
    }
    void end_worker() noexcept {
        tasks.reset();root.reset();modules.clear();loading.clear();extensions.clear();default_imports.clear();root_has_default=false;
        active_bindings=nullptr;active_call_frame=nullptr;call_frames.available.clear();generic_flow_cache.clear();generic_flow_clock=0;generic_frame_cache.clear();generic_ascii_chars.fill({});source.clear();base.clear();line=0;
        lvm_slot_hits=lvm_slot_misses=lvm_register_execs=lvm_register_calls=lvm_register_ops=0;
        vm_loops=lvm_instructions=lvm_generic_loops=lvm_fast_calls=lvm_tight_loops=0;lvm_local_calls=lvm_local_ops=lvm_local_call_loops=0;
        if(lvs_gc_enabled)try{gc_collect();}catch(...){}
        // Do not retain the last task's RNG state. Re-seeding once here
        // prepares fresh independent entropy for the next task.
    }
    static bool cacheable_worker_module(const string& n){
        return n=="math"||n=="Console"||n=="time"||n=="random";
    }
    void builtins(S s){if(worker_shell&&!worker_builtins.empty()&&s->data.empty()){s->data=worker_builtins;return;}for(string n:{"tuple","set","bytes","complex","byte","char"})declare(s,n,"any",native([n](A a){if(n=="byte"||n=="char"){if(a.size()!=1)throw Error("expected one argument");return check(a[0],n);}if(n=="complex"){if(a.size()>2)throw Error("expected at most two arguments");auto v=val("complex");v->z()={a.empty()?0:real(a[0]),a.size()<2?0:real(a[1])};return v;}if(a.size()>1)throw Error("expected at most one argument");if(n=="set"){
        auto r=val("set");
        if(a.empty())return r;
        if(clvs_hash_enabled()){
            auto dst=clvs_packed_set(r);auto src=a[0];
            const CLVSIntBuffer* buffer=nullptr;
            if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))buffer=&p->native_values;}
            if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))buffer=&p->native_values;}
            if(buffer&&dst){
                // Small integer sets are best built with a tiny ordered
                // vector. The hash index is constructed on first lookup;
                // avoid repeated dense-table capacity expansion for sparse keys.
                if(buffer->size()<=32){
                    auto& data=*dst->data;data.dense_mode=false;
                    auto& items=data.native_items;items.reserve(buffer->size());
                    for(size_t j=0;j<buffer->size();++j){
                        task_control::tick();auto key=buffer->get(j);
                        if(none_of(items.begin(),items.end(),[&](const auto& pair){return pair.first==key;}))items.emplace_back(key,0);
                    }
                    return r;
                }
                for(size_t j=0;j<buffer->size();++j){task_control::tick();dst->put(buffer->get(j),0);}return r;
            }
            if(src->type_id==LVSId::Set)if(auto p=clvs_packed_set(src);p&&dst){
                // Fresh untyped set, identical insertion order, independent on mutation.
                dst->data=p->data;return r;
            }
        }
        auto b=iterable(a[0]);for(auto&x:b)clvs_set_add(r,x);return r;
     }if(n=="bytes"){
        if(!a.empty()&&clvs_native_bytes(a[0]))return a[0]->clone();
        A b=a.empty()?A{}:iterable(a[0]);vector<unsigned char> raw;raw.reserve(b.size());for(auto&x:b){check(x,"byte");raw.push_back(static_cast<unsigned char>(small(x)));}return packed_bytes(std::move(raw));
    }A b=a.empty()?A{}:iterable(a[0]);return arr(b,n);}));local_builtin_set=s->data.at("set").v;if(worker_shell)worker_builtins=s->data;}
V functionv(const shared_ptr<lvm::Function>& f,S s){
    auto v=val(f->cls?"class":"function");v->s()=f->name;v->bytecode()=f;v->scope()=s;return v;
}
S virtual_scope(V f,const A& args){
    auto def=f->bytecode();auto s=scope(f->scope());
    if(args.size()>def->params.size())throw Error("too many arguments");
    for(size_t j=0;j<def->params.size();++j){
        auto& param=def->params[j];if(j>=args.size())throw Error("missing argument "+param.name);
        declare(s,param.name,dtype(param.types),args[j],has(param.types,"const"),has(param.types,"tmp"));
    }return s;
}
[[gnu::noinline]] V pooled_ordinary_call(const V& f,std::span<const V> args){
    {V quick;if(try_generic_frame(f,args,quick))return quick;}
    const auto& def=f->bytecode();CallFrameLease lease(call_frames,active_call_frame,f->scope());
    auto s=lease.frame->scope;const auto& ps=def->params;
    if(args.size()>ps.size())throw Error("too many arguments");
    for(size_t j=0;j<ps.size();++j){
        const auto& p=ps[j];if(j>=args.size()&&!p.fallback)throw Error("missing argument "+p.name);
        lease.frame->bind(p.name,dtype(p.types),j<args.size()?args[j]:execute(p.fallback,s),has(p.types,"const"),has(p.types,"tmp"));
    }
    V r=val();try{execute(def->body,s);}catch(Jump& j){if(j.k!="return"){s->cleanup();throw Error("loop target not inside this function");}r=j.v;}catch(...){s->cleanup();throw;}s->cleanup();return check(r,def->ret);
}
V call(V f,A a){
    diagnostics_stack::Frame observed(diagnostics_stack::enabled&&f&&(f->type_id==LVSId::Function||f->type_id==LVSId::Class)&&f->bytecode()?string_view(f->bytecode()->name):string_view("<native>"),line);
    try{
    task_control::poll();
    DepthGuard guard(call_depth,512,"Recursion limit exceeded");
    if(f->type_id==LVSId::Native){adaptive_profile::Trace trace("<native>");return f->fn()(std::move(a));}
    if(f->type_id==LVSId::Class){
        adaptive_profile::Trace trace(f->bytecode()->name);
        auto obj=val("instance");obj->s()=f->s();obj->parent()=f;obj->scope()=scope(f->scope());declare(obj->scope(),"self","any",obj);
        vector<V> chain;for(auto c=f;c;c=c->parent())chain.push_back(c);reverse(chain.begin(),chain.end());
        for(auto& c:chain){
            if(c->bytecode()->module.empty()){
                auto parent=val("instance");parent->s()="super";parent->scope()=scope();
                for(auto& [key,b]:obj->scope()->data)if(b.v->type_id==LVSId::Function)declare(parent->scope(),key,"any",b.v,true);
                obj->scope()->data[string(1,char(31))+"super"]={parent,"any",true,false};
            }
            execute(c->bytecode()->body,obj->scope(),{},true);
        }
        obj->scope()->data.erase(string(1,char(31))+"super");
        obj->scope()->cleanup();if(obj->scope()->data.count("init"))call(obj->scope()->get("init"),std::move(a));else if(!a.empty())throw Error("class has no constructor");return obj;
    }
    if(f->type_id!=LVSId::Function)throw Error("not callable");
    auto def=f->bytecode();
    if(def->deferred)adaptive_lazy::materialize(def);
    adaptive_profile::Trace trace(def->name);
    lumino_debug::FrameGuard debug_frame(def->name,f->scope());
    if(vm_enabled&&!lvm_local_enabled){V quick;if(try_typed_collection_call(f,std::span<const V>(a.data(),a.size()),quick))return quick;}
    if(vm_enabled&&!clvs_external_native&&def->compact_call){
        bool guarded=true;
        if(def->compact_call->recursive){guarded=false;for(auto p=f->scope();p;p=p->parent()){
            auto it=p->data.find(def->name);if(it!=p->data.end()){guarded=it->second.v==f;break;}if(p->resolver)break;}}
        int64_t result;if(guarded&&lce::execute(*def->compact_call,a,result)){++lvm_fast_calls;return integer_small(result);}
    }
    if(vm_enabled&&lvm_local_enabled&&!clvs_external_native&&!task_control::current&&!lumino_debug::active()&&def->local_code&&!def->compact_call&&!def->fast_body&&!def->virtual_body&&a.size()==def->params.size()){
        boost::container::small_vector<const Value*,16> seen;
        if(!prefer_typed_numeric_loop(f,std::span<const V>(a.data(),a.size()))&&local_guard(f,seen)){++lvm_local_calls;++lvm_fast_calls;return execute_local(f,std::span<const V>(a.data(),a.size()));}
    }
    if(!lumino_debug::active()&&def->virtual_body)return execute(def->virtual_body,virtual_scope(f,a),{},false,nullptr,def);
    if(!lumino_debug::active()&&can_register_call(f,a.size()))return register_call(f,a.data(),a.size());
    if(def->params.empty()&&a.empty()&&lvm::scope_free(def->body)){
        // No local declarations or captured call scope: execute in the lexical parent.
        V r=val();try{execute(def->body,f->scope());}catch(Jump& j){if(j.k!="return")throw Error("loop target not inside this function");r=j.v;}return check(r,def->ret);
    }
    if(!clvs_external_native&&!lumino_debug::active()&&lvs_gc_enabled)return pooled_ordinary_call(f,std::span<const V>(a.data(),a.size()));
    auto s=scope(f->scope());const auto& ps=def->params;
    if(a.size()>ps.size())throw Error("too many arguments");
    for(size_t i=0;i<ps.size();i++){const auto& p=ps[i];if(i>=a.size()&&!p.fallback)throw Error("missing argument "+p.name);declare(s,p.name,dtype(p.types),i<a.size()?a[i]:execute(p.fallback,s),has(p.types,"const"),has(p.types,"tmp"));}
    V r=val();try{execute(def->body,s);}catch(Jump& j){if(j.k!="return"){s->cleanup();throw Error("loop target not inside this function");}r=j.v;}catch(...){s->cleanup();throw;}s->cleanup();return check(r,def->ret);
    }catch(const LocatedError&){throw;}catch(const Error& e){if(diagnostics_stack::enabled)throw LocatedError(e.what(),line);throw;}
}
V member(V v,string n){if(v->k()=="smanip_view")return smanip_impl::bind(v->parent(),n);if(v->k()=="string"&&n=="smanip"){auto it=modules.find("smanip");if(it==modules.end()||!it->second->ready())throw Error("smanip: use addm //smanip// and smanip.init() first");auto view=val("smanip_view");view->parent()=v;return view;}if(v->k()=="string"&&smanip_impl::legacy(n))return smanip_impl::bind(v,n);if(v->k()=="web_element"){if(n=="children")return arr(v->a());return v->scope()->get(n);}if(v->k()=="module"){if(n=="init")return native([this,v](A a){if(!a.empty())throw Error("init takes no arguments");initialize(v);return val();});if(!v->ready())throw Error("module "+v->s()+" not initialized");if(v->s()=="OS"&&n=="environ")return v->scope()->get("getenviron")->fn()({});if(code_extension::name(n)){auto it=v->scope()->data.find(pkg_binding());if(it!=v->scope()->data.end())return pkg_export(it->second.v);}if(n.empty()||n[0]=='_'||(v->s()=="."&&(!ident0(n.front())||!all_of(n.begin(),n.end(),identc)))||!v->scope()->data.count(n)||(v->s()!="."&&wildcard_imported(v->scope(),n)))throw Error("unknown module member "+n);auto result=v->scope()->get(n);return pkg_is(result)?pkg_export(result):result;}if(v->k()=="instance"||v->k()=="enum"){if(v->scope()->data.count(n))return v->scope()->get(n);if(n!="type")throw Error("unknown attribute "+n);}if(v->k()=="enumval"&&n=="index")return integer(v->i());if(n=="int"){if(v->k()=="int")return v;if(v->k()=="float"&&isfinite(v->d()))return integer(cpp_int(v->d()));if(v->k()=="bool")return integer(v->b());return integer(parseint(stringval(v)));}if(n=="float")return num(v->k()=="string"?parse_float(v->sread()):real(v));if(n=="str"||n=="string")return text(show(v));if(n=="bool")return make_lumino_bool(truth(v));if(n=="type")return native([v](A a){require_arity(a,0,0,"type");return text(typenamev(v));});if(n=="len")return native([v](A a){require_arity(a,0,0,"len");if(v->type_id==LVSId::Tuple||v->type_id==LVSId::List||v->type_id==LVSId::Bytes||v->type_id==LVSId::Set||v->type_id==LVSId::Dict)return integer(clvs_collection_size(v));return integer(iterable(v).size());});if(n=="contains")return native([v](A a){require_arity(a,1,1,"contains");return make_lumino_bool(contains(v,a[0]));});if(n=="copy"||n=="deepCopy")return native([v,n](A a){require_arity(a,0,0,n.c_str());function<V(V,int)> cp=[&](V x,int d){if(d>80)throw Error("copy nesting too deep");if(clvs_native_bytes(x))return x->clone();if(n=="deepCopy"&&x->type_id==LVSId::Tuple){A items;auto view=clvs_sequence(x);items.reserve(view.size());for(const auto& item:view)items.push_back(cp(item,d+1));if(auto t=dynamic_cast<const LVSTypedTuple*>(x.get()))return static_pointer_cast<Value>(gc_make<LVSFixedTypedTuple>(t->element_type,std::move(items)));return arr(std::move(items),"tuple");}auto r=x->clone();if(n=="deepCopy"){if(r->has_sequence())for(auto&y:r->a())y=cp(y,d+1);if(r->type_id==LVSId::Dict)for(auto&p:r->dict()){p.first=cp(p.first,d+1);p.second=cp(p.second,d+1);}}return r;};return cp(v,0);});
if(n=="find"||n=="count")return native([v,n](A a){require_arity(a,1,1,n.c_str());auto x=a[0];if(clvs_hash_enabled()&&x->type_id==LVSId::SmallInt){
    const CLVSIntBuffer* buffer=nullptr;
    if(v->type_id==LVSId::List){if(auto p=clvs_native_list(v))buffer=&p->native_values;}
    if(v->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(v))buffer=&p->native_values;}
    if(buffer){auto key=x->small_value();if(n=="count")return integer(buffer->count(key));auto pos=buffer->find_index(key);return pos==CLVSIntBuffer::not_found?integer(-1):integer(pos);}
}if(auto p=clvs_native_bytes(v)){if(p->empty())return integer(n=="find"?-1:0);require_comparable(x);auto b=byte_query(x);if(b<0)return integer(n=="find"?-1:0);auto c=static_cast<unsigned char>(b);if(n=="count")return integer(std::count(p->begin(),p->end(),c));auto it=std::find(p->begin(),p->end(),c);return integer(it==p->end()?-1:static_cast<long long>(it-p->begin()));}if(v->type_id==LVSId::Set&&n=="find"){auto pos=clvs_set_find(v,x);return pos==clvs_missing?integer(-1):integer(pos);}if(v->type_id==LVSId::Dict&&n=="find"){auto pos=clvs_dict_find(v,x);return pos==clvs_missing?integer(-1):integer(pos);}A owned;CLVSSequenceView items;if(v->type_id==LVSId::List||v->type_id==LVSId::Tuple||v->type_id==LVSId::Bytes)items=clvs_sequence(v);else if(v->type_id==LVSId::Set){auto& a=clvs_set_entries(v);items={a.data(),a.size()};}else{owned=iterable(v);items={owned.data(),owned.size()};}long long c=0;for(size_t j=0;j<items.size();j++)if(equal(items[j],x)){if(n=="find")return integer(j);c++;}return integer(n=="find"?-1:c);});
if(v->k()=="lst"||v->k()=="set"){if(n=="append"||n=="insert"||n=="add")return native([v,n](A a){if(n=="insert"){require_arity(a,2,2,"insert");auto i=small(a[0]);if(i<0)i+=v->a().size();i=max(0LL,min(i,(long long)v->a().size()));auto item=list_element(v,a[1]);if(v->k()!="set"||!contains(v,item))v->a().insert(v->a().begin()+i,item);}else{require_arity(a,1,1,n.c_str());auto item=list_element(v,a[0]);if(v->type_id==LVSId::Set)clvs_set_add(v,item);else if(!clvs_scalar_append(v,item))v->a().push_back(item);}return val();});if(n=="del"||n=="pop")return native([v,n](A a){require_arity(a,0,1,n.c_str());if(clvs_hash_enabled()&&v->type_id==LVSId::List)if(auto p=clvs_native_list(v)){
    if(a.empty())return integer_small(p->native_values.pop_back());auto i=idx(a.at(0),p->native_values.size());return integer_small(p->native_values.erase_at(i));
}if(clvs_hash_enabled())if(auto p=clvs_scalar_list(v))return p->erase_at(idx(a.empty()?integer(-1):a.at(0),p->size()));auto i=idx(a.empty()?integer(-1):a.at(0),v->a().size());auto x=v->a()[i];v->a().erase(v->a().begin()+i);return x;});if(n=="sort")return native([v](A a){require_arity(a,0,0,"sort");clvs_sequence_sort(v);return val();});if(n=="reverse")return native([v](A a){require_arity(a,0,0,"reverse");if(clvs_hash_enabled()&&v->type_id==LVSId::List)if(auto p=clvs_native_list(v)){p->native_values.reverse();return val();}if(clvs_hash_enabled())if(auto p=clvs_scalar_list(v)){p->reverse();return val();}reverse(v->a().begin(),v->a().end());return val();});if(n=="clear")return native([v](A a){require_arity(a,0,0,"clear");if(clvs_hash_enabled()&&v->type_id==LVSId::List)if(auto p=clvs_native_list(v)){p->native_values.clear();return val();}if(clvs_hash_enabled())if(auto p=clvs_scalar_list(v)){p->clear();return val();}v->a().clear();return val();});if(n=="discard")return native([v](A a){require_arity(a,1,1,"discard");v->a().erase(remove_if(v->a().begin(),v->a().end(),[&](V x){return equal(x,a.at(0));}),v->a().end());return val();});if(n=="union"||n=="intersection"||n=="difference")return native([v,n](A a){require_arity(a,1,1,n.c_str());auto b=a[0];auto r=val("set");for(auto&x:v->a())if(n=="union"||(contains(b,x)==(n=="intersection")))clvs_set_add(r,x);if(n=="union")for(auto&x:iterable(b))clvs_set_add(r,x);return r;});}
if(v->k()=="dct"){if(n=="add")return native([v](A a){require_arity(a,2,2,"dict.add");dictput(v,a[0],a[1]);return val();});if(n=="del")return native([v](A a){require_arity(a,1,1,"dict.del");if(a[0]->type_id==LVSId::SmallInt)if(auto p=clvs_packed_dict(v)){int64_t value;if(!p->erase_key(a[0]->small_value(),value))throw Error("KeyError");return integer_small(value);}for(auto it=v->dict().begin();it!=v->dict().end();++it)if(equal(it->first,a.at(0))){auto x=it->second;v->dict().erase(it);return x;}throw Error("KeyError");});if(n=="clear")return native([v](A a){require_arity(a,0,0,"dict.clear");if(auto p=clvs_packed_dict(v)){p->clear_packed();return val();}v->dict().clear();return val();});if(n=="keys"||n=="values"||n=="items")return native([v,n](A a){require_arity(a,0,0,n.c_str());if(auto p=clvs_packed_dict(v)){
        if(n!="items"){vector<int64_t> values;values.reserve(p->count());p->visit_ordered([&](int64_t k,int64_t x){values.push_back(n=="keys"?k:x);});return static_pointer_cast<Value>(gc_make<LVSCompactIntList>(std::move(values)));}
        A result;result.reserve(p->count());p->visit_ordered([&](int64_t k,int64_t x){result.push_back(arr({integer_small(k),integer_small(x)},"tuple"));});return arr(std::move(result));
    }A r;for(auto&p:v->dict())r.push_back(n=="keys"?snapshot_dict_key(p.first):n=="values"?p.second:arr({snapshot_dict_key(p.first),p.second},"tuple"));return arr(r);});}

throw Error("unknown member "+n);}
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("Os")
#endif
// Implemented after Runtime, so worker contexts own their callbacks and GC.
V multitask_create(A a);
V multitask_start(A a);
void multitask_module(const function<void(string,V)>& add);
string pkg_key(const string& name){return string(1,char(31))+"method:"+name;}
string pkg_binding(){return string(1,char(31))+"pkgExtension";}
V pkg_find(S target,const string& name,bool exported){
    if(!target||name.empty()||(exported&&name[0]=='_'))throw Error("private or empty package method "+name);
    auto key=pkg_key(name);if(!target->data.count(key)&&target->resolver)target->resolver(key);
    auto i=target->data.find(key);if(i==target->data.end()||i->second.v->type_id!=LVSId::Function)throw Error("unknown package method "+name);
    return i->second.v;
}
bool pkg_is(const V& v){return v&&v->type_id==LVSId::Module&&v->s()=="pkgExtension";}
bool pkg_public(const V& v){return v->scope()->data.count("_public")!=0;}
V pkg_view(S target,bool exported,bool ready,bool link_lmc=true){
    auto v=val("module");v->s()="pkgExtension";v->scope()=scope(target);v->ready()=ready;
    if(exported)declare(v->scope(),"_public","any",val(),true);
    weak_ptr<Scope> weak=target;
    declare(v->scope(),"method","any",native([this,weak,exported](A a){
        rescon_impl::arity(a,2);
        if(a[1]->type_id!=LVSId::Tuple)throw Error("pkgExtension.method expects a tuple; use (value,) for one argument");
        return call(pkg_find(weak.lock(),stringval(a[0]),exported),tupleargs(a[1]));
    }),true);
    code_extension::bind(v->scope());
    if(link_lmc)v->scope()=internal_lmc::link(base,"codeExtension",v->scope());
    return v;
}
V pkg_import(S target){
    auto key=pkg_binding();if(auto it=target->data.find(key);it!=target->data.end())return it->second.v;
    auto v=pkg_view(target,false,false);declare(target,key,"any",v,true);
    if(!modules.count("pkgExtension"))modules["pkgExtension"]=v;
    return v;
}
V pkg_export(const V& v){
    if(!v->ready())throw Error("pkgExtension not initialized");
    if(pkg_public(v))return v;
    auto& data=v->scope()->data;if(auto it=data.find("_export");it!=data.end())return it->second.v;
    auto view=pkg_view(v->scope()->parent(),true,true);declare(v->scope(),"_export","any",view,true);return view;
}
V nativeModule(string n,bool link_lmc=true){auto v=val("module");v->s()=n;v->scope()=scope();
if(worker_shell&&cacheable_worker_module(n)){
    if(auto it=worker_module_templates.find(n);it!=worker_module_templates.end()){
        for(auto& [key,b]:it->second){
            auto item=b.v->type_id==LVSId::Native?b.v:b.v->clone();
            declare(v->scope(),key,b.type,std::move(item),b.constant,b.tmp);
        }
        if(link_lmc)v->scope()=internal_lmc::link(base,n,v->scope());
        return v;
    }
}
auto add=[&](string k,V f){
    if(f->type_id==LVSId::Native&&(n=="math"||n=="time"||n=="random")){
        size_t low=1,high=1;
        if(n=="math"){
            if(has({"gcd","lcm","hypot"},k)){low=0;high=numeric_limits<size_t>::max();}
            else if(has({"log","comb","perm"},k))high=2;
            else if(has({"pow","atan2","fmod","remainder","copysign","nextafter","isclose","sumprod","dist","ldexp"},k))low=high=2;
            else if(k=="fma")low=high=3;
        }else if(n=="time"){
            if(has({"time","start","date","datetime"},k))low=high=0;
        }else{
            if(k=="random")low=high=0;
            else if(has({"randint","uniform"},k))low=high=2;
            else if(has({"choices","sample"},k))high=2;
        }
        if(high!=numeric_limits<size_t>::max()){
            auto original=f->fn();
            f=native([original=std::move(original),low,high,k](A a){require_arity(a,low,high,k.c_str());return original(std::move(a));});
        }
    }
    declare(v->scope(),k,"any",f);
};if(n=="lumlan"){add("cprint",native([](A a){{lock_guard<mutex> lock(multitasks_impl::console_mutex);for(auto&x:a)cout<<show(x);cout.flush();}return val();}));add("function",native([this](A a){return call(root->get(stringval(a.at(0))),tupleargs(a.at(1)));}));}
else if(n=="random"){add("random",native([this](A){return num(generate_canonical<double,53>(randomEngine()));}));add("randint",native([this](A a){auto x=asint(a.at(0)),y=asint(a.at(1));if(y<x)throw Error("empty random interval");cpp_int r=y-x;if(r==0)return integer(x);unsigned bits=boost::multiprecision::msb(r)+1;cpp_int z;do{z=0;for(unsigned i=0;i<bits;i+=64)z|=cpp_int(randomEngine()())<<i;z&=(cpp_int(1)<<bits)-1;}while(z>r);return integer(x+z);}));add("uniform",native([this](A a){double x=real(a.at(0)),y=real(a.at(1));return num(x+(y-x)*generate_canonical<double,53>(randomEngine()));}));add("seed",native([this](A a){seedRandom(static_cast<uint64_t>(small(a.at(0))));return val();}));add("choice",native([this](A a){auto r=iterable(a.at(0));if(r.empty())throw Error("empty choice");return r[uniform_int_distribution<size_t>(0,r.size()-1)(randomEngine())];}));add("shuffle",native([this](A a){auto r=a.at(0);if(r->k()!="lst")throw Error("expected lst");shuffle(r->a().begin(),r->a().end(),randomEngine());return val();}));for(string k:{"choices","sample"})add(k,native([this,k](A a){auto r=iterable(a.at(0));auto count=a.size()>1?small(a[1]):1;if(count<0||(k=="sample"&&size_t(count)>r.size())||(count&&r.empty()))throw Error("invalid sample size");A b;if(k=="sample"){shuffle(r.begin(),r.end(),randomEngine());b.assign(r.begin(),r.begin()+count);}else {multitasks_impl::memory_preflight(static_cast<size_t>(count),sizeof(V));for(long long j=0;j<count;j++){task_control::tick();b.push_back(r[uniform_int_distribution<size_t>(0,r.size()-1)(randomEngine())]);}}return arr(b);}));}
else if(n=="time"){auto steady=[](){return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();};add("time",native([](A){return num(chrono::duration<double>(chrono::system_clock::now().time_since_epoch()).count());}));add("start",native([steady](A){return num(steady());}));add("end",native([steady](A a){return num(steady()-real(a.at(0)));}));for(string k:{"wait","sleep"})add(k,native([](A a){double x=real(a.at(0));if(x<0||!isfinite(x))throw Error("invalid duration");task_control::sleep(x);return val();}));for(string k:{"date","datetime"})add(k,native([k](A){lock_guard<mutex> lock(multitasks_impl::calendar_mutex);auto t=chrono::system_clock::to_time_t(chrono::system_clock::now());ostringstream s;s<<put_time(localtime(&t),k=="date"?"%Y-%m-%d":"%Y-%m-%dT%H:%M:%S");return text(s.str());}));}
else if(n=="math"){double pi=acos(-1.0);add("pi",num(pi));add("e",num(exp(1.0)));add("tau",num(2*pi));add("inf",num(INFINITY));add("nan",num(NAN));map<string,double(*)(double)> f={{"sqrt",sqrt},{"cbrt",cbrt},{"sin",sin},{"cos",cos},{"tan",tan},{"asin",asin},{"acos",acos},{"atan",atan},{"sinh",sinh},{"cosh",cosh},{"tanh",tanh},{"asinh",asinh},{"acosh",acosh},{"atanh",atanh},{"log2",log2},{"log10",log10},{"log1p",log1p},{"exp",exp},{"exp2",exp2},{"expm1",expm1},{"fabs",fabs},{"gamma",tgamma},{"lgamma",lgamma},{"erf",erf},{"erfc",erfc}};for(auto&[k,fn]:f)add(k,native([fn](A a){return num(fn(real(a.at(0))));}));map<string,double(*)(double,double)> g={{"pow",pow},{"atan2",atan2},{"fmod",fmod},{"remainder",remainder},{"copysign",copysign},{"nextafter",nextafter}};for(auto&[k,fn]:g)add(k,native([fn](A a){return num(fn(real(a.at(0)),real(a.at(1))));}));for(string k:{"ceil","floor","trunc"})add(k,native([k](A a){double x=real(a.at(0));if(!isfinite(x))throw Error("nonfinite number");return integer(cpp_int(k=="ceil"?ceil(x):k=="floor"?floor(x):trunc(x)));}));add("log",native([](A a){double x=log(real(a.at(0)));return num(a.size()>1?x/log(real(a[1])):x);}));add("degrees",native([pi](A a){return num(real(a.at(0))*180/pi);}));add("radians",native([pi](A a){return num(real(a.at(0))*pi/180);}));add("factorial",native([](A a){auto n=asint(a.at(0));if(n<0)throw Error("negative factorial");cpp_int r=1;for(cpp_int i=2;i<=n;i++){task_control::tick();r*=i;if(multitasks_impl::active_memory_budget)multitasks_impl::memory_preflight((boost::multiprecision::msb(r)/8)+1);}return integer(r);}));add("isqrt",native([](A a){auto n=asint(a.at(0));if(n<0)throw Error("negative isqrt");return integer(boost::multiprecision::sqrt(n));}));for(string k:{"gcd","lcm"})add(k,native([k](A a){cpp_int r=k=="gcd"?0:1;for(auto&v:a){cpp_int x=asint(v);if(x<0)x=-x;cpp_int p=r,q=x;while(q!=0){task_control::tick();cpp_int t=p%q;p=q;q=t;}if(k=="gcd")r=p;else if(p==0)r=0;else r=r/p*x;}return integer(r);}));for(string k:{"comb","perm"})add(k,native([k](A a){cpp_int n=asint(a.at(0)),m=a.size()>1?asint(a[1]):n;if(n<0||m<0)throw Error("invalid count");if(m>n)return integer(0);cpp_int r=1;for(cpp_int j=0;j<m;j++){task_control::tick();r*=n-j;if(k=="comb")r/=j+1;if(multitasks_impl::active_memory_budget)multitasks_impl::memory_preflight((boost::multiprecision::msb(r)/8)+1);}return integer(r);}));for(string k:{"isfinite","isinf","isnan","isncv"})add(k,native([k](A a){auto v=a.at(0);if(k=="isncv")return make_lumino_bool(is_ncv(v));if(v->is_integer())return make_lumino_bool(k=="isfinite");double x=real(v);return make_lumino_bool(k=="isfinite"?isfinite(x):k=="isinf"?isinf(x):isnan(x));}));add("isclose",native([](A a){double x=real(a.at(0)),y=real(a.at(1));return make_lumino_bool(x==y||(isfinite(x)&&isfinite(y)&&abs(x-y)<=1e-9*max(abs(x),abs(y))));}));add("prod",native([](A a){V r=integer(1);for(auto&x:iterable(a.at(0)))r=op("*",r,x);return r;}));add("fsum",native([](A a){return num(exact_fsum(iterable(a[0])));}));add("sumprod",native([](A a){auto x=iterable(a.at(0)),y=iterable(a.at(1));if(x.size()!=y.size())throw Error("length mismatch");V r=integer(0);for(size_t i=0;i<x.size();i++)r=op("+",r,op("*",x[i],y[i]));return r;}));add("fma",native([](A a){return num(fma(real(a.at(0)),real(a.at(1)),real(a.at(2))));}));add("hypot",native([](A a){double r=0;for(auto&v:a)r=hypot(r,real(v));return num(r);}));add("dist",native([](A a){auto x=iterable(a.at(0)),y=iterable(a.at(1));if(x.size()!=y.size())throw Error("length mismatch");double r=0;for(size_t i=0;i<x.size();i++)r=hypot(r,real(x[i])-real(y[i]));return num(r);}));add("frexp",native([](A a){int e;double x=frexp(real(a.at(0)),&e);return arr({num(x),integer(e)},"tuple");}));add("ldexp",native([](A a){double x=real(a[0]);auto exponent=asint(a[1]);if(exponent<INT_MIN||exponent>INT_MAX)throw Error("OverflowError: math.ldexp exponent out of range");double result=ldexp(x,exponent.convert_to<int>());if(isfinite(x)&&isinf(result))throw Error("OverflowError: math.ldexp result out of range");return num(result);}));add("modf",native([](A a){double i;double r=modf(real(a.at(0)),&i);return arr({num(r),num(i)},"tuple");}));add("ulp",native([](A a){double x=abs(real(a[0]));if(!isfinite(x))return num(x);if(x==numeric_limits<double>::max())return num(x-nextafter(x,0.0));return num(nextafter(x,INFINITY)-x);}));}
else if(n=="OS"){for(auto& entry:os_functions())add(entry.first,entry.second);}
else if(n=="systcm"){for(auto& entry:systcm_functions())add(entry.first,entry.second);}
else if(n=="filemgr"){for(auto& entry:filemgr_functions())add(entry.first,entry.second);}
else if(n=="smanip"){}
else if(n=="multitasks"){multitask_module(add);}
else if(n=="Console"){console_impl::install(add);}
else if(code_extension::name(n)){return pkg_view(root,false,true,link_lmc);}
else if(n=="rescon"){
    for(auto& e:resources.functions())add(e.first,e.second);
    add("gc_collect",native([](A a){rescon_impl::arity(a,0);return integer(gc_collect());}));
    add("gc_enabled",native([](A a){rescon_impl::arity(a,0);return make_lumino_bool(lvs_gc_enabled);}));
    add("modules",native([this](A a){rescon_impl::arity(a,0);auto result=val("dct");for(auto& e:modules)dictput(result,text(e.first),text(e.second->ready()?"INITIALIZED":"LOADED"));return result;}));
    add("is_loaded",native([this](A a){rescon_impl::arity(a,1);return make_lumino_bool(modules.count(stringval(a[0]))!=0);}));
    add("vm_enabled",native([this](A a){rescon_impl::arity(a,0);return make_lumino_bool(vm_enabled);}));
    add("vm_loops",native([this](A a){rescon_impl::arity(a,0);return integer(vm_loops);}));
    add("lvm_enabled",native([](A a){rescon_impl::arity(a,0);return make_lumino_bool(true);}));
    add("lvm_instructions",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_instructions);}));
    add("lvm_generic_loops",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_generic_loops);}));
    add("lvm_slot_hits",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_slot_hits);}));
    add("lvm_slot_misses",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_slot_misses);}));
    add("lvm_fast_calls",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_fast_calls);}));
    add("lvm_local_calls",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_local_calls);}));
    add("lvm_local_ops",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_local_ops);}));
    add("lvm_local_call_loops",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_local_call_loops);}));
    add("lvm_register_execs",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_register_execs);}));
    add("lvm_register_calls",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_register_calls);}));
    add("lvm_register_ops",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_register_ops);}));
    add("lvm_tight_loops",native([this](A a){rescon_impl::arity(a,0);return integer(lvm_tight_loops);}));
    add("is_initialized",native([this](A a){rescon_impl::arity(a,1);auto i=modules.find(stringval(a[0]));return make_lumino_bool(i!=modules.end()&&i->second->ready());}));
}
else {throw Error("unknown native module "+n);}
if(worker_shell&&cacheable_worker_module(n)){
    map<string,Binding> prepared;
    for(auto& [key,b]:v->scope()->data){
        // Native wrappers are not mutable through the isolated Lumino API;
        // mutable scalar constants must never be exposed from the template.
        if(b.v->type_id==LVSId::Native)prepared.emplace(key,b);
        else if(b.v->type_id==LVSId::Float){auto fresh=b;fresh.v=b.v->clone();prepared.emplace(key,std::move(fresh));}
        else {prepared.clear();break;} // future unsupported member: no cache
    }
    if(!prepared.empty())worker_module_templates.emplace(n,std::move(prepared));
}
if(link_lmc)v->scope()=internal_lmc::link(base,n,v->scope());
return v;}
#if defined(LUMINO_COMPACT_BUILD) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
bool standard(const string& n){return (n=="lumlan"&&lumino_legacy_syntax())||n=="Console"||code_extension::name(n)||n=="math"||n=="random"||n=="time"||n=="filemgr"||n=="OS"||n=="systcm"||n=="smanip"||n=="rescon"||n=="multitasks";}
V load(string n){
    if(code_extension::name(n))return pkg_import(root);
    if(n=="lumlan"&&!lumino_legacy_syntax())throw Error("lumlan replaced by Console and pkgExtension; set LUMINO_LEGACY=1 temporarily to migrate old scripts");
    if(multitasks_impl::worker&&!multitasks_impl::supported_module(n))throw Error("multitasks: module unavailable in isolated worker: "+n);
    if(modules.count(n))return modules[n];
    if(n.rfind("_native_",0)==0)throw Error("private native module");
    auto v=val("module");v->s()=n;
    if(!standard(n)){
        for(auto p:{source/(n+".lmno"),source/(n+".lmc"),source/"modules"/(n+".lmno"),source/"modules"/(n+".lmc"),base/"modules"/(n+".lmno"),base/"modules"/(n+".lmc"),base.parent_path()/"modules"/(n+".lmno"),base.parent_path()/"modules"/(n+".lmc")})
            if(fs::is_regular_file(p)){v->module_path()=lpm_paths::utf8(p);break;}
        if(v->module_path().empty()){auto p=lpm_paths::external()/n/(n+".lmno");if(fs::is_regular_file(p))v->module_path()=lpm_paths::utf8(p);}
        if(v->module_path().empty()){auto p=lpm_paths::external()/n/(n+".lmc");if(fs::is_regular_file(p))v->module_path()=lpm_paths::utf8(p);}
        if(v->module_path().empty()){auto p=native_package_path(n);if(fs::is_regular_file(p)){v->module_path()=lpm_paths::utf8(p);v->native_path()=true;}}
        if(v->module_path().empty())throw Error("module not found: "+n+" (try lpm install "+n+")");
    }
    modules[n]=v;return v;
}
shared_ptr<NativeModule> extension(V v){
    if(multitasks_impl::worker||(tasks&&tasks->running()))throw Error("multitasks: native extensions prohibited while tasks run");
    if(extensions.count(v->s()))return extensions.at(v->s());
    NativeHost host{source,[this](V f,A args){return call(f,args);}};
    clvs_external_native=true;gc_disable_for_native();auto module=open_native(v->s(),lpm_paths::from_utf8(v->module_path()),host);extensions[v->s()]=module;return module;
}
// These bookkeeping names cannot be written in Lumino source. Keeping them
// in the lexical scope makes pooled-frame reuse, GC and scope lifetime safe.
static string import_origin_key(const string& name){return string(1,char(31))+"import-origin:"+name;}
static string default_pending_key(const string& name){return string(1,char(31))+"default-pending:"+name;}
static bool import_bookkeeping(const string& name){
    return name.starts_with("\x1f" "import-origin:")||name.starts_with("\x1f" "default-pending:");
}
static bool wildcard_imported(const S& s,const string& name){
    // No bookkeeping at all in ordinary/native module scopes.
    if(s->data.empty()||s->data.begin()->first.empty()||s->data.begin()->first.front()!=char(31))return false;
    auto it=s->data.find(import_origin_key(name));
    return it!=s->data.end()&&it->second.type=="wildcard";
}
void mark_import(const S& s,const string& name,const V& module,bool wildcard=true){
    s->data.try_emplace(import_origin_key(name),Binding{module,wildcard?"wildcard":"any",true,false});
    if(wildcard&&s==root)root_has_default=true;
}
void export_default(const S& s,const V& m){
    // Collect and check all names before binding any; namespace imports and
    // names previously imported into a source module never become its exports.
    const bool native_module=standard(m->s())||m->native_path();
    const auto method_prefix=pkg_key("");
    vector<pair<string,string>> names;set<string> public_names;
    for(const auto& [key,b]:m->scope()->data){
        // Public pkgExtension methods have a distinct, non-source storage key.
        // Match selective quoted imports, using direct-call adapters only for
        // method names representable as ordinary identifiers.
        bool package_method=!native_module&&key.starts_with(method_prefix)&&b.v->type_id==LVSId::Function;
        auto name=package_method?key.substr(method_prefix.size()):key;
        if(name.empty()||name=="init"||name[0]=='_'||!ident0(name.front())||!all_of(name.begin(),name.end(),identc)||reserved_default_name(name))continue;
        if(!native_module&&!package_method){
            if(m->scope()->data.count(import_origin_key(name)))continue;
            if(b.v->type_id==LVSId::Module)continue; // retained namespaces are not exports
            if(b.v->type_id==LVSId::Native&&has({"tuple","set","bytes","complex","byte","char"},name))continue;
        }
        if(b.v->type_id==LVSId::Unset)throw Error("ImportError: uninitialized public symbol '"+name+"' in module "+m->s());
        if(!public_names.insert(name).second)
            throw Error("ImportError: conflicting symbol '"+name+"' exported twice by module "+m->s());
        // Scope-chain conflicts are checked even if they refer to a parent
        // binding: wildcard imports never silently shadow existing names.
        bool same=false;
        for(auto q=s;q;q=q->parent()){
            auto existing=q->data.find(name);if(existing==q->data.end())continue;
            auto origin=q->data.find(import_origin_key(name));
            if(q==s&&origin!=q->data.end()&&origin->second.v==m&&
               (existing->second.v==b.v||(package_method&&existing->second.constant&&existing->second.v->type_id==LVSId::Native))){same=true;break;}
            string detail=origin==q->data.end()?"existing declaration":"module "+origin->second.v->s();
            throw Error("ImportError: conflicting symbol '"+name+"' exported by module "+m->s()+" and "+detail);
        }
        if(!same)names.emplace_back(name,key);
    }
    for(const auto& [name,key]:names){
        const auto& b=m->scope()->data.at(key);
        auto v=b.v;
        if(key!=name)v=native([this,v](A args){return call(v,std::move(args));});
        s->data.emplace(name,Binding{std::move(v),b.type,b.constant,false});mark_import(s,name,m);
    }
}
void activate_default_imports(const V& m){
    if(default_imports.empty())return;
    auto it=default_imports.find(weak_ptr<Value>(m));if(it==default_imports.end())return;
    auto& scopes=it->second;
    for(const auto& weak:scopes){
        auto s=weak.lock();
        if(s){
            auto pending=s->data.find(default_pending_key(m->s()));
            if(pending!=s->data.end()&&pending->second.v==m){
                export_default(s,m);s->data.erase(pending);
            }
        }
    }
    default_imports.erase(it);
}
void register_default(const V& m,const S& s){
    if(s==root)root_has_default=true;
    if(m->ready()){export_default(s,m);return;}
    auto key=default_pending_key(m->s());
    if(!s->data.try_emplace(key,Binding{m,"any",true,false}).second)return;
    erase_if(default_imports,[](const auto& entry){return entry.first.expired();});
    auto& scopes=default_imports[weak_ptr<Value>(m)];
    erase_if(scopes,[](const weak_ptr<Scope>& q){return q.expired();});
    scopes.push_back(s);
}
static constexpr const char* dot_registry="\x1f" "dot-modules";
void import_dot(const string& name,const S& s){
    auto m=code_extension::name(name)?pkg_import(s):load(name);
    if(auto it=s->data.find(name);it!=s->data.end()&&it->second.v!=m)
        throw Error("ImportError: conflicting module binding '"+name+"'");
    if(!s->data.count(name))declare(s,name,"any",m);
    V group;
    if(auto it=s->data.find(".");it!=s->data.end())group=it->second.v;
    else{
        group=val("module");group->s()=".";group->scope()=scope();
        group->scope()->data.emplace(dot_registry,Binding{arr(),"any",true,false});
        declare(s,".","any",group,true);
    }
    auto& registered=group->scope()->data.at(dot_registry).v->a();
    if(find(registered.begin(),registered.end(),m)==registered.end()){registered.push_back(m);group->ready()=false;}
}
void import_default(const string& name,const string& alias,const S& s){
    if(alias=="."+name){import_dot(name,s);return;}
    auto m=code_extension::name(name)?pkg_import(s):load(name);
    for(auto q=s;q;q=q->parent()){
        auto existing=q->data.find(alias);
        if(existing!=q->data.end()&&existing->second.v!=m)
            throw Error("ImportError: conflicting symbol '"+alias+"' for module "+name);
    }
    if(!s->data.count(alias))declare(s,alias,"any",m);
    register_default(m,s);
}
void initialize(V v){
    if(v->s()=="."){
        if(v->ready())return;
        auto registered=v->scope()->data.at(dot_registry).v;
        auto exports=scope();
        exports->data.emplace(dot_registry,Binding{registered,"any",true,false});
        for(auto& m:registered->a()){initialize(m);export_default(exports,m);}
        v->scope()=exports;v->ready()=true;return;
    }
    if(v->ready()){activate_default_imports(v);return;}
    if(pkg_is(v)){v->ready()=true;activate_default_imports(v);return;}
    auto n=v->s();
    if(!loading.insert(n).second)throw Error("circular import: "+n);
    try{
        if(standard(n))v->scope()=nativeModule(n)->scope();
        else if(v->native_path()){auto module=extension(v);v->scope()=scope();for(auto& e:module->functions)declare(v->scope(),e.first,"any",e.second);}
        else{auto s=scope();builtins(s);auto p=lpm_paths::from_utf8(v->module_path());if(p.extension()==".lmc")execute_statement(lmc::load(p),s);else{execute_statement(compile_ordinary_source(readfile(p)),s);gc_maybe();}v->scope()=s;}
        v->ready()=true;
    }catch(...){loading.erase(n);throw;}
    loading.erase(n);activate_default_imports(v);
}
void load_members(const string& module,const vector<string>& names,const vector<string>& sources,S s){
    for(const auto& name:names)if(s->data.count(name))throw Error("already declared: "+name);
    auto m=load(module);initialize(m);A values;values.reserve(names.size());
    for(size_t j=0;j<names.size();++j){
        auto name=sources.empty()?names[j]:sources[j];V v;
        if(!name.empty()&&name[0]==char(31))v=pkg_find(m->scope(),name.substr(1),true);
        else v=member(m,name);
        if(v->k()=="function")v=native([this,v](A args){return call(v,std::move(args));});
        values.push_back(v);
    }
    for(size_t j=0;j<names.size();++j){declare(s,names[j],"any",values[j]);if(s!=root&&!s->parent())mark_import(s,names[j],m,false);}
}
V select(V v,string n,const A* args=nullptr){
    if(n.empty()||n[0]=='_')throw Error("private module member");
    if(v->ready()){auto f=member(v,n);return args?call(f,*args):f;}
    string key=v->s()+"."+n;
    if(loading.count(v->s())||!loading.insert(key).second)throw Error("circular dependency: "+key);
    try{
        V value;
        if(standard(v->s())){auto tmp=nativeModule(v->s());value=tmp->scope()->get(n);}
        else if(v->native_path()){auto mod=extension(v);if(!mod->functions.count(n))throw Error("unknown native member "+n);value=mod->functions.at(n);}
        else{
            auto s=scope();builtins(s);
            auto pending=make_shared<map<string,lvm::P>>();auto init=make_shared<set<string>>();auto active=make_shared<set<string>>();auto wildcard=make_shared<vector<string>>();auto dots=make_shared<vector<string>>();
            auto path=lpm_paths::from_utf8(v->module_path());
            if(path.extension()==".lmc"){
                auto parts=lmc::statements(lmc::load(path));
                set<string> pkg_aliases;
                using O=lvm::Op;
                for(auto& code:parts){auto& i=code->ins.back();if((i.op==O::Import||i.op==O::ImportDefault)&&code_extension::name(i.t))pkg_aliases.insert(i.u.starts_with(".")?i.t:i.u);}
                for(auto& code:parts){
                    auto& i=code->ins.back();vector<string> names;
                    if(i.op==O::Define&&i.fn&&!i.fn->cls&&pkg_aliases.count(i.fn->module))names={pkg_key(i.t)};
                    else if(i.op==O::Declare||i.op==O::Define||i.op==O::Enum)names={i.t};
                    else if(i.op==O::Import||i.op==O::ImportDefault){if(i.op==O::ImportDefault&&i.u=="."+i.t){names={i.t};dots->push_back(i.t);}else{names={i.u};if(i.op==O::ImportDefault)wildcard->push_back(i.u);}}
                    else if(i.op==O::LoadMembers)names=i.names;
                    else if(code->ins.size()==1&&i.op==O::Nop)continue;
                    else if(code->ins.size()==2&&i.op==O::Pop&&code->ins.front().op==O::Call){
                        auto c=code->ins.front().site;
                        if(c&&c->kind==lvm::CallSite::Member&&c->name=="init"&&!c->direct_attr&&c->args.empty()&&c->receiver&&c->receiver->ins.size()==1&&c->receiver->ins.front().op==O::Load){init->insert(c->receiver->ins.front().t);continue;}
                        throw Error("top-level executable code requires .init()");
                    }else throw Error("top-level executable code requires .init()");
                    for(auto& name:names)if(!pending->emplace(name,code).second)throw Error("duplicate module member "+name);
                }
            }else{
            auto tree=Parser(readfile(path)).seq();
            set<string> pkg_aliases;for(auto st:tree->a())if((st->k()=="import"||st->k()=="import_default")&&code_extension::name(st->t))pkg_aliases.insert(st->u.starts_with(".")?st->t:st->u);
            for(auto st:tree->a()){
                string name;
                if(st->k()=="def"&&pkg_aliases.count(st->u))name=pkg_key(st->t);
                else if(st->k()=="decl"||st->k()=="def"||st->k()=="class"||st->k()=="enum")name=st->t;
                else if(st->k()=="import"||st->k()=="import_default"){name=st->u;if(st->k()=="import_default"){if(name=="."+st->t){name=st->t;dots->push_back(name);}else wildcard->push_back(name);}}
                else if(st->k()=="load_members"){
                    auto code=lvm::Compiler().statement(st);
                    for(auto& name:st->names){
                        if(!pending->emplace(name,code).second)throw Error("duplicate module member "+name);
                    }
                    continue;
                }
                else if(st->k()=="pass")continue;
                else if(st->k()=="expr"&&st->a()[0]->k()=="call"&&st->a()[0]->a().size()==1&&st->a()[0]->a()[0]->k()=="attr"&&st->a()[0]->a()[0]->t=="init"&&st->a()[0]->a()[0]->a()[0]->k()=="name"){init->insert(st->a()[0]->a()[0]->a()[0]->t);continue;}
                else throw Error("top-level executable code requires .init()");
                if(pending->count(name))throw Error("duplicate module member "+name);
                (*pending)[name]=lvm::Compiler().statement(st);
            }
            }
            weak_ptr<Scope> weak=s;
            s->resolver=[this,weak,pending,init,active,wildcard,dots](string name){
                auto s=weak.lock();if(!s)return;
                if(!dots->empty()&&(name=="."||has(*dots,name))){
                    if(!active->insert(".").second)throw Error("circular dependency: default module group");
                    try{
                        for(auto& alias:*dots){if(pending->count(alias)){execute(pending->at(alias),s);pending->erase(alias);}}
                        for(auto& alias:*dots)if(init->count(alias))initialize(s->get(alias));
                        if(init->count("."))initialize(s->get("."));
                        dots->clear();
                    }catch(...){active->erase(".");throw;}active->erase(".");return;
                }
                if(!pending->count(name)){
                    for(const auto& alias:*wildcard){
                        if(!pending->count(alias)||!init->count(alias)||active->count(alias))continue;
                        // Resolve the namespace, which also runs its explicit init.
                        (void)s->get(alias);
                        if(s->data.count(name))return;
                    }
                    return;
                }
                auto code=pending->at(name);
                auto& instruction=code->ins.front();
                auto names=instruction.op==lvm::Op::LoadMembers?instruction.names:vector<string>{name};
                auto key=names.front();
                if(!active->insert(key).second)throw Error("circular dependency: "+name);
                try{
                    execute(code,s);
                    for(auto& item:names){if(init->count(item))initialize(s->get(item));}
                    if(instruction.op==lvm::Op::ImportDefault){
                        // Pending declarations are not yet in the lexical map,
                        // but a selective load must not silently shadow them.
                        for(auto& [declared,unused]:*pending)
                            if(!has(names,declared)&&wildcard_imported(s,declared))
                                throw Error("ImportError: conflicting symbol '"+declared+"' with existing declaration");
                    }
                    for(auto& item:names)pending->erase(item);
                }catch(...){active->erase(key);throw;}active->erase(key);
            };
            if(!pending->count(n))throw Error("unknown module member "+n);
            value=s->get(n);
        }
        if(pkg_is(value))value=pkg_export(value);
        auto result=args?call(value,*args):value;loading.erase(key);return result;
    }catch(...){loading.erase(key);throw;}
}
V quoted_member(V obj,const string& name){
 if(obj->k()=="module"){
  if(name.empty()||name[0]=='_')throw Error("private module member");
  if(!obj->ready())throw Error("module "+obj->s()+" not initialized");
  if(auto it=obj->scope()->data.find(name);it!=obj->scope()->data.end()&&!wildcard_imported(obj->scope(),name)){auto v=it->second.v;if(v->type_id==LVSId::Unset)throw Error("uninitialized variable "+name);return v;}
  if(name=="init")return member(obj,name);
  throw Error("unknown module member "+name);
 }
 if(obj->k()=="instance"||obj->k()=="enum"){
  if(auto it=obj->scope()->data.find(name);it!=obj->scope()->data.end()){auto v=it->second.v;if(v->type_id==LVSId::Unset)throw Error("uninitialized variable "+name);return v;}
  throw Error("unknown attribute "+name);
 }
 return member(obj,name);
}
A arguments(const vector<lvm::Argument>& args,S s){
    A out;out.reserve(args.size());for(auto& a:args){if(a.named)throw Error("named arguments require a supporting module");out.push_back(execute(a.code,s));}return out;
}
// Preserve lexical aliases and lazy scope resolution. Only a genuinely absent
// binding falls back to the module registry, without declaring a local alias.
V resolve_select_module(const string& name,S s){
    for(auto current=s;current;current=current->parent_){
        auto it=current->data.find(name);
        if(it==current->data.end()&&current->resolver){
            current->resolver(name);it=current->data.find(name);
        }
        if(it!=current->data.end()){
            auto v=it->second.v;
            if(v->type_id==LVSId::Unset)throw Error("uninitialized variable "+name);
            if(v->k()!="module")throw Error("expected module");
            return v;
        }
    }
    return code_extension::name(name)?pkg_import(s):load(name);
}
V console_scan(const lvm::CallSite& c,const S& s){
    lumino_debug::reject_input();if(multitasks_impl::worker)throw Error("multitasks: console input not available in workers");
    for(auto& a:c.args){if(a.variable.empty()||a.named)throw Error("Console.scan requires variable");string raw,t=s->owner(a.variable)->data.at(a.variable).type;if(!getline(cin,raw))throw Error("end of input");V v=text(raw);if(t=="int"||t=="byte")v=integer(parseint(raw));else if(t=="float")v=num(parse_float(raw));else if(t=="bool"){if(raw!="TRUE"&&raw!="FALSE")throw Error("expected TRUE or FALSE");v=make_lumino_bool(raw=="TRUE");}put(s,a.variable,v);}
    return val();
}
V invoke_site(const lvm::CallSite& c,S s){
    using K=lvm::CallSite;
    if(c.kind==K::SelectValue||c.kind==K::SelectCall){
        auto v=resolve_select_module(c.receiver_name,s);
        if(c.kind==K::SelectValue)return select(v,c.name);
        auto args=arguments(c.args,s);auto n=c.name;if(n=="function"){n=stringval(args.at(0));args=tupleargs(args.at(1));}return select(v,n,&args);
    }
    if(c.kind==K::Named){auto a=arguments(c.args,s);if(a.size()!=2)throw Error("function requires name and argument tuple");return call(s->get(stringval(a[0])),tupleargs(a[1]));}
    if(c.kind==K::Direct){auto f=execute(c.receiver,s);
        if(c.receiver&&c.receiver->ins.size()==1&&c.receiver->ins[0].op==lvm::Op::Load&&c.receiver->ins[0].t=="scan"){
            auto found=modules.find("Console");
            if(found!=modules.end()&&found->second->ready()&&member(found->second,"scan")==f)
                return console_scan(c,s);
        }
        if(f->k()=="function"&&!f->bytecode()->module.empty()){if(lumino_legacy_syntax())throw Error("call named functions with function(\"name\", (arguments))");throw Error("use pkgExtension.method(name, tuple) for package methods");}return call(f,arguments(c.args,s));}
    auto obj=execute(c.receiver,s);const auto& n=c.name;
    if(c.direct_attr){auto f=quoted_member(obj,n);return call(f,arguments(c.args,s));}
    if(obj->type_id==LVSId::Instance&&c.args.size()<=1){V result;if(try_generic_class_method(obj,c,s,result))return result;}
    if(lumino_data::scalar_method(n)&&obj->k()=="string"){if(!c.args.empty())throw Error("conversion takes no arguments");return smanip_impl::apply(obj,n,{});}
    if(!c.receiver_name.empty()&&obj->k()=="module"&&obj->s()=="lumWebsite"){
        A args;for(size_t j=0;j<c.args.size();++j){
            const auto& q=c.args[j];V v;bool cb=n=="button"&&((q.named&&q.name=="onclick")||(j==0&&!q.named));
            if(cb&&q.callback_name){
                V f;
                if(q.callback_receiver){auto ext=execute(q.callback_receiver,s);if(!pkg_is(ext)||!ext->ready())throw Error("onclick requires a pkgExtension method");f=pkg_find(ext->scope()->parent(),stringval(execute(q.callback_name,s)),pkg_public(ext));}
                else f=s->get(stringval(execute(q.callback_name,s)));
                if(f->type_id!=LVSId::Function)throw Error("onclick requires a Lumino function");
                v=val("web_callback");v->parent()=f;v->a()=tupleargs(execute(q.callback_args,s));
            }else if(cb){
                if(!q.void_literal&&!q.callback_reference)throw Error("onclick requires a function reference, deferred pkgExtension.method(name, tuple) or VOID");
                v=execute(q.code,s);
                if(v->type_id==LVSId::Function){auto f=v;v=val("web_callback");v->parent()=f;}
                else if(v->type_id!=LVSId::Void)throw Error("onclick requires a Lumino function or VOID");
            }else v=execute(q.code,s);
            if(q.named){if(!q.types.empty()){auto t=dtype(q.types);if(t=="function"){if(v->k()!="web_callback"&&v->k()!="function"&&v->k()!="void")throw Error("expected function");}else v=check(v,t);}auto w=val("named");w->s()=q.name;w->a()={v};v=w;}
            args.push_back(v);
        }return call(member(obj,n),std::move(args));
    }
    if(obj->k()=="module"&&obj->s()=="."&&n=="scan"&&obj->ready()){
        auto it=obj->scope()->data.find(import_origin_key(n));
        if(it!=obj->scope()->data.end()&&it->second.v->s()=="Console")return console_scan(c,s);
    }
    if((obj->k()=="module"&&obj->s()=="Console"&&n=="scan")||(lumino_legacy_syntax()&&(n=="cscan"||n=="cscann"))){
        lumino_debug::reject_input();if(multitasks_impl::worker)throw Error("multitasks: console input not available in workers");
        if(obj->k()!="module"||!obj->ready()||(obj->s()!="Console"&&obj->s()!="lumlan"))throw Error("Console not initialized");
        return console_scan(c,s);
    }
    if(n=="del"&&!c.receiver_name.empty()&&c.args.empty()&&obj->k()!="lst"&&obj->k()!="dct"){
        auto owner=s->owner(c.receiver_name);auto& b=owner->data.at(c.receiver_name);if(b.constant)throw Error("Cannot delete constant "+c.receiver_name);owner->data.erase(c.receiver_name);owner->data.erase(import_origin_key(c.receiver_name));return val();
    }
    if(!clvs_external_native&&n=="len"&&c.args.empty()&&!c.direct_attr){
        if(obj->type_id==LVSId::String){DepthGuard guard(call_depth,512,"Recursion limit exceeded");return integer(clvs_string_length(obj));}
        if(obj->type_id==LVSId::List||obj->type_id==LVSId::Tuple||obj->type_id==LVSId::Set||obj->type_id==LVSId::Dict||obj->type_id==LVSId::Bytes){
            task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");return integer(clvs_collection_size(obj));
        }
    }
    if(!clvs_external_native&&n=="sort"&&c.args.empty()&&!c.direct_attr&&obj->type_id==LVSId::List){
        task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
        clvs_sequence_sort(obj);return val();
    }
    if(!clvs_external_native&&!c.direct_attr&&obj->type_id==LVSId::List&&n=="pop"&&c.args.empty()){
        task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
        return clvs_list_pop(obj);
    }
    if(obj->type_id==LVSId::List&&n=="append"&&c.args.size()==1&&!c.args[0].named){clvs_list_append(obj,execute(c.args[0].code,s));return val();}
    if(obj->k()=="smanip_view"){
        if(!smanip_impl::supported(n))throw Error("smanip: unknown method "+n);
        return smanip_impl::apply(obj->parent(),n,arguments(c.args,s));
    }
    if(obj->k()=="string"&&smanip_impl::legacy(n))return smanip_impl::apply(obj,n,arguments(c.args,s));
    auto f=member(obj,n);return call(f,arguments(c.args,s));
}
void set_index(V o,V k,V v){if(auto p=systcm_types::pointer(o)){p->write(k,v);return;}if(o->k()=="lst"){auto checked=list_element(o,v);if(clvs_hash_enabled()&&checked.use_count()==1)if(auto p=clvs_scalar_list(o);p&&p->accepts(checked)){p->set(idx(k,p->size()),checked);return;}if(clvs_hash_enabled()&&checked->type_id==LVSId::SmallInt)if(auto p=clvs_native_list(o)){p->native_values.set(idx(k,p->native_values.size()),checked->small_value());return;}o->a()[idx(k,o->a().size())]=checked;}else if(o->k()=="dct")dictput(o,k,v);else throw Error("immutable object");}
void set_attr(V o,const string& name,V v){
    if(o->k()=="web_element"){if(name=="type"||name=="children"||!o->scope()->data.count(name))throw Error("unknown or read-only element property");put(o->scope(),name,v);return;}
    if(o->k()!="instance"||!o->scope()->data.count(name))throw Error("unknown attribute");put(o->scope(),name,v);
}
// The generic engine performs checked, dynamic scalar operations without
// the string-dispatch and heap traffic of the universal value operator.
// Unsupported types or overflowing int64 arithmetic use the original op().
static bool scalar_int(lvm::ScalarOp op,int64_t x,int64_t y,int64_t& r){
    using B=lvm::ScalarOp;
    switch(op){
#if defined(__GNUC__) || defined(__clang__)
    case B::Add:return !__builtin_add_overflow(x,y,&r);
    case B::Sub:return !__builtin_sub_overflow(x,y,&r);
    case B::Mul:return !__builtin_mul_overflow(x,y,&r);
#endif
    case B::Mod:case B::FloorDiv:{
        if(!y||(x==INT64_MIN&&y==-1))return false;
        int64_t q=x/y,m=x%y;if(m!=0&&((m<0)!=(y<0))){--q;m+=y;}
        r=op==B::Mod?m:q;return true;
    }
    case B::BitAnd:r=x&y;return true;case B::BitOr:r=x|y;return true;case B::BitXor:r=x^y;return true;
    case B::LShift:{
        if(y<0||y>=63)return false; // exact wide-integer path handles promotion/invalid counts
        const auto factor=int64_t(1)<<static_cast<unsigned>(y);
#if defined(__GNUC__) || defined(__clang__)
        return !__builtin_mul_overflow(x,factor,&r);
#else
        return false;
#endif
    }
    case B::RShift:{
        if(y<0||uint64_t(y)>numeric_limits<unsigned>::max())return false;
        r=y>=63?(x<0?-1:0):(x>>static_cast<unsigned>(y));return true;
    }
    default:return false;
    }
}
static bool scalar_compare(lvm::ScalarOp op,const V& a,const V& b,bool& result){
    using B=lvm::ScalarOp;
    if(op<B::Eq||op>B::Ge)return false;
    int c=0;
    auto x=a->type_id,y=b->type_id;
    if(x==LVSId::SmallInt&&y==LVSId::SmallInt){
        auto i=a->small_value(),j=b->small_value();c=(i>j)-(i<j);
    }else if(x==LVSId::Float&&y==LVSId::Float){
        auto i=a->d(),j=b->d();if(!std::isfinite(i)||!std::isfinite(j))throw Error("NCV comparing");c=(i>j)-(i<j);
    }else if(x==LVSId::SmallInt&&y==LVSId::Float)c=compare_int_float(a->small_value(),b->d());
    else if(x==LVSId::Float&&y==LVSId::SmallInt)c=-compare_int_float(b->small_value(),a->d());
    else if(x==LVSId::String&&y==LVSId::String)c=a->sread().compare(b->sread());
    else if(x==LVSId::Bool&&y==LVSId::Bool&&(op==B::Eq||op==B::Ne))c=int(a->b())-int(b->b());
    else return false;
    switch(op){
    case B::Eq:result=c==0;break;case B::Ne:result=c!=0;break;case B::Lt:result=c<0;break;
    case B::Le:result=c<=0;break;case B::Gt:result=c>0;break;case B::Ge:result=c>=0;break;
    default:return false;
    }return true;
}
static bool scalar_float(lvm::ScalarOp op,const V& a,const V& b,double& r){
    using B=lvm::ScalarOp;
    auto x=a->type_id,y=b->type_id;
    if((x!=LVSId::SmallInt&&x!=LVSId::Float)||(y!=LVSId::SmallInt&&y!=LVSId::Float)||
        (x!=LVSId::Float&&y!=LVSId::Float))return false;
    if(op!=B::Add&&op!=B::Sub&&op!=B::Mul&&op!=B::Div)return false;
    double i=x==LVSId::Float?a->d():static_cast<double>(a->small_value());
    double j=y==LVSId::Float?b->d():static_cast<double>(b->small_value());
    switch(op){
    case B::Add:r=i+j;return true;case B::Sub:r=i-j;return true;case B::Mul:r=i*j;return true;
    case B::Div:r=exact_division(a,b);return true;
    default:return false;
    }
}
V generic_binary(const lvm::Instruction& i,V a,V b){
    bool comparison;if(scalar_compare(i.scalar,a,b,comparison))return make_lumino_bool(comparison);
    int64_t r;if(a->type_id==LVSId::SmallInt&&b->type_id==LVSId::SmallInt&&scalar_int(i.scalar,a->small_value(),b->small_value(),r))return integer_small(r);
    double f;if(scalar_float(i.scalar,a,b,f))return num(f);
    return op(i.t,std::move(a),std::move(b));
}
#include "lvm_local_runtime.inc"
void generic_compound(const lvm::Instruction& i,Binding& dst,const V& rhs){
    if(dst.v->type_id==LVSId::Unset)throw Error("uninitialized variable "+i.t);
    // Reuse a scalar's allocation only if it cannot be observed by any
    // other owner (aliases, constants, collections, closures or plugins).
    // If the operand overflows, the old arbitrary-precision path is used.
    int64_t r;
    if((dst.type=="int"||dst.type=="any")&&dst.v->type_id==LVSId::SmallInt&&rhs->type_id==LVSId::SmallInt&&
        scalar_int(i.scalar,dst.v->small_value(),rhs->small_value(),r)){
        if(dst.constant)throw Error("Cannot modify constant "+i.t);
        if(!clvs_external_native&&dst.v.use_count()==1)static_cast<LVSSmallInt&>(*dst.v).value_=r;
        else dst.v=integer_small(r);
        return;
    }
    double f;
    if((dst.type=="float"||dst.type=="any")&&scalar_float(i.scalar,dst.v,rhs,f)){
        if(dst.constant)throw Error("Cannot modify constant "+i.t);
        if(!clvs_external_native&&dst.v->type_id==LVSId::Float&&dst.v.use_count()==1)dst.v->d()=f;
        else dst.v=num(f);
        return;
    }
    // Strings have value semantics. Reuse an unaliased buffer only if
    // neither native extensions nor another owner can observe the mutation.
    if(i.scalar==lvm::ScalarOp::Add&&(dst.type=="string"||dst.type=="str"||dst.type=="any")&&
        dst.v->type_id==LVSId::String&&rhs->type_id==LVSId::String){
        if(dst.constant)throw Error("Cannot modify constant "+i.t);
        if(!clvs_external_native&&dst.v.use_count()==1)clvs_append_string(dst.v,rhs->sread());
        else {string result=dst.v->sread();result.append(rhs->sread());dst.v=text(std::move(result));}
        return;
    }
    auto result=op(i.u,dst.v,rhs);
    if(dst.constant)throw Error("Cannot modify constant "+i.t);
    dst.v=check(result,dst.type);
}
static bool scalar_operand(const lvm::Instruction& i){using O=lvm::Op;return i.op==O::Const||i.op==O::Load||i.op==O::LoadLocal;}
Binding& resolve_binding(const lvm::P& p,const lvm::Instruction& i,const S& s){
    auto* cache=active_bindings;
    if(cache&&cache->scope==s.get()&&cache->symbols==p->symbols.get()&&i.slot<cache->slots.size()){
        auto& b=cache->slots[i.slot];
        if(b){++lvm_slot_hits;return *b;}
        // Resolve only when the instruction actually executes. In particular
        // short-circuit branches must not resolve unreachable names.
        b=&s->binding(i.t);++lvm_slot_misses;return *b;
    }
    return s->binding(i.t);
}
V read_binding(const lvm::P& p,const lvm::Instruction& i,const S& s){
    auto v=resolve_binding(p,i,s).v;
    if(v->type_id==LVSId::Unset)throw Error("uninitialized variable "+i.t);
    return v;
}
V read_operand(const lvm::P& p,const lvm::Instruction& i,const S& s,const A* locals=nullptr){
    ++lvm_instructions;if(i.line)line=i.line;
    if(i.op==lvm::Op::Const)return i.constant;
    if(i.op==lvm::Op::LoadLocal){if(!locals)throw Error("missing local frame");return locals->at(i.count);}
    return read_binding(p,i,s);
}
bool condition(const lvm::P& p,const S& s){
    using O=lvm::Op;
    if(!lumino_debug::active()&&p&&p->ins.size()==3&&scalar_operand(p->ins[0])&&scalar_operand(p->ins[1])&&p->ins[2].op==O::Binary){
        const auto& c=p->ins[2];gc_maybe();
        auto a=read_operand(p,p->ins[0],s),b=read_operand(p,p->ins[1],s);
        ++lvm_instructions;if(c.line)line=c.line;bool result;
        if(scalar_compare(c.scalar,a,b,result))return result;
        return lvs_truth(generic_binary(c,std::move(a),std::move(b)));
    }
    return lvs_truth(execute(p,s));
}
void execute_statement(const lvm::P& p,const S& s){
    try{
    using O=lvm::Op;
    // The hottest generic loop bodies are a single compound assignment.
    // Avoid constructing an operand stack and entering the full interpreter
    // for a statement whose original two-op fast path already needs neither.
    if(!lumino_debug::active()&&p&&p->ins.size()==2){
        const auto& a=p->ins[0];const auto& b=p->ins[1];
        if((a.op==O::Const||a.op==O::Load)&&b.op==O::CompoundName){
            gc_maybe();++lvm_instructions;if(a.line)line=a.line;
            auto rhs=a.op==O::Const?a.constant:read_binding(p,a,s);
            ++lvm_instructions;if(b.line)line=b.line;
            generic_compound(b,resolve_binding(p,b,s),rhs);return;
        }
    }
    execute(p,s,{},false,nullptr,nullptr,true);
    }catch(const LocatedError&){throw;}catch(const Error& e){throw LocatedError(e.what(),p&&!p->ins.empty()&&p->ins.front().line?p->ins.front().line:line);}
}
void blockrun(const lvm::P& p,S parent){
    if(lvm::foreach_scope_reusable(p)){execute_statement(p,parent);return;}
    auto s=scope(parent);try{execute_statement(p,s);}catch(...){s->cleanup();throw;}s->cleanup();
}
string loop(const lvm::P& p,S s,const string& k,bool reuse=false){
    task_control::tick();
    try{execute_statement(p,s);}catch(Jump& j){if(!reuse)s->cleanup();if((j.target.empty()||j.target==k)&&(j.k=="break"||j.k=="continue"))return j.k;throw;}catch(...){if(!reuse)s->cleanup();throw;}if(!reuse)s->cleanup();return "";
}
// Stream a string snapshot instead of allocating every character eagerly.
// This is the generic iterator, not a typed-loop shortcut. The body is still
// dispatched normally with identical break/continue/return and lexical checks.
[[gnu::noinline,gnu::cold]] void foreach_string_snapshot(const lvm::Instruction& i,const S& s,V source,const string& type){
    multitasks_impl::memory_preflight(source->sread().size());string snapshot=source->sread();source.reset();
    if(snapshot.empty())return;
    auto group_end=[&](size_t at){size_t end=at+1;while(end<snapshot.size()&&(static_cast<unsigned char>(snapshot[end])&0xc0)==0x80)++end;return end;};
    size_t pos=0,end=group_end(0);auto q=scope(s);declare(q,i.t,type,text(snapshot.substr(0,end)));
    auto& binding=q->data.at(i.t);SlotCacheGuard guard(active_bindings,q,i.blocks[1],true);
    for(;;){
        if(loop(i.blocks[1],q,"for",true)=="break")break;
        pos=end;if(pos==snapshot.size())break;end=group_end(pos);const auto bytes=end-pos;
        // SSO-sized character boxes may be reused only when no owner observed
        // the prior value. The legacy mutable accessor invalidates string indexes.
        if(binding.v&&binding.v->type_id==LVSId::String&&binding.v.use_count()==1&&!clvs_external_native){
            multitasks_impl::memory_preflight(bytes);binding.v->s().assign(snapshot.data()+pos,bytes);
        }else binding.v=check(text(snapshot.substr(pos,bytes)),type);
        lumino_debug::statement(i.line,q);
    }
    q->cleanup();
}
// A dynamic temporary retains the original boxed value when loaded, so
// aliases and object identity survive. Only newly computed numeric results
// stay unboxed. Big integers, collections and exact division still use op().
struct RegisterValue {
    V boxed;
    LVSId tag=LVSId::Void;
    union {int64_t n;double d;bool b;};
    RegisterValue():n(0){}
    explicit RegisterValue(V v):boxed(std::move(v)),tag(boxed->type_id),n(0){}
    static RegisterValue integer(int64_t v){RegisterValue r;r.tag=LVSId::SmallInt;r.n=v;return r;}
    static RegisterValue floating(double v){RegisterValue r;r.tag=LVSId::Float;r.d=v;return r;}
    static RegisterValue boolean(bool v){RegisterValue r;r.tag=LVSId::Bool;r.b=v;return r;}
    int64_t small()const{return boxed?boxed->small_value():n;}
    double real()const{return tag==LVSId::Float?(boxed?boxed->d():d):static_cast<double>(small());}
    bool test()const{
        if(boxed)return lvs_truth(boxed);
        if(tag==LVSId::SmallInt)return n!=0;
        if(tag==LVSId::Float)return d!=0.0;
        if(tag==LVSId::Bool)return b;
        return false;
    }
    void append_text(string& out)const{
        if(boxed){
            if(tag==LVSId::String)out+=boxed->sread();
            else if(tag==LVSId::SmallInt)append_small_int(out,boxed->small_value());
            else out+=show(boxed);
        }else if(tag==LVSId::SmallInt)append_small_int(out,n);
        else if(tag==LVSId::Float)out+=float_text(d);
        else if(tag==LVSId::Bool)out+=b?"TRUE":"FALSE";
        else out+="VOID";
    }
    V value() &&{
        if(boxed)return std::move(boxed);
        if(tag==LVSId::SmallInt)return integer_small(n);
        if(tag==LVSId::Float)return num(d);
        if(tag==LVSId::Bool)return make_lumino_bool(b);
        return val();
    }
};
// GenVM keeps new scalar temporaries inline. Rebox only at an observable boundary.
// A variable's existing unique scalar box can be updated in place without exposing
// the mutation to aliases, closures, collections or native plugins.
[[gnu::noinline]] void store_register(const lvm::Instruction& i,Binding& dst,RegisterValue value){
    if(dst.constant)throw Error("Cannot modify constant "+i.t);
    if(!value.boxed&&!clvs_external_native&&dst.v&&dst.v.use_count()==1&&dst.v->type_id==value.tag){
        if(value.tag==LVSId::SmallInt&&(dst.type=="int"||dst.type=="any")){
            static_cast<LVSSmallInt&>(*dst.v).value_=value.n;return;
        }
        if(value.tag==LVSId::Float&&(dst.type=="float"||dst.type=="any")){
            dst.v->d()=value.d;return;
        }
        if(value.tag==LVSId::Bool&&(dst.type=="bool"||dst.type=="any")){
            dst.v->b()=value.b;return;
        }
    }
    dst.v=check(std::move(value).value(),dst.type);
}
[[gnu::noinline]] void compound_register(const lvm::Instruction& i,Binding& dst,RegisterValue rhs){
    if(!rhs.boxed&&!clvs_external_native&&dst.v&&dst.v->type_id!=LVSId::Unset){
        int64_t result;
        if(rhs.tag==LVSId::SmallInt&&dst.v->type_id==LVSId::SmallInt&&(dst.type=="int"||dst.type=="any")&&scalar_int(i.scalar,dst.v->small_value(),rhs.n,result)){
            store_register(i,dst,RegisterValue::integer(result));return;
        }
        using B=lvm::ScalarOp;
        bool a=dst.v->type_id==LVSId::SmallInt||dst.v->type_id==LVSId::Float,b=rhs.tag==LVSId::SmallInt||rhs.tag==LVSId::Float;
        if(a&&b&&(dst.v->type_id==LVSId::Float||rhs.tag==LVSId::Float)&&(dst.type=="float"||dst.type=="any")&&(i.scalar==B::Add||i.scalar==B::Sub||i.scalar==B::Mul)){
            double x=dst.v->type_id==LVSId::Float?dst.v->d():static_cast<double>(dst.v->small_value()),y=rhs.real();
            store_register(i,dst,RegisterValue::floating(i.scalar==B::Add?x+y:i.scalar==B::Sub?x-y:x*y));return;
        }
    }
    generic_compound(i,dst,std::move(rhs).value());
}
// Guarded generic superinstruction. The actual iteration is preserved; only
// repeated lexical lookup, boxing and opcode dispatch are removed. A failed
// guard or overflow resumes the boxed interpreter at an iteration boundary.
struct GenericAccumulateOutcome {int64_t index,sum;uint64_t completed;bool done;};
template<lvm::ScalarOp Compare,bool IndexValue>
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O3")))
#endif
[[gnu::noinline]] static GenericAccumulateOutcome generic_accumulate_hot(int64_t x,int64_t sum,int64_t bound,int64_t step,int64_t rhs){
    using B=lvm::ScalarOp;uint64_t completed=0;
    while(Compare==B::Lt?x<bound:Compare==B::Le?x<=bound:Compare==B::Gt?x>bound:x>=bound){
        int64_t next,next_sum;
#if defined(__GNUC__) || defined(__clang__)
        if(__builtin_add_overflow(x,step,&next)||__builtin_add_overflow(sum,IndexValue?x:rhs,&next_sum))
            return {x,sum,completed,false};
#else
        if(!scalar_int(B::Add,x,step,next)||!scalar_int(B::Add,sum,IndexValue?x:rhs,next_sum))
            return {x,sum,completed,false};
#endif
        x=next;sum=next_sum;++completed;
    }
    return {x,sum,completed,true};
}
[[gnu::noinline,gnu::cold]] bool generic_counted_loop(const lvm::Instruction& inst,const S& s,bool is_for){
    using O=lvm::Op;using B=lvm::ScalarOp;
    if(task_control::current||clvs_external_native||lumino_debug::active())return false;
    const auto& cp=inst.blocks[is_for?1:0];
    const auto& bp=inst.blocks[is_for?3:1];
    const auto& up=is_for?inst.blocks[2]:bp;
    if(!cp||!bp||!up||cp->ins.size()!=3||bp->ins.size()!=2||up->ins.size()!=2)return false;
    const auto& c=cp->ins;const auto& b=bp->ins;const auto& u=up->ins;
    if(c[0].op!=O::Load||c[2].op!=O::Binary||c[2].scalar<B::Eq||c[2].scalar>B::Ge||
       u[1].op!=O::CompoundName||b[1].op!=O::CompoundName||
       (u[1].scalar!=B::Add&&u[1].scalar!=B::Sub)||
       (b[1].scalar!=B::Add&&b[1].scalar!=B::Sub&&b[1].scalar!=B::Mul))return false;
    auto lookup=[&](const string& name)->Binding*{
        for(auto q=s;q;q=q->parent()){
            if(q->resolver)return nullptr;
            auto it=q->data.find(name);if(it!=q->data.end())return &it->second;
        }return nullptr;
    };
    auto small=[](Binding* p){return p&&p->v&&p->v->type_id==LVSId::SmallInt;};
    auto writable=[&](Binding* p){return small(p)&&!p->constant&&(p->type=="int"||p->type=="any");};
    auto* index=lookup(u[1].t);auto* acc=lookup(b[1].t);
    if(!writable(index)||!writable(acc)||lookup(c[0].t)!=index||(is_for?(acc==index):(acc!=index)))return false;
    auto operand=[&](const lvm::Instruction& i,int64_t& value,Binding*& binding)->bool{
        binding=nullptr;
        if(i.op==O::Const){if(!i.constant||i.constant->type_id!=LVSId::SmallInt)return false;value=i.constant->small_value();return true;}
        if(i.op!=O::Load)return false;
        binding=lookup(i.t);if(!small(binding))return false;value=binding->v->small_value();return true;
    };
    int64_t bound,step,rhs;Binding *bound_b,*step_b,*rhs_b;
    if(!operand(c[1],bound,bound_b)||!operand(u[0],step,step_b)||!operand(b[0],rhs,rhs_b)||
       (bound_b&&(bound_b==index||bound_b==acc))||(step_b&&(step_b==index||step_b==acc))||
       (rhs_b&&rhs_b==acc))return false;
    int64_t x=index->v->small_value(),a=acc->v->small_value();bool changed=false;
    gc_maybe();
    auto flush=[&]{
        if(!changed)return;
        if(is_for)store_register(b[1],*acc,RegisterValue::integer(a));
        store_register(u[1],*index,RegisterValue::integer(x));
    };
    if(is_for&&b[1].scalar==B::Add&&(u[1].scalar==B::Add||step!=INT64_MIN)&&
       (c[2].scalar==B::Lt||c[2].scalar==B::Le||c[2].scalar==B::Gt||c[2].scalar==B::Ge)){
        const auto delta=u[1].scalar==B::Add?step:-step;
        GenericAccumulateOutcome out;
        auto run=[&]<B C>(){return rhs_b==index?generic_accumulate_hot<C,true>(x,a,bound,delta,rhs):generic_accumulate_hot<C,false>(x,a,bound,delta,rhs);};
        switch(c[2].scalar){case B::Lt:out=run.template operator()<B::Lt>();break;case B::Le:out=run.template operator()<B::Le>();break;case B::Gt:out=run.template operator()<B::Gt>();break;default:out=run.template operator()<B::Ge>();break;}
        x=out.index;a=out.sum;changed=out.completed!=0;lvm_instructions+=out.completed*7;
        if(!out.done){flush();return false;}
        lvm_instructions+=3;if(c[2].line)line=c[2].line;flush();return true;
    }
    auto test=[&]{
        switch(c[2].scalar){
        case B::Eq:return x==bound;case B::Ne:return x!=bound;case B::Lt:return x<bound;
        case B::Le:return x<=bound;case B::Gt:return x>bound;case B::Ge:return x>=bound;
        default:return false;
        }
    };
    while(test()){
        int64_t next,acc_next=a;
        if(!scalar_int(u[1].scalar,x,step,next)||(is_for&&!scalar_int(b[1].scalar,a,rhs_b==index?x:rhs,acc_next))){
            flush();return false;
        }
        changed=true;x=next;a=acc_next;
        lvm_instructions+=is_for?7:5;
    }
    lvm_instructions+=3;if(c[2].line)line=c[2].line;
    flush();return true;
}
// Adaptive Generic foreach kernels: test the actual runtime collection
// representation and lexical bindings, not declared static types or typed VM
// recipes. The guards are conservative; all other cases use normal bytecode.
[[gnu::noinline,gnu::cold]] bool generic_each_adaptive(const lvm::Instruction& inst,const S& s,const V& source,const string& type){
    using O=lvm::Op;using B=lvm::ScalarOp;
    if(task_control::current||clvs_external_native||lumino_debug::active())return false;
    const auto& body=inst.blocks[1]->ins;
    auto lookup=[&](const string& name)->Binding*{
        if(name==inst.t)return nullptr; // loop declaration shadows lexical bindings
        for(auto q=s;q;q=q->parent()){
            if(q->resolver)return nullptr;
            auto it=q->data.find(name);if(it!=q->data.end())return &it->second;
        }return nullptr;
    };
    // A single builtin append on packed integer sequences: maintain the
    // iteration snapshot, including source/destination aliases and COW.
    if(clvs_hash_enabled()&&(type=="int"||type=="any")&&body.size()==2&&
       body[0].op==O::Call&&body[1].op==O::Pop&&body[0].site){
        const auto& site=*body[0].site;
        if(site.kind==lvm::CallSite::Member&&!site.direct_attr&&site.name=="append"&&site.receiver&&
           site.receiver->ins.size()==1&&site.receiver->ins[0].op==O::Load&&site.args.size()==1&&
           !site.args[0].named&&site.args[0].code&&site.args[0].code->ins.size()==1&&
           site.args[0].code->ins[0].op==O::Load&&site.args[0].code->ins[0].t==inst.t){
            auto* dst=lookup(site.receiver->ins[0].t);
            if(dst&&dst->v&&dst->v->type_id==LVSId::List){
                const auto& v=dst->v;auto typed=dynamic_cast<const LVSTypedList*>(v.get());
                if(auto packed=clvs_native_list(v);packed&&(!typed||typed->element_type=="int"||typed->element_type=="any")){
                    const CLVSIntBuffer* buf=nullptr;
                    if(source->type_id==LVSId::List){if(auto p=clvs_native_list(source))buf=&p->native_values;}
                    if(source->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(source))buf=&p->native_values;}
                    if(buf){
                        CLVSIntBuffer snapshot=*buf;
                        for(size_t j=0;j<snapshot.size();++j){packed->native_values.push_back(snapshot.get(j));lvm_instructions+=4;}
                        return true;
                    }
                    if(source->type_id==LVSId::Set)if(auto p=clvs_packed_set(source)){
                        auto keys=p->copy_keys();for(auto key:keys){packed->native_values.push_back(key);lvm_instructions+=4;}return true;
                    }
                }
            }
        }
    }
    // A chain of literal-character tests with a scalar update in each branch.
    // Recognize the actual short-circuit bytecode, not source names or data.
    // All updates are shadowed until every UTF-8 group and overflow is checked.
    if(source->type_id==LVSId::String&&(type=="char"||type=="string"||type=="str"||type=="any")&&
       body.size()==1&&body[0].op==O::IfBlock&&body[0].blocks.size()>=4){
        struct Case {vector<string_view> keys;int64_t delta;};
        vector<Case> cases;Binding* dst=nullptr;const lvm::Instruction* update=nullptr;bool valid=true;
        int64_t otherwise=0;
        const auto& blocks=body[0].blocks;
        for(size_t j=0;j+1<blocks.size()&&valid;j+=2){
            if(!blocks[j+1]){valid=false;break;}
            const auto& act=blocks[j+1]->ins;
            if(act.size()!=2||act[0].op!=O::Const||!act[0].constant||act[0].constant->type_id!=LVSId::SmallInt||
               act[1].op!=O::CompoundName||(act[1].scalar!=B::Add&&act[1].scalar!=B::Sub)){valid=false;break;}
            auto* bind=lookup(act[1].t);
            if(!bind||bind->constant||!bind->v||bind->v->type_id!=LVSId::SmallInt||(bind->type!="int"&&bind->type!="any")||(dst&&dst!=bind)){valid=false;break;}
            dst=bind;update=&act[1];auto step=act[0].constant->small_value();
            if(act[1].scalar==B::Sub){if(step==INT64_MIN){valid=false;break;}step=-step;}
            if(!blocks[j]){if(j+2!=blocks.size()){valid=false;break;}otherwise=step;break;}
            const auto& cond=blocks[j]->ins;Case entry{{},step};size_t p=0;bool pending=false;
            while(p<cond.size()){
                if(p+2>=cond.size()||cond[p].op!=O::Load||cond[p].t!=inst.t||cond[p+1].op!=O::Const||
                   !cond[p+1].constant||cond[p+1].constant->type_id!=LVSId::String||cond[p+2].op!=O::Binary||cond[p+2].scalar!=B::Eq){valid=false;break;}
                entry.keys.emplace_back(cond[p+1].constant->sread());p+=3;
                if(pending&&p!=cond.size()&&cond[p].op!=O::Truth){valid=false;break;}
                bool truth_seen=false;while(p<cond.size()&&cond[p].op==O::Truth){truth_seen=true;++p;}
                if(p==cond.size())break;
                if(!truth_seen||p+1>=cond.size()||cond[p].op!=O::JumpTrue||cond[p+1].op!=O::Pop){valid=false;break;}
                // The true edge may skip exactly the next equality and its
                // truth conversion, then continue with the enclosing OR.
                size_t target=p+6;
                if(target>cond.size()||cond[p].target!=target||target==0||cond[target-1].op!=O::Truth){valid=false;break;}
                p+=2;pending=true;
            }
            if(entry.keys.empty()||!valid){valid=false;break;}cases.push_back(std::move(entry));
        }
        if(valid&&dst&&update&&!cases.empty()){
            std::array<int64_t,128> delta;delta.fill(otherwise);std::array<bool,128> assigned{};
            vector<pair<string_view,int64_t>> multi;
            for(const auto& item:cases)for(auto key:item.keys){
                if(key.size()==1&&static_cast<unsigned char>(key[0])<128){auto c=static_cast<unsigned char>(key[0]);if(!assigned[c]){assigned[c]=true;delta[c]=item.delta;}}
                else if(std::none_of(multi.begin(),multi.end(),[&](const auto& pair){return pair.first==key;}))multi.emplace_back(key,item.delta);
            }
            auto total=dst->v->small_value();const auto& input=source->sread();uint64_t groups=0;
            for(size_t p=0;p<input.size();){size_t q=p+1;while(q<input.size()&&(static_cast<unsigned char>(input[q])&0xc0)==0x80)++q;
                const auto c=static_cast<unsigned char>(input[p]);int64_t step=otherwise,next;
                if(q==p+1&&c<128)step=delta[c];else{auto key=string_view(input).substr(p,q-p);for(auto& x:multi)if(x.first==key){step=x.second;break;}}
                if(!scalar_int(B::Add,total,step,next))return false;total=next;p=q;++groups;
            }
            if(groups){store_register(*update,*dst,RegisterValue::integer(total));lvm_instructions+=groups*4;}
            return true;
        }
    }
    // A string membership conditional followed by one scalar update. Resolve
    // target once, prove it cannot be modified by the body, iterate every
    // UTF-8 group and apply the actual checked increment/decrement.
    if(source->type_id!=LVSId::String||
       (type!="char"&&type!="string"&&type!="str"&&type!="any")||
       body.size()!=1||body[0].op!=O::IfBlock||body[0].blocks.size()!=2||
       !body[0].blocks[0]||!body[0].blocks[1])return false;
    const auto& test=body[0].blocks[0]->ins;const auto& action=body[0].blocks[1]->ins;
    if(test.size()!=3||test[0].op!=O::Load||test[0].t!=inst.t||
       test[2].op!=O::Binary||(test[2].t!="in"&&test[2].t!="NOT in")||
       action.size()!=2||action[0].op!=O::Const||!action[0].constant||
       action[0].constant->type_id!=LVSId::SmallInt||action[1].op!=O::CompoundName||
       (action[1].scalar!=B::Add&&action[1].scalar!=B::Sub))return false;
    auto* dst=lookup(action[1].t);if(!dst||dst->constant||!dst->v||
       dst->v->type_id!=LVSId::SmallInt||(dst->type!="int"&&dst->type!="any"))return false;
    V target;
    if(test[1].op==O::Const)target=test[1].constant;
    else if(test[1].op==O::Load){auto* p=lookup(test[1].t);if(p&&p!=dst)target=p->v;}
    if(!target)return false;
    int64_t total=dst->v->small_value(),step=action[0].constant->small_value(),delta,worst;
    const auto& input=source->sread();
    // Bound the maximum possible update before starting: on potential overflow
    // use the ordinary generic interpreter to retain exact BigInt behavior.
    if(input.size()>uint64_t(INT64_MAX)||!scalar_int(B::Mul,step,static_cast<int64_t>(input.size()),delta)||
       !scalar_int(action[1].scalar,total,delta,worst))return false;
    std::array<unsigned char,256> ascii{};
    vector<std::string_view> multi;
    bool string_target=target->type_id==LVSId::String;
    if(string_target){
        for(unsigned char c:target->sread())ascii[c]=1;
    }else if(target->type_id==LVSId::Set&&!clvs_packed_set(target)&&!clvs_frozen_flat(target)){
        auto items=clvs_sequence(target);
        for(const auto& item:items){
            if(item->type_id!=LVSId::String)return false;
            const auto& v=item->sread();
            if(v.size()==1)ascii[static_cast<unsigned char>(v[0])]=1;else multi.emplace_back(v);
        }
    }else return false;
    bool positive=test[2].t=="in",changed=false;
    for(size_t i=0;i<input.size();){
        size_t j=i+1;while(j<input.size()&&(static_cast<unsigned char>(input[j])&0xc0)==0x80)++j;
        const auto group=std::string_view(input).substr(i,j-i);
        bool has=j==i+1?ascii[static_cast<unsigned char>(input[i])]!=0:
            string_target?target->sread().find(group)!=string::npos:std::find(multi.begin(),multi.end(),group)!=multi.end();
        lvm_instructions+=4;
        if(has==positive){
            // Overflow is impossible given the maximum-update proof.
            total=action[1].scalar==B::Add?total+step:total-step;
            changed=true;lvm_instructions+=2;
        }
        i=j;
    }
    if(changed)store_register(action[1],*dst,RegisterValue::integer(total));
    return true;
}
#include "lvm_generic_flow.inc"
#include "lvm_generic_frame.inc"
#include "lvm_generic_search.inc"
#include "lvm_generic_class.inc"
[[gnu::noinline]] void frame_declare_register(ReusableBodyFrame& frame,const lvm::Instruction& i,RegisterValue value){
    const auto type=dtype(i.names);bool constant=has(i.names,"const");
    if(frame.scope->data.count(i.t))throw Error("already declared: "+i.t);
    // Initializer may load an aliased box; do not mutate a previous binding in that case.
    if(value.boxed){frame.bind(i.t,type,std::move(value).value(),constant,false);return;}
    auto node=frame.take(i.t);
    if(node.empty()){frame.bind(i.t,type,std::move(value).value(),constant,false);return;}
    auto& old=node.mapped();old.type=type;old.constant=false;old.tmp=false;
    store_register(i,old,std::move(value));old.constant=constant;
    frame.scope->data.insert(std::move(node));
}
RegisterValue register_binary(const lvm::Instruction& i,RegisterValue a,RegisterValue b){
    using B=lvm::ScalarOp;auto op=i.scalar;auto x=a.tag,y=b.tag;
    if(x==LVSId::SmallInt&&y==LVSId::SmallInt){
        int64_t result;if(scalar_int(op,a.small(),b.small(),result)){++lvm_register_ops;return RegisterValue::integer(result);}
    }
    bool nx=x==LVSId::SmallInt||x==LVSId::Float,ny=y==LVSId::SmallInt||y==LVSId::Float;
    if(nx&&ny){
        if(op>=B::Eq&&op<=B::Ge){
            int c=0;
            if(x==LVSId::SmallInt&&y==LVSId::SmallInt){auto m=a.small(),n=b.small();c=(m>n)-(m<n);}
            else if(x==LVSId::SmallInt)c=compare_int_float(a.small(),b.real());
            else if(y==LVSId::SmallInt)c=-compare_int_float(b.small(),a.real());
            else{auto m=a.real(),n=b.real();if(!std::isfinite(m)||!std::isfinite(n))throw Error("NCV comparing");c=(m>n)-(m<n);}
            ++lvm_register_ops;
            return RegisterValue::boolean(op==B::Eq?c==0:op==B::Ne?c!=0:op==B::Lt?c<0:op==B::Le?c<=0:op==B::Gt?c>0:c>=0);
        }
        if(x==LVSId::Float||y==LVSId::Float){
            // Exact division and overflowing integer operations deliberately
            // take the universal path; preserve the original rounding order.
            if(op==B::Add||op==B::Sub||op==B::Mul){
                auto m=a.real(),n=b.real();++lvm_register_ops;
                return RegisterValue::floating(op==B::Add?m+n:op==B::Sub?m-n:m*n);
            }
        }
    }
    return RegisterValue(generic_binary(i,std::move(a).value(),std::move(b).value()));
}
static RegisterValue register_unary(const string& op_name,RegisterValue value){
    if(op_name=="NOT"||op_name=="!")return RegisterValue::boolean(!value.test());
    if(op_name=="BNOT")return RegisterValue(integer(~asint(std::move(value).value())));
    if(op_name=="+")return value;
    if(value.tag==LVSId::Float)return RegisterValue::floating(-value.real());
    return RegisterValue(op("-",integer_small(0),std::move(value).value()));
}
template<bool Scoped=false>
V register_execute(const lvm::P& p,const S& s,const V* locals,size_t count,bool discard=false,ReusableBodyFrame* frame=nullptr){
    int at=0;try{
    using O=lvm::Op;
    boost::container::small_vector<RegisterValue,8> stack;
    auto pop=[&](){if(stack.empty())throw Error("LumVM register stack underflow");auto v=std::move(stack.back());stack.pop_back();return v;};
    ++lvm_register_execs;
    size_t pc=0;
    while(pc<p->ins.size()){
        task_control::tick();
        const auto& i=p->ins[pc++];++lvm_instructions;if(i.line){at=i.line;line=i.line;lumino_debug::statement(i.line,s);}
        switch(i.op){
        case O::Const:stack.emplace_back(i.constant);break;
        case O::Load:stack.emplace_back(read_binding(p,i,s));break;
        case O::LoadLocal:
            if constexpr(Scoped)throw Error("invalid generic frame local opcode");
            else{if(i.count>=count)throw Error("missing local frame");stack.emplace_back(locals[i.count]);}break;
        case O::Binary:{auto b=pop(),a=pop();stack.push_back(register_binary(i,std::move(a),std::move(b)));break;}
        case O::Unary:stack.push_back(register_unary(i.t,pop()));break;
        case O::Truth:{auto a=pop();stack.push_back(RegisterValue::boolean(a.test()));break;}
        case O::Jump:pc=i.target;break;
        case O::JumpFalse:if(!stack.back().test())pc=i.target;break;
        case O::JumpTrue:if(stack.back().test())pc=i.target;break;
        case O::Pop:pop();break;
        case O::Format:{
            if(i.count>stack.size())throw Error("LumVM register stack underflow");
            auto base=stack.size()-i.count;string out;
            for(size_t j=base;j<stack.size();++j)stack[j].append_text(out);
            stack.resize(base);stack.emplace_back(text(std::move(out)));break;
        }
        case O::Store:{auto rhs=pop();store_register(i,resolve_binding(p,i,s),std::move(rhs));break;}
        case O::CompoundName:{auto rhs=pop();compound_register(i,resolve_binding(p,i,s),std::move(rhs));break;}
        case O::Declare:
            if constexpr(Scoped){auto rhs=pop();frame_declare_register(*frame,i,std::move(rhs));break;}
            else throw Error("invalid register bytecode");
        case O::Signal:
            if constexpr(Scoped)throw Jump{i.t,i.u,i.count?std::move(pop()).value():val()};
            else return i.count?std::move(pop()).value():val();
        case O::Nop:break;
        default:throw Error("invalid register bytecode");
        }
    }
    if(stack.empty())return discard?V{}:val();
    return std::move(stack.back()).value();
    }catch(const LocatedError&){throw;}catch(const Error& e){throw LocatedError(e.what(),at?at:line);}
}
[[gnu::noinline]] V frame_execute(const lvm::P& p,ReusableBodyFrame& frame){
    return register_execute<true>(p,frame.scope,nullptr,0,true,&frame);
}
[[gnu::noinline]] string loop_frame(const lvm::P& body,ReusableBodyFrame& frame,const string& k){
    task_control::tick();
    try{gc_maybe();frame_execute(body,frame);}
    catch(Jump& j){if((j.target.empty()||j.target==k)&&(j.k=="break"||j.k=="continue"))return j.k;throw;}
    return "";
}
// Keep the cold frame-specific machinery out of the hot generic dispatcher.
[[gnu::noinline,gnu::cold]] void reusable_while(const lvm::Instruction& i,const S& s){
    ReusableBodyFrame frame(scope(s));
    while(condition(i.blocks[0],s)){
        auto r=loop_frame(i.blocks[1],frame,"while");frame.recycle();if(r=="break")break;lumino_debug::statement(i.line,s);
    }
}
[[gnu::noinline,gnu::cold]] void reusable_for(const lvm::Instruction& i,const S& q){
    ReusableBodyFrame frame(scope(q));
    while(condition(i.blocks[1],q)){
        auto r=loop_frame(i.blocks[3],frame,"for");frame.recycle();if(r=="break")break;execute_statement(i.blocks[2],q);lumino_debug::statement(i.line,q);
    }
}
static V register_check(V v,const string& type){
    if(lvs_accepts_simple(v,type))return v;
    return check(std::move(v),type);
}
bool can_register_call(const V& f,size_t count){
    if(clvs_external_native||f->type_id!=LVSId::Function)return false;
    const auto& def=f->bytecode();
    if(!def->fast_body||def->virtual_body||count!=def->params.size())return false;
    // A lazy resolver can execute arbitrary code. Keep the ordinary frame
    // and name semantics whenever there is such a resolver in the closure.
    if(def->fast_captures)for(auto p=f->scope().get();p;p=p->parent_.get())if(p->resolver)return false;
    return true;
}
V register_call(const V& f,const V* args,size_t count){
    const auto& def=f->bytecode();boost::container::small_vector<V,16> checked;
    for(size_t j=0;j<count;++j)checked.push_back(register_check(args[j],def->fast_types[j]));
    ++lvm_fast_calls;++lvm_register_calls;gc_maybe();
    return register_check(register_execute(def->fast_body,f->scope(),checked.data(),count),def->ret);
}
// Generic fast-return call + assignment. Keep the existing register executor
// for every non-scalar/conditional call. This private path retains a new scalar
// result inline until the assignment boundary, avoiding the otherwise mandatory
// return box while preserving captured lexical reads and argument validation.
[[gnu::noinline]] RegisterValue register_call_inline_result(const V& f,const V* args,size_t count){
    const auto& def=f->bytecode();boost::container::small_vector<V,16> checked;
    for(size_t j=0;j<count;++j)checked.push_back(register_check(args[j],def->fast_types[j]));
    ++lvm_fast_calls;++lvm_register_calls;gc_maybe();++lvm_register_execs;
    const auto& p=def->fast_body;const auto& s=f->scope();int at=0;
    boost::container::small_vector<RegisterValue,8> stack;
    auto pop=[&](){if(stack.empty())throw Error("LumVM register stack underflow");auto v=std::move(stack.back());stack.pop_back();return v;};
    RegisterValue result;
    try{using O=lvm::Op;for(const auto& i:p->ins){
        task_control::tick();++lvm_instructions;if(i.line){at=i.line;line=i.line;}
        switch(i.op){
        case O::Const:stack.emplace_back(i.constant);break;
        case O::Load:stack.emplace_back(read_binding(p,i,s));break;
        case O::LoadLocal:if(i.count>=checked.size())throw Error("missing local frame");stack.emplace_back(checked[i.count]);break;
        case O::Binary:{auto b=pop(),a=pop();stack.push_back(register_binary(i,std::move(a),std::move(b)));break;}
        case O::Unary:stack.push_back(register_unary(i.t,pop()));break;
        case O::Format:{if(i.count>stack.size())throw Error("LumVM register stack underflow");auto base=stack.size()-i.count;string out;for(size_t j=base;j<stack.size();++j)stack[j].append_text(out);stack.resize(base);stack.emplace_back(text(std::move(out)));break;}
        case O::Nop:break;
        default:throw Error("invalid inline return bytecode");
        }
    }
    result=stack.empty()?RegisterValue(val()):std::move(stack.back());
    }catch(const LocatedError&){throw;}catch(const Error& e){throw LocatedError(e.what(),at?at:line);}
    // As with register_call(), return-contract failures are located by the caller.
    if(!result.boxed&&(def->ret=="any"||(def->ret=="int"&&result.tag==LVSId::SmallInt)||(def->ret=="float"&&result.tag==LVSId::Float)||(def->ret=="bool"&&result.tag==LVSId::Bool)))return result;
    return RegisterValue(register_check(std::move(result).value(),def->ret));
}
[[gnu::noinline]] bool try_inline_call_store(const lvm::P& p,const S& s,const A* locals){
    using O=lvm::Op;const auto n=p->ins.size();if(n<2||n>18)return false;const auto& c=p->ins[n-2];const auto& d=p->ins[n-1];
    if(c.op!=O::CallNamedDirect||(d.op!=O::Store&&d.op!=O::CompoundName)||c.count!=n-2)return false;
    for(size_t j=0;j<c.count;++j)if(!scalar_operand(p->ins[j]))return false;
    // Peek at literal lexical bindings without calling resolvers or changing
    // evaluation/error order. If any resolver exists, leave the old path intact.
    V f;for(auto q=s.get();q;q=q->parent_.get()){
        if(q->resolver)return false;
        if(!f){auto it=q->data.find(c.t);if(it!=q->data.end())f=it->second.v;}
    }
    if(!f||f->type_id!=LVSId::Function||f->bytecode()->deferred||(c.u=="direct"&&!f->bytecode()->module.empty())||f->bytecode()->virtual_body)return false;
    const bool fast=can_register_call(f,c.count);
    if(!fast&&(!lvs_gc_enabled||(c.count==0&&f->bytecode()->params.empty()&&lvm::scope_free(f->bytecode()->body))))return false;
    RegisterValue result;
    {
        boost::container::small_vector<V,16> args;
        for(size_t j=0;j<c.count;++j)args.push_back(read_operand(p,p->ins[j],s,locals));
        ++lvm_instructions;if(c.line)line=c.line;
        if(!fast)task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
        diagnostics_stack::Frame observed(f->bytecode()->name,line);
        adaptive_profile::Trace trace(f->bytecode()->name);
        if(fast){
            if(f->bytecode()->fast_inline_return)result=register_call_inline_result(f,args.data(),args.size());
            else result=RegisterValue(register_call(f,args.data(),args.size()));
        }else result=RegisterValue(pooled_ordinary_call(f,std::span<const V>(args.data(),args.size())));
    }
    ++lvm_instructions;if(d.line)line=d.line;auto& dst=resolve_binding(p,d,s);
    if(d.op==O::CompoundName)compound_register(d,dst,std::move(result));else store_register(d,dst,std::move(result));
    return true;
}
#include "code_extension_fast.inc"
V execute(lvm::P p,S s,lvm::OperandStack stack={},bool class_body=false,const A* locals=nullptr,shared_ptr<lvm::Function> active_fn=nullptr,bool discard_result=false){
    // Keep virtual trace records alive across the interpreter catch below.
    unique_ptr<diagnostics_stack::VirtualFrames> virtual_trace;
    unique_ptr<adaptive_profile::VirtualTraces> virtual_profile;
    int at=p&&!p->ins.empty()?p->ins.front().line:0;try{
    using O=lvm::Op;
    gc_maybe();
    if(!p)throw Error("missing LumVM program");
    if(!lumino_debug::active()&&!active_fn&&stack.empty()&&p->ins.size()==1){
        const auto& i=p->ins[0];if(i.op==O::Const||i.op==O::Load||i.op==O::LoadLocal){++lvm_instructions;if(i.line)line=i.line;
            if(i.op==O::Const)return i.constant;if(i.op==O::LoadLocal){if(!locals)throw Error("missing local frame");return locals->at(i.count);}return read_binding(p,i,s);}
    }
    // A scalar binary expression (especially a while/for condition)
    // can evaluate its two operands without allocating an operand stack.
    if(!lumino_debug::active()&&!active_fn&&stack.empty()&&p->ins.size()==3){
        const auto& a=p->ins[0];const auto& b=p->ins[1];const auto& c=p->ins[2];
        if(scalar_operand(a)&&scalar_operand(b)&&c.op==O::Binary){
            auto lhs=read_operand(p,a,s,locals),rhs=read_operand(p,b,s,locals);
            ++lvm_instructions;if(c.line)line=c.line;
            return generic_binary(c,std::move(lhs),std::move(rhs));
        }
    }
    // Frequent generic loop bodies such as x++ and sum+=item do not need
    // a heap-allocated operand stack or a virtual call frame.
    if(!lumino_debug::active()&&!active_fn&&stack.empty()&&p->ins.size()==2){
        const auto& a=p->ins[0];const auto& b=p->ins[1];
        if((a.op==O::Const||a.op==O::Load)&&b.op==O::CompoundName){
            ++lvm_instructions;if(a.line)line=a.line;
            auto rhs=a.op==O::Const?a.constant:read_binding(p,a,s);
            ++lvm_instructions;if(b.line)line=b.line;
            generic_compound(b,resolve_binding(p,b,s),rhs);return discard_result?V{}:val();
        }
    }
    if(!lumino_debug::active()&&!active_fn&&stack.empty()&&!clvs_external_native){
        if(!vm_enabled&&p->ins.size()>=2&&p->ins[p->ins.size()-2].op==O::CallNamedDirect&&try_inline_call_store(p,s,locals))return discard_result?V{}:val();
        if(p->ins.size()==4){
            const auto& a=p->ins[0];const auto& b=p->ins[1];const auto& c=p->ins[2];const auto& d=p->ins[3];
            if(scalar_operand(a)&&scalar_operand(b)&&c.op==O::Binary&&(d.op==O::Store||d.op==O::CompoundName)){
                auto lhs=read_operand(p,a,s,locals),rhs=read_operand(p,b,s,locals);
                ++lvm_instructions;if(c.line)line=c.line;auto result=generic_binary(c,std::move(lhs),std::move(rhs));
                ++lvm_instructions;if(d.line)line=d.line;auto& dst=resolve_binding(p,d,s);
                if(d.op==O::CompoundName)generic_compound(d,dst,result);
                else{if(dst.constant)throw Error("Cannot modify constant "+d.t);dst.v=check(std::move(result),dst.type);}
                return discard_result?V{}:val();
            }
        }
        if(p->ins.size()>=5&&lvm::linear_scalar(p))return register_execute(p,s,locals?locals->data():nullptr,locals?locals->size():0,discard_result);
    }
    auto pop=[&](){if(stack.empty())throw Error("LumVM stack underflow");V v=std::move(stack.back());stack.pop_back();return v;};
    auto take=[&](size_t n){if(n>stack.size())throw Error("LumVM stack underflow");A r(make_move_iterator(stack.end()-n),make_move_iterator(stack.end()));stack.resize(stack.size()-n);return r;};
    size_t pc=0;
    struct VirtualFrame{lvm::P program;S scope;lvm::OperandStack stack;size_t pc;shared_ptr<lvm::Function> fn;int at;};
    vector<VirtualFrame> frames;
    auto complete=[&](V result)->bool{
        result=check(result,active_fn->ret);s->cleanup();
        if(frames.empty()){stack.clear();stack.push_back(std::move(result));return false;}
        auto parent=std::move(frames.back());frames.pop_back();
        if(virtual_trace)virtual_trace->restore(frames.size());
        if(virtual_profile)virtual_profile->restore(frames.size());
        p=std::move(parent.program);s=std::move(parent.scope);stack=std::move(parent.stack);pc=parent.pc;active_fn=std::move(parent.fn);at=parent.at;
        stack.push_back(std::move(result));return true;
    };
    auto named_call=[&](V f,A args){
        if(active_fn&&f->type_id==LVSId::Function&&f->bytecode()->virtual_body){
            auto def=f->bytecode();
            // The caller has no remaining work other than returning this
            // result; equal scalar return contracts need no extra frame.
            bool tail=stack.empty()&&pc<p->ins.size()&&p->ins[pc].op==O::Signal&&
                p->ins[pc].t=="return"&&p->ins[pc].count==1&&active_fn->ret==def->ret&&
                has({"any","int","float","bool","string","str","VOID","void"},def->ret);
            if(!tail&&frames.size()>=65535)throw Error("LVCS frame limit exceeded");
            auto child=virtual_scope(f,args);
            if(tail)s->cleanup();else frames.push_back({p,s,std::move(stack),pc,active_fn,at});
            if(diagnostics_stack::enabled) [[unlikely]] {if(!virtual_trace)virtual_trace=make_unique<diagnostics_stack::VirtualFrames>();virtual_trace->transfer(frames.size(),def->name,line);}
            if(adaptive_profile::current.load(memory_order_relaxed)) [[unlikely]] {
                if(!virtual_profile)virtual_profile=make_unique<adaptive_profile::VirtualTraces>();
                virtual_profile->transfer(frames.size(),def->name);
            }
            p=def->virtual_body;s=std::move(child);stack.clear();pc=0;active_fn=std::move(def);at=0;
        }else stack.push_back(call(f,std::move(args)));
    };
    for(;;){
        task_control::tick();
        if(pc>=p->ins.size()){
            if(active_fn){if(complete(val()))continue;return stack.back();}
            break;
        }
        const auto& i=p->ins[pc++];++lvm_instructions;if(i.line){at=i.line;line=i.line;lumino_debug::statement(i.line,s);}
        switch(i.op){
        case O::Const:stack.push_back(i.constant);break;
        case O::Load:stack.push_back(read_binding(p,i,s));break;
        case O::LoadLocal:if(!locals)throw Error("missing local frame");stack.push_back(locals->at(i.count));break;
        case O::Unary:{auto v=pop();if(i.t=="NOT"||i.t=="!")stack.push_back(make_lumino_bool(!truth(v)));else if(i.t=="BNOT")stack.push_back(integer(~asint(v)));else if(i.t=="+")stack.push_back(v);else if(v->type_id==LVSId::Float)stack.push_back(num(-v->d()));else stack.push_back(op("-",integer_small(0),v));break;}
        case O::Binary:{auto b=pop(),a=pop();stack.push_back(generic_binary(i,std::move(a),std::move(b)));break;}
        case O::Truth:{auto v=pop();stack.push_back(make_lumino_bool(truth(v)));break;}
        case O::Jump:pc=i.target;break;
        case O::JumpFalse:if(!lvs_truth(stack.back()))pc=i.target;break;
        case O::JumpTrue:if(lvs_truth(stack.back()))pc=i.target;break;
        case O::Pop:pop();break;
        case O::Format:{
            if(i.count>stack.size())throw Error("LumVM stack underflow");
            auto base=stack.size()-i.count;string r;
            for(size_t j=base;j<stack.size();++j){
                const auto& x=stack[j];
                if(x->type_id==LVSId::String)r+=x->sread();
                else if(x->type_id==LVSId::SmallInt){
                    append_small_int(r,x->small_value());
                }else r+=show(x);
            }
            stack.resize(base);stack.push_back(text(std::move(r)));break;
        }
        case O::List:case O::Tuple:stack.push_back(clvs_runtime_sequence(take(i.count),i.op==O::List?"lst":"tuple"));break;
        case O::Set:{auto items=take(i.count);auto result=val("set");for(auto& x:items)clvs_set_add(result,x);stack.push_back(result);break;}
        case O::ArgPack:{auto v=pop();stack.push_back(v->k()=="tuple"?v:arr(A{v},"tuple"));break;}
        case O::Dict:{auto a=take(i.count);auto v=val("dct");for(size_t j=0;j<a.size();j+=2)dictput(v,a[j],a[j+1]);stack.push_back(v);break;}
        case O::GetAttr:{auto obj=pop();stack.push_back(i.u=="quoted"?quoted_member(obj,i.t):member(obj,i.t));break;}
        case O::GetIndex:{auto k=pop(),v=pop();stack.push_back(indexv(v,k));break;}
        case O::Slice:{
            auto r=pop(),l=pop(),v=pop();
            if(v->type_id==LVSId::String){
                CLVSStringIndex local;auto& index=clvs_string_index(v,local);
                const auto& str=v->sread();index.build(str);
                long long len=static_cast<long long>(index.length);
                auto bound=[&](V x,bool present,long long def){if(!present)return def;return slice_bound(x,len);};
                auto start=bound(l,i.count&1,0),end=max(start,bound(r,i.count&2,len));
                auto first=index.byte_offset(start,str.size()),last=index.byte_offset(end,str.size());
                stack.push_back(text(str.substr(first,last-first)));break;
            }
            if(auto p=clvs_native_bytes(v)){
                auto len=static_cast<long long>(p->size());
                auto start=(i.count&1)?slice_bound(l,len):0;
                auto end=max(start,(i.count&2)?slice_bound(r,len):len);
                stack.push_back(packed_bytes(vector<unsigned char>(p->begin()+start,p->begin()+end)));break;
            }
            auto b=iterable(v);long long len=b.size();
            auto bound=[&](V x,bool present,long long def){if(!present)return def;return slice_bound(x,len);};
            auto start=bound(l,i.count&1,0),end=max(start,bound(r,i.count&2,len));A out(b.begin()+start,b.begin()+end);
            if(v->k()=="string"){string r;for(auto& x:out)r+=x->sread();stack.push_back(text(r));}else stack.push_back(arr(std::move(out),v->k()));break;
        }
        case O::Call:case O::Select:stack.push_back(invoke_site(*i.site,s));break;
        case O::CallNamed:{auto args=pop(),name=pop();named_call(s->get(stringval(name)),tupleargs(args));break;}
        case O::CallNamedDirect:{
            if(i.count>stack.size())throw Error("LumVM stack underflow");
            auto f=s->get(i.t);
            if(i.u=="direct"&&f->type_id==LVSId::Function&&!f->bytecode()->module.empty())throw Error("use pkgExtension.method(name, tuple) for package methods");
            if(f->type_id==LVSId::Function&&f->bytecode()->deferred)adaptive_lazy::materialize(f->bytecode());
            // Pass the argument range directly from the operand stack.
            // When the typed compiler is enabled keep its existing priority.
            if(vm_enabled&&lvm_local_enabled&&!clvs_external_native&&!task_control::current&&!lumino_debug::active()&&f->type_id==LVSId::Function&&f->bytecode()->local_code&&!f->bytecode()->compact_call&&!f->bytecode()->fast_body&&!f->bytecode()->virtual_body&&f->bytecode()->params.size()==i.count){
                boost::container::small_vector<const Value*,16> seen;
                if(!prefer_typed_numeric_loop(f,std::span<const V>(i.count?stack.data()+stack.size()-i.count:nullptr,i.count))&&local_guard(f,seen)){
                    DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                    auto base=stack.size()-i.count;++lvm_local_calls;++lvm_fast_calls;
                    diagnostics_stack::Frame observed(f->bytecode()->name,line);
                    adaptive_profile::Trace trace(f->bytecode()->name);
                    auto result=execute_local(f,std::span<const V>(i.count?stack.data()+base:nullptr,i.count));
                    stack.resize(base);stack.push_back(std::move(result));break;
                }
            }
            if(!lumino_debug::active()&&can_register_call(f,i.count)&&(!vm_enabled||!f->bytecode()->compact_call)){
                DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                auto base=stack.size()-i.count;
                diagnostics_stack::Frame observed(f->bytecode()->name,line);
                adaptive_profile::Trace trace(f->bytecode()->name);
                auto result=register_call(f,i.count?stack.data()+base:nullptr,i.count);
                stack.resize(base);stack.push_back(std::move(result));
            }else if(!vm_enabled&&!clvs_external_native&&!lumino_debug::active()&&lvs_gc_enabled&&
                      f->type_id==LVSId::Function&&!f->bytecode()->virtual_body&&
                      !(i.count==0&&f->bytecode()->params.empty()&&lvm::scope_free(f->bytecode()->body))){
                // Generic ordinary calls can bind directly from the operand stack.
                // The caller's stack retains arguments until return, equivalent to
                // the old moved argument vector. Virtual/fast/native paths retain
                // their existing contracts and closure owner checks remain decisive.
                task_control::poll();DepthGuard guard(call_depth,512,"Recursion limit exceeded");
                auto base=stack.size()-i.count;
                diagnostics_stack::Frame observed(f->bytecode()->name,line);
                adaptive_profile::Trace trace(f->bytecode()->name);
                auto result=pooled_ordinary_call(f,std::span<const V>(i.count?stack.data()+base:nullptr,i.count));
                stack.resize(base);stack.push_back(std::move(result));
            }else{auto args=take(i.count);named_call(std::move(f),std::move(args));}
            break;
        }
        case O::Closure:stack.push_back(functionv(i.fn,s));break;
        case O::Store:{auto rhs=pop();auto& b=resolve_binding(p,i,s);if(b.constant)throw Error("Cannot modify constant "+i.t);b.v=check(rhs,b.type);break;}
        case O::CompoundName:{auto rhs=pop();generic_compound(i,resolve_binding(p,i,s),rhs);break;}
        case O::CompoundAttrName:{auto rhs=pop(),obj=s->get(i.t);auto result=op(i.u,member(obj,i.names[0]),rhs);set_attr(obj,i.names[0],result);break;}
        case O::SetIndex:{auto k=pop(),o=pop(),v=pop();set_index(o,k,v);break;}
        case O::SetAttr:{auto o=pop(),v=pop();set_attr(o,i.t,v);break;}
        case O::Multi:{
            auto a=take(i.count);
            if(!i.t.empty()){auto old=execute(i.blocks[0],s);execute(i.blocks[1],s,{op(i.t,old,a[0])});}
            else{if(a.size()!=i.blocks.size())throw Error("assignment count mismatch");for(size_t j=0;j<a.size();j++)execute(i.blocks[j],s,{a[j]});}
            break;
        }
        case O::Declare:{
            auto v=pop();string t=dtype(i.names);bool c=has(i.names,"const"),tmp=has(i.names,"tmp");auto dst=has(i.names,"global")?s->root.lock():s;
            if(c&&!i.count)throw Error("constant requires initialization");if(t=="infer"){if(!i.count)throw Error("inferred variable requires value");t=typenamev(v);}
            static const set<string> known={"any","int","float","bool","string","str","lst","dct","void","VOID","tuple","set","byte","bytes","complex","char"};
            auto separator=t.find(':');string base_type=separator==string::npos?t:t.substr(separator+1);
            if(!known.count(base_type)&&!systcm_types::annotation(base_type)&&s->get(base_type)->k()!="class")throw Error("unknown type "+base_type);
            if(active_call_frame&&active_call_frame->scope.get()==dst.get())active_call_frame->bind(i.t,t,std::move(v),c,tmp);
            else declare(dst,i.t,t,v,c,tmp);break;
        }
        case O::Import:{auto m=code_extension::name(i.t)?pkg_import(s):load(i.t);if(i.t=="OS")initialize(m);if(!s->data.count(i.u)||s->data[i.u].v!=m)declare(s,i.u,"any",m);break;}
        case O::ImportDefault:import_default(i.t,i.u,s);break;
        case O::LoadMembers:load_members(i.t,i.names,i.sources,s);break;
        case O::Define:{
            V pkg;
            if(!i.fn->module.empty()){
                auto m=s->get(i.fn->module);
                if(m->k()!="module"||!m->ready()||(m->s()!="pkgExtension"&&!(lumino_legacy_syntax()&&m->s()=="lumlan")))throw Error("pkgExtension not initialized");
                if(pkg_is(m)){if(i.fn->cls)throw Error("use class Name:{}");if(pkg_public(m))throw Error("cannot define into another package");pkg=m;}
            }
            if(pkg){if(i.t.empty())throw Error("empty package method name");declare(pkg->scope()->parent(),pkg_key(i.t),"any",functionv(i.fn,s),true);break;}
            S closure=s;
            if(class_body&&!i.fn->cls&&i.fn->module.empty()){
                auto it=s->data.find(string(1,char(31))+"super");
                if(it!=s->data.end()){closure=scope(s);declare(closure,"super","any",it->second.v,true);}
            }
            auto f=functionv(i.fn,closure);if(i.fn->cls&&!i.blocks.empty()){f->parent()=execute(i.blocks[0],s);if(f->parent()->k()!="class")throw Error("extends requires class");}
            if(class_body&&!i.fn->cls)s->data.erase(i.t);declare(s,i.t,"any",f);break;
        }
        case O::Enum:{auto v=val("enum");v->scope()=scope();size_t j=0;for(auto& x:i.names)declare(v->scope(),x,"any",enum_value(i.t+"."+x,j++),true);declare(s,i.t,"any",v,true);break;}
        case O::IfBlock:for(size_t j=0;j<i.blocks.size();j+=2)if(!i.blocks[j]||condition(i.blocks[j],s)){blockrun(i.blocks[j+1],s);break;}break;
        case O::While:case O::For:{
            if(i.op==O::For&&!clvs_external_native&&!task_control::current&&!lumino_debug::active()&&try_extension_call_loop(i,s)){
                if(vm_enabled){++vm_loops;++lvm_tight_loops;}else ++lvm_generic_loops;
                break;
            }
            if(i.op==O::For&&vm_enabled&&lvm_local_enabled&&!clvs_external_native&&!task_control::current&&!lumino_debug::active()&&try_local_call_loop(i,s)){
                ++vm_loops;++lvm_tight_loops;++lvm_local_call_loops;break;
            }
            // Typed compiler may decline; both paths execute bytecode only.
            V loop_return;
            if(vm_enabled&&call_depth<512&&!lumino_debug::active()&&i.typed_recipe&&lumino_vm::try_loop(i.typed_recipe,s,modules.count("smanip")&&modules.at("smanip")->ready(),[](const V& f)->shared_ptr<const lumino_vm::InlineFunction>{return call_depth<512?f->bytecode()->inline_int:nullptr;},&lvm_tight_loops,&loop_return,!lvm_local_enabled&&!clvs_external_native)){
                ++vm_loops;
                if(loop_return){if(active_fn){if(!complete(std::move(loop_return)))return stack.back();}else throw Jump{"return","",std::move(loop_return)};}
                break;
            }
            if(vm_enabled&&!lumino_debug::active()&&i.typed_recipe&&clvs_compact::try_loop(i.typed_recipe,s)){++vm_loops;break;}
            ++lvm_generic_loops;
            if(i.op==O::While){
                if(generic_counted_loop(i,s,false)||generic_flow_loop(p,i,s)) [[unlikely]] break;
                bool reuse=lvm::scope_free(i.blocks[1]);
                SlotCacheGuard guard(active_bindings,s,i.blocks[0],reuse&&lvm::foreach_scope_reusable(i.blocks[0])&&lvm::foreach_scope_reusable(i.blocks[1]));
                if(!reuse&&!clvs_external_native&&!lumino_debug::active()&&reusable_flat_frame(i.blocks[1])) [[unlikely]] {reusable_while(i,s);}
                else while(condition(i.blocks[0],s)){if(loop(i.blocks[1],reuse?s:scope(s),"while",reuse)=="break")break;lumino_debug::statement(i.line,s);}
            }else{
                auto q=scope(s);execute_statement(i.blocks[0],q);
                if(generic_counted_loop(i,q,true)||generic_search_loop(i,q)||generic_flow_loop(p,i,q)) [[unlikely]] {q->cleanup();break;}
                bool reuse=lvm::scope_free(i.blocks[3]);
                {
                    SlotCacheGuard guard(active_bindings,q,i.blocks[1],reuse&&lvm::foreach_scope_reusable(i.blocks[1])&&lvm::foreach_scope_reusable(i.blocks[2])&&lvm::foreach_scope_reusable(i.blocks[3]));
                    if(!reuse&&!clvs_external_native&&!lumino_debug::active()&&reusable_flat_frame(i.blocks[3])) [[unlikely]] {reusable_for(i,q);}
                    else while(condition(i.blocks[1],q)){if(loop(i.blocks[3],reuse?q:scope(q),"for",reuse)=="break")break;execute_statement(i.blocks[2],q);lumino_debug::statement(i.line,q);}
                }
                q->cleanup();
            }
            break;
        }
        case O::Each:{
            // General fusion: for (item in source) : { target.append(item) }.
            // Both names are ordinary lexical bindings; no callbacks or lazy
            // resolvers are bypassed. Snapshot before writes, including when
            // target and source alias, and retain every element-type check.
            if(vm_enabled&&!lumino_debug::active()&&!clvs_external_native&&i.blocks[0]->ins.size()==1&&
                i.blocks[0]->ins[0].op==O::Load&&i.blocks[1]->ins.size()==2&&
                i.blocks[1]->ins[0].op==O::Call&&i.blocks[1]->ins[1].op==O::Pop){
                const auto& site=*i.blocks[1]->ins[0].site;
                if(site.kind==lvm::CallSite::Member&&!site.direct_attr&&site.name=="append"&&site.receiver&&
                    site.receiver->ins.size()==1&&site.receiver->ins[0].op==O::Load&&site.receiver->ins[0].t!=i.t&&
                    site.args.size()==1&&!site.args[0].named&&site.args[0].code&&site.args[0].code->ins.size()==1&&
                    site.args[0].code->ins[0].op==O::Load&&site.args[0].code->ins[0].t==i.t){
                    auto lexical=[&](const string& name)->V{
                        for(auto q=s;q;q=q->parent()){
                            if(q->resolver)return {};
                            auto it=q->data.find(name);if(it!=q->data.end())return it->second.v;
                        }return {};
                    };
                    auto src=lexical(i.blocks[0]->ins[0].t),dst=lexical(site.receiver->ins[0].t);
                    if(src&&dst&&dst->type_id==LVSId::List&&
                        (src->type_id==LVSId::List||src->type_id==LVSId::Tuple||src->type_id==LVSId::Set||
                         src->type_id==LVSId::Bytes||src->type_id==LVSId::String||src->type_id==LVSId::Dict)){
                        const auto type=dtype(i.names);
                        if(clvs_hash_enabled()&&(type=="int"||type=="any")){
                            if(auto packed=clvs_native_list(dst)){
                                if(auto typed=dynamic_cast<const LVSTypedList*>(dst.get());!typed||typed->element_type=="int"||typed->element_type=="any"){
                                    if(auto table=clvs_packed_set(src)){
                                        auto keys=table->copy_keys();for(auto key:keys){task_control::tick();packed->native_values.push_back(key);}
                                        ++vm_loops;break;
                                    }
                                    const CLVSIntBuffer* source_buffer=nullptr;
                                    if(src->type_id==LVSId::List){if(auto p=clvs_native_list(src))source_buffer=&p->native_values;}
                                    if(src->type_id==LVSId::Tuple){if(auto p=clvs_native_tuple(src))source_buffer=&p->native_values;}
                                    if(source_buffer){CLVSIntBuffer snapshot=*source_buffer;for(size_t j=0;j<snapshot.size();++j){task_control::tick();packed->native_values.push_back(snapshot.get(j));}++vm_loops;break;}
                                }
                            }
                        }
                        auto snapshot=iterable(src);
                        for(auto& value:snapshot){
                            task_control::tick();
                            clvs_list_append(dst,check(value,type));
                        }
                        ++vm_loops;break;
                    }
                }
            }
            V loop_return;
            if(vm_enabled&&call_depth<512&&!lumino_debug::active()&&i.typed_recipe&&lumino_vm::try_loop(i.typed_recipe,s,modules.count("smanip")&&modules.at("smanip")->ready(),[](const V& f)->shared_ptr<const lumino_vm::InlineFunction>{return call_depth<512?f->bytecode()->inline_int:nullptr;},&lvm_tight_loops,&loop_return,!lvm_local_enabled&&!clvs_external_native)){
                ++vm_loops;
                if(loop_return){if(active_fn){if(!complete(std::move(loop_return)))return stack.back();}else throw Jump{"return","",std::move(loop_return)};}
                break;
            }
            ++lvm_generic_loops;
            auto source=execute(i.blocks[0],s);
            auto type=dtype(i.names);
            if(generic_each_adaptive(i,s,source,type)) [[unlikely]] break;
            bool reusable=lvm::foreach_scope_reusable(i.blocks[1]);
            if(reusable&&!clvs_external_native&&!lumino_debug::active()&&source->type_id==LVSId::String&&
                (type=="char"||type=="string"||type=="str"||type=="any")) [[unlikely]] {
                foreach_string_snapshot(i,s,std::move(source),type);break;
            }
            // Packed sequences already contain immutable int64 values.
            // Copy their native data rather than allocating N boxed integers
            // up front. Iteration still uses a snapshot under mutation.
            if(reusable&&clvs_hash_enabled()&&(type=="int"||type=="any")&&
                ((source->type_id==LVSId::List&&clvs_native_list(source))||
                 (source->type_id==LVSId::Tuple&&clvs_native_tuple(source)))){
                CLVSIntBuffer snapshot=source->type_id==LVSId::List?clvs_native_list(source)->native_values:clvs_native_tuple(source)->native_values;source.reset();
                if(snapshot.empty())break;
                auto q=scope(s);declare(q,i.t,type,integer_small(snapshot.get(0)));
                auto& binding=q->data.at(i.t);
                SlotCacheGuard guard(active_bindings,q,i.blocks[1],true);
                for(size_t j=0;j<snapshot.size();++j){
                    if(j){binding.v=integer_small(snapshot.get(j));lumino_debug::statement(i.line,q);}
                    if(loop(i.blocks[1],q,"for",true)=="break")break;
                }
                q->cleanup();break;
            }
            auto items=iterable(source);source.reset(); // snapshot, even if body changes the source
            if(items.empty())break;
            if(reusable){
                auto q=scope(s);declare(q,i.t,type,items.front());
                auto& binding=q->data.at(i.t);
                SlotCacheGuard guard(active_bindings,q,i.blocks[1],true);
                for(size_t j=0;j<items.size();++j){
                    if(j){binding.v=check(items[j],type);lumino_debug::statement(i.line,q);}
                    if(loop(i.blocks[1],q,"for",true)=="break")break;
                }
                q->cleanup();
            }else{
                for(auto& v:items){auto q=scope(s);declare(q,i.t,type,v);if(loop(i.blocks[1],q,"for")=="break")break;}
            }
            break;}
        case O::Special:{
            auto a=take(i.count);if(i.t=="exit"){if(a.size()>1)throw Error("exit takes zero or one argument");throw Exit{a.empty()?0:int(small(a[0]))};}
            if(i.t=="raise"){if(a.size()!=1)throw Error("raise takes one argument");throw Error(show(a[0]));}
            if(a.empty()||a.size()>2)throw Error("assert takes condition and optional message");if(!truth(a[0]))throw Error(a.size()>1?show(a[1]):"assertion failed");break;
        }
        case O::Signal:if(active_fn&&i.t=="return"){auto result=i.count?pop():val();if(!complete(std::move(result)))return stack.back();break;}throw Jump{i.t,i.u,i.count?pop():val()};
        case O::Switch:{auto v=pop();for(size_t j=0;j<i.blocks.size();j+=2)if(!i.blocks[j]||equal(v,execute(i.blocks[j],s))){blockrun(i.blocks[j+1],s);break;}break;}
        case O::Try:{
            auto final=i.count?i.blocks.back():nullptr;
            try{try{blockrun(i.blocks[0],s);}catch(const exception& e){bool handled=false;for(size_t j=0;j<i.names.size();j++){auto& t=i.names[j];if(t.empty()||t=="LuminoError"||t=="Exception"||string(e.what()).rfind(t+":",0)==0){blockrun(i.blocks[j+1],s);handled=true;break;}}if(!handled)throw;}}
            catch(const lumino_debug::Terminate&){throw;}catch(const task_control::Cancelled&){throw;}catch(const multitasks_impl::MemoryLimitExceeded&){throw;}catch(...){if(final)blockrun(final,s);throw;}if(final)blockrun(final,s);break;
        }
        case O::WebBlock:{auto e=pop();if(!extensions.count("lumWebsite"))throw Error("component block requires lumWebsite");auto ext=extensions.at("lumWebsite");if(!ext->enter||!ext->leave)throw Error("component block unavailable");ext->enter(e);try{blockrun(i.blocks[0],s);}catch(...){ext->leave();throw;}ext->leave();break;}
        case O::Nop:break;
        }
    }
    if(stack.size()>1)throw Error("LumVM stack imbalance");return stack.empty()?(discard_result?V{}:val()):stack.back();
    }catch(const LocatedError&){throw;}catch(const lumino_vm::TypedPopError& e){throw LocatedError(e.what(),e.source_line?e.source_line:(at?at:line));}catch(const Error& e){throw LocatedError(e.what(),at?at:line);}catch(const std::out_of_range&){throw LocatedError("IndexError: argument or index out of range",at?at:line);}
}
// AST is accepted only at the compilation boundary.
void run(N n,S s){auto p=lvm::Compiler().block(n);n.reset();execute_statement(p,s);gc_maybe();}
};
// The lease is scoped to a single task. On errors, including partial setup,
 // it dismantles the task context before the pool publishes completion.
struct WorkerRuntimeLease {
    static unique_ptr<Runtime>& cache(){static thread_local unique_ptr<Runtime> holder;return holder;}
    unique_ptr<Runtime> fresh;
    Runtime* current=nullptr;
    bool reused=false;
    WorkerRuntimeLease(const fs::path& source,const fs::path& base,bool typed){
        const char* mode=std::getenv("LUMINO_MULTITASKS_RUNTIME_REUSE");
        if(mode&&string(mode)=="0"){fresh=make_unique<Runtime>(source,base,typed);current=fresh.get();return;}
        auto& holder=cache();
        if(!holder)holder=make_unique<Runtime>(Runtime::WorkerTag{});
        reused=true;current=holder.get();
        try{current->begin_worker(source,base,typed);}catch(...){current->end_worker();holder.reset();throw;}
    }
    WorkerRuntimeLease(const WorkerRuntimeLease&)=delete;
    WorkerRuntimeLease& operator=(const WorkerRuntimeLease&)=delete;
    Runtime& get(){return *current;}
    ~WorkerRuntimeLease(){
        if(!reused){if(current)if(auto profile=adaptive_profile::current.load(memory_order_acquire))profile->collect(*current);return;}
        if(auto profile=adaptive_profile::current.load(memory_order_acquire))profile->collect(*current);
        current->end_worker();
        current->rng.reset(); // seed lazily in the next independent task
    }
};
V Runtime::multitask_create(A a){
    using namespace multitasks_impl;
    if(worker)throw Error("multitasks: nested threads are not supported in isolated workers");
    if(clvs_external_native)throw Error("multitasks: native extensions are incompatible with isolated threads");
    rescon_impl::arity(a,2);
    string name;V target;
    if(a[0]->type_id==LVSId::Function){
        target=a[0];for(auto& [key,b]:root->data)if(b.v==target){name=key;break;}
        if(name.empty())throw Error("multitasks: function reference must be bound at root scope");
    }else{
        name=stringval(a[0]);if(!root->data.count(name)&&root->data.count(pkg_key(name)))name=pkg_key(name);
        target=root->get(name);
    }
    if(target->type_id!=LVSId::Function||target->scope()!=root)throw Error("multitasks: expected a root-level Lumino function");
    SnapshotPlan plan(root);plan.name(name);plan.fn(target->bytecode());
    if(const char* mode=std::getenv("LUMINO_MULTITASKS_SNAPSHOT");mode&&string(mode)=="full")plan.full=true;
    auto input=make_unique<Snapshot>();input->name=name;
    {
        NoGC detached;DataCopy values;CodeCopy codes;
        for(auto& [key,b]:root->data){
            auto v=b.v;
            if(root_has_default&&import_bookkeeping(key)){
                if(key.starts_with("\x1f" "default-pending:")&&supported_module(v->s()))
                    input->pending_defaults.push_back(v->s());
                continue;
            }
            // Recover only audited native module entries in the worker.
            // Never transport a native closure or rebind a replaced value.
            auto origin=root_has_default?root->data.find(import_origin_key(key)):root->data.end();
            if(origin!=root->data.end()){
                auto m=origin->second.v;
                if(supported_module(m->s())&&m->ready()&&m->scope()->data.count(key)&&m->scope()->data.at(key).v==v){
                    input->native_members.push_back({key,m->s()});continue;
                }
            }
            if(v->type_id==LVSId::Function){
                if(v->scope()==root)input->functions.push_back({key,codes.fn(v->bytecode())});
            }else if(v->type_id==LVSId::Module){
                if(key=="."&&v->s()=="."){
                    for(auto& m:v->scope()->data.at(dot_registry).v->a())
                        if(supported_module(m->s()))input->dot_modules.push_back(m->s());
                    input->dot_ready=v->ready();
                }else if(supported_module(v->s()))input->modules.push_back({key,v->s(),v->ready()});
            }else if(v->type_id==LVSId::Native||v->type_id==LVSId::Class||v->type_id==LVSId::Instance||v->type_id==LVSId::Enum||v->type_id==LVSId::EnumValue||v->type_id==LVSId::WebCallback||v->type_id==LVSId::WebElement||v->type_id==LVSId::StringView||v->type_id==LVSId::Named){
                // Native closures and objects cannot be transported into an
                // isolated interpreter; their names are unavailable there.
                continue;
            }else if(plan.includes(key))input->data.emplace(key,Binding{values.copy(v),b.type,b.constant,b.tmp});
        }
        for(const auto& v:tupleargs(a[1]))input->args.push_back(values.copy(v));
    }
    if(!tasks)tasks=make_unique<Manager>();
    return integer(tasks->create(std::move(input)));
}
V Runtime::multitask_start(A a){
    using namespace multitasks_impl;
    rescon_impl::arity(a,1);
    if(worker||!tasks||clvs_external_native)throw Error("multitasks: start unavailable");
    auto& t=tasks->get(small(a[0]));
    if(t.state.load()!=State::Created)throw Error("multitasks: task already started or cancelled");
    (void)clvs_hash_enabled();(void)dict_snapshot_keys();
    t.control.deadline=t.timeout_seconds>0?task_control::Clock::now()+chrono::duration_cast<task_control::Clock::duration>(chrono::duration<double>(t.timeout_seconds)):task_control::Clock::time_point::max();
    t.state.store(State::Running);
    try{
        tasks->pool.submit(t,[&t,src=source,bin=base,typed=vm_enabled,channels=&tasks->channels]{
            worker=true;current_id=t.id;worker_channels=channels;
            active_memory_budget=t.memory.limit?&t.memory:nullptr;
            State terminal=State::Failed;
            task_control::current=&t.control;task_control::ticks=0;
            try{
                task_control::poll();
                {
                    WorkerRuntimeLease lease(src,bin,typed); Runtime& r=lease.get();
                    auto input=std::move(t.input);
                    DataCopy values;
                    for(auto& [name,b]:input->data)r.root->data[name]={values.copy(b.v),b.type,b.constant,b.tmp};
                    for(auto& m:input->modules){
                        auto v=code_extension::name(m.name)?r.pkg_import(r.root):r.load(m.name);if(m.ready)r.initialize(v);
                        r.root->data[m.alias]={v,"any",false,false};
                    }
                    for(auto& m:input->native_members){
                        auto v=r.load(m.module);r.initialize(v);
                        auto b=v->scope()->data.at(m.name);r.root->data[m.name]=b;r.mark_import(r.root,m.name,v);
                    }
                    for(auto& name:input->pending_defaults)r.register_default(r.load(name),r.root);
                    for(auto& name:input->dot_modules)r.import_dot(name,r.root);
                    if(input->dot_ready&&!input->dot_modules.empty())r.initialize(r.root->get("."));
                    for(auto& f:input->functions)r.root->data[f.alias]={r.functionv(f.fn,r.root),"any",false,false};
                    A args;for(auto& x:input->args)args.push_back(values.copy(x));
                    if(active_memory_budget)memory_checkpoint(true,arr(args,"tuple"));
                    auto result=r.call(r.root->get(input->name),std::move(args));
                    task_control::poll();
                    memory_checkpoint(true,result);
                    {NoGC detached;DataCopy output;t.result=output.copy(result);}
                }
                terminal=State::Done;
            }catch(const task_control::Cancelled& e){terminal=State::Cancelled;t.error=task_control::message(e.reason);t.input.reset();}
            catch(const MemoryLimitExceeded&){t.result.reset();t.input.reset();t.error="multitasks: worker memory limit exceeded ("+to_string(t.memory.limit)+" bytes; estimated "+to_string(t.memory.usage.load())+")";}
            catch(const Exit& e){t.error="multitasks: worker exit("+to_string(e.code)+")";}
            catch(const exception& e){t.error=runtime_error_text(e);}
            catch(...){t.error="multitasks: unknown worker error";}
            active_memory_budget=nullptr;
            task_control::current=nullptr;task_control::ticks=0;
            // Runtime teardown has collected its cycles. A pooled OS thread
            // must not carry a previous Runtime's weak GC registry, depth,
            // or current-task identity into its next scheduled job.
            if(lvs_gc_enabled){try{gc_collect();}catch(...){}}
            clvs_clear_string_index_cache();
            vector<weak_ptr<Value>>().swap(lvs_gc_values);
            vector<weak_ptr<Scope>>().swap(lvs_gc_scopes);
            lvs_gc_enabled=false;lvs_gc_debt=0;lvs_gc_threshold=adaptive_low_memory_enabled?768:2048;
            parse_depth=0;call_depth=0;worker_channels=nullptr;
            current_id=0;worker=false;
            return terminal; // pool publishes after marking this worker available
        });
    }catch(...){t.state.store(State::Created);throw;}
    return val();
}
void Runtime::multitask_module(const function<void(string,V)>& add){
    using namespace multitasks_impl;
    auto get=[this](const A& a)->Task&{rescon_impl::arity(a,1);if(worker||!tasks)throw Error("multitasks: no task table in this context");auto& t=tasks->get(small(a[0]));tasks->refresh(t);return t;};
    add("setMemoryLimit",native([this](A a){rescon_impl::arity(a,2);if(worker||!tasks)throw Error("multitasks: memory limit is main-only");auto& t=tasks->get(small(a[0]));if(t.state.load()!=State::Created)throw Error("multitasks: memory limit must be set before start");auto n=asint(a[1]);if(n<0||n>numeric_limits<uint64_t>::max())throw Error("multitasks: invalid memory limit");t.memory.limit=n.convert_to<uint64_t>();return val();}));
    add("memoryUsage",native([get](A a){return integer(cpp_int(get(a).memory.usage.load()));}));
    add("memoryPeak",native([get](A a){return integer(cpp_int(get(a).memory.peak.load()));}));
    add("thread",native([this](A a){return multitask_create(std::move(a));}));
    add("start",native([this](A a){return multitask_start(std::move(a));}));
    add("join",native([this,get](A a){auto& t=get(a);if(t.state.load()==State::Created)throw Error("multitasks: task not started");tasks->wait(t);return val();}));
    add("joinAll",native([this](A a){rescon_impl::arity(a,0);if(worker)throw Error("multitasks: nested tasks unavailable");if(tasks)tasks->join_all();return val();}));
    add("status",native([get](A a){return text(status(get(a).state.load()));}));
    add("isAlive",native([get](A a){return make_lumino_bool(get(a).state.load()==State::Running);}));
    add("result",native([get](A a){auto& t=get(a);auto st=t.state.load();if(st==State::Failed||st==State::Cancelled)throw Error("multitasks: "+t.error);if(st!=State::Done)throw Error("multitasks: result unavailable");DataCopy c;return c.copy(t.result);}));
    add("getError",native([get](A a){auto& t=get(a);auto st=t.state.load();return text((st==State::Failed||st==State::Cancelled)?t.error:"");}));
    add("stop",native([this,get](A a){auto& t=get(a);return make_lumino_bool(tasks->stop(t));}));
    add("setTimeout",native([this](A a){
        rescon_impl::arity(a,2);if(worker||!tasks)throw Error("multitasks: task table unavailable");
        auto& t=tasks->get(small(a[0]));if(t.state.load()!=State::Created)throw Error("multitasks: set timeout before start");
        auto seconds=real(a[1]);if(!isfinite(seconds)||seconds<0||seconds>86400)throw Error("multitasks: timeout must be 0..86400 seconds");
        t.timeout_seconds=seconds;return val();
    }));
    add("release",native([this,get](A a){auto& t=get(a);if(t.state.load()==State::Running)throw Error("multitasks: task still running");t.join();tasks->tasks.erase(t.id);return val();}));
    add("active",native([this](A a){rescon_impl::arity(a,0);A out;if(tasks)for(auto& [id,t]:tasks->tasks){tasks->refresh(*t);if(t->state.load()==State::Running)out.push_back(integer(id));}return arr(out);}));
    add("current",native([](A a){rescon_impl::arity(a,0);return integer(current_id);}));
    add("cpu_count",native([](A a){rescon_impl::arity(a,0);return integer(max(1u,std::thread::hardware_concurrency()));}));
    add("yield",native([](A a){rescon_impl::arity(a,0);std::this_thread::yield();return val();}));
    add("poolSize",native([this](A a){rescon_impl::arity(a,0);if(worker)throw Error("multitasks: pool information is main-only");return integer(tasks?tasks->pool.size():0);}));
    add("poolLimit",native([this](A a){rescon_impl::arity(a,0);if(worker)throw Error("multitasks: pool information is main-only");return integer(tasks?tasks->pool.limit:pool_limit());}));
    auto channel_table=[this]()->Channels&{
        if(clvs_external_native)throw Error("multitasks: native extensions are incompatible with channels");
        if(worker){if(!worker_channels)throw Error("multitasks: channel table unavailable");return *worker_channels;}
        if(!tasks)throw Error("multitasks: channel table unavailable");
        return tasks->channels;
    };
    add("channel",native([this](A a){
        rescon_impl::arity(a,1);
        if(worker||clvs_external_native)throw Error("multitasks: channel creation is main-only and requires isolated mode");
        if(!tasks)tasks=make_unique<Manager>();
        return integer(tasks->channels.create(small(a[0])));
    }));
    add("send",native([channel_table](A a){auto timeout=channel_timeout(a,2);return make_lumino_bool(channel_table().get(small(a[0]))->send(a[1],timeout));}));
    add("receive",native([channel_table](A a){auto timeout=channel_timeout(a,1);return channel_table().get(small(a[0]))->receive(timeout);}));
    add("close",native([channel_table](A a){rescon_impl::arity(a,1);return make_lumino_bool(channel_table().get(small(a[0]))->close());}));
    add("channelSize",native([channel_table](A a){rescon_impl::arity(a,1);return integer(channel_table().get(small(a[0]))->size());}));
    add("channelClosed",native([channel_table](A a){rescon_impl::arity(a,1);return make_lumino_bool(channel_table().get(small(a[0]))->is_closed());}));
    add("releaseChannel",native([channel_table](A a){rescon_impl::arity(a,1);if(worker)throw Error("multitasks: channel release is main-only");channel_table().release(small(a[0]));return val();}));

}
fs::path executable_path(const fs::path& arg){
#ifdef _WIN32
    wchar_t short_path[260]; DWORD n=GetModuleFileNameW(nullptr,short_path,260); if(n>0&&n<260)return fs::path(wstring(short_path,n)); if(n==260){vector<wchar_t> path(32768);n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));if(n>0&&n<path.size())return fs::path(wstring(path.data(),n));}
#elif defined(__linux__)
    error_code ec; auto p=fs::read_symlink("/proc/self/exe",ec); if(!ec)return p;
#elif defined(__APPLE__)
    uint32_t size=0;_NSGetExecutablePath(nullptr,&size);if(size){vector<char> buf(size);if(_NSGetExecutablePath(buf.data(),&size)==0){error_code ec;auto p=fs::canonical(buf.data(),ec);if(!ec)return p;}}
#endif
    return fs::absolute(arg);
}
// For large normal programs, compile the entire source into canonical compact
// bytecode retained in RAM. The exact same lexer is used incrementally; no
// program statement can execute until all source has compiled and validated.
static string compile_compact_memory(const string& source,bool prefer_compact=false){
    lmc::CompactWriter writer;Parser parser(source,Parser::MemoryStream{});lvm::Compiler compiler;size_t statements=0,definitions=0;
    DepthGuard guard(parse_depth,512,"Parser nesting limit exceeded");
    while(parser.p()!="<EOF>"){
        if(parser.accept(";")){parser.discard_consumed();continue;}
        int line=parser.token(parser.i).line;auto st=parser.stmt();
        // Rehydrating thousands of already optimized function/class bodies
        // merely duplicates compiler work. Prefer the normal eager object
        // representation when a large program is dominated by definitions.
        if(prefer_compact&&++statements&&(st->k()=="def"||st->k()=="class")){
            if(++definitions>=64&&definitions>statements/2)return {};
        }
        auto emit=[&](const N& node){node->line=line;auto code=compiler.statement(node);lmc::validate(code);writer.append_top(std::move(code));};
        if(st->k()=="stmt_group"){for(auto& part:st->a())emit(part);}else emit(st);
        parser.discard_consumed();
    }
    return adaptive_disk::wrap(writer.finish_top());
}
// Parse the entire source before running disk bytecode, but discard each
// statement AST and compiled instruction tree after serializing it.
static string compile_disk_image(const fs::path& path){
    auto source=readfile(path);
    try{return compile_compact_memory(source);}catch(const exception&){}
    // Exact original eager diagnostics for invalid or unsupported source.
    lmc::CompactWriter writer;
    {
        Parser parser(std::move(source));lvm::Compiler compiler;
        DepthGuard guard(parse_depth,512,"Parser nesting limit exceeded");
        while(parser.p()!="<EOF>"){
            if(parser.accept(";"))continue;
            int line=parser.token(parser.i).line;auto st=parser.stmt();
            auto emit=[&](const N& node){node->line=line;auto code=compiler.statement(node);lmc::validate(code);writer.append_top(std::move(code));};
            if(st->k()=="stmt_group"){for(auto& part:st->a())emit(part);}else emit(st);
        }
    }
    return adaptive_disk::wrap(writer.finish_top());
}
#if defined(_WIN32) && defined(LUMINO_WIDE_MAIN)
int wmain(int argc,wchar_t**argv){
#else
int main(int argc,char**argv){
#endif
    const auto main_start=chrono::steady_clock::now();(void)lumino_legacy_syntax();
    unique_ptr<adaptive_profile::Session> profile;
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8); SetConsoleCP(CP_UTF8);
#endif
    fs::path executable=executable_path(argv[0]);fs::path base=executable.parent_path();lpm_paths::installation_root()=base;code_extension::process.executable=lpm_paths::utf8(executable);try{
    vector<string>a;
#if defined(_WIN32) && defined(LUMINO_WIDE_MAIN)
    for(int i=1;i<argc;++i)a.push_back(lpm_paths::utf8(fs::path(argv[i])));
#elif defined(_WIN32)
    // MinGW narrow argv uses the active ANSI code page, not UTF-8. Recover
    // the original Unicode command line so paths such as 中文.lmno survive.
    int nwide=0;LPWSTR* wide=CommandLineToArgvW(GetCommandLineW(),&nwide);
    if(!wide)throw Error("cannot decode Windows command line");
    struct OwnedArgv {LPWSTR* p;~OwnedArgv(){LocalFree(p);}} owned{wide};
    for(int i=1;i<nwide;++i)a.push_back(lpm_paths::utf8(fs::path(wide[i])));
#else
    a.assign(argv+1,argv+argc);
#endif
if(!a.empty()&&(a[0]=="--cache-info"||a[0]=="--cache-clear"))throw Error("obsolete run option: persistent cache was removed");
bool profile_run=false,profile_json=false;
if(!a.empty()&&a[0]=="profile"){
    profile_run=true;a.erase(a.begin());
    if(!a.empty()&&a[0]=="--json"){profile_json=true;a.erase(a.begin());}
    if(a.empty())throw Error("profile requires FILE.lmno|FILE.lasm|FILE.lmc");
    const auto ext=lpm_paths::from_utf8(a[0]).extension();
    if(ext!=".lmno"&&ext!=".lasm"&&ext!=".lmc")throw Error("profile requires FILE.lmno|FILE.lasm|FILE.lmc");
}
if(!a.empty()&&a[0]=="--compile-internals"){
    if(a.size()!=2)throw Error("--compile-internals DIRECTORY");
    if(lumino_legacy_syntax())throw Error("generate internal LMC packages in modern syntax mode");
    auto output=fs::absolute(lpm_paths::from_utf8(a[1]));
    Runtime r(fs::current_path(),base);
    for(auto raw:internal_lmc::packages){
        string name(raw);auto module=r.nativeModule(name,false);
        internal_lmc::write_package(output,name,module->scope());
        cout<<"[OK] "<<name<<".lmc\n";
    }
    internal_lmc::finish(output);return 0;
}
if(!a.empty()&&(a[0]=="--compile"||a[0]=="compile")){
    if(a.size()<2)throw Error("--compile FILE.lmno|FILE.lasm [-o FILE.lmc] [--format 1|2]");
    auto src=fs::absolute(lpm_paths::from_utf8(a[1]));
    if(src.extension()!=".lmno"&&src.extension()!=".lasm")throw Error("expected .lmno or .lasm source");
    auto out=src;out.replace_extension(".lmc");
    uint32_t format=lmc::version;bool got_out=false,got_format=false;
    for(size_t j=2;j<a.size();j+=2){if(j+1>=a.size())throw Error("missing compile option value");if(a[j]=="-o"&&!got_out){out=fs::absolute(lpm_paths::from_utf8(a[j+1]));got_out=true;}else if(a[j]=="--format"&&!got_format&&(a[j+1]=="1"||a[j+1]=="2")){format=a[j+1]=="1"?1:2;got_format=true;}else throw Error("invalid compile option");}
    if(out.extension()!=".lmc")throw Error("expected .lmc output");
    if(src.extension()==".lasm"&&format!=2)throw Error("LASM requires LMC2 format");
    auto p=src.extension()==".lasm"?lmc::decode(lumino_lasm::assemble(src,false).bytes):lvm::Compiler().block(Parser(readfile(src)).seq());
    lmc::save(out,p,format);cout<<"[OK] "<<lpm_paths::utf8(out)<<"\n";return 0;
}
if(!a.empty()&&a[0]=="--inspect"){
    if(a.size()!=2)throw Error("--inspect requires FILE.lmno|FILE.lasm|FILE.lmc");
    auto path=lpm_paths::from_utf8(a[1]);uint32_t format=0;lvm::P p;
    if(path.extension()==".lmno")p=lvm::Compiler().block(Parser(readfile(path)).seq());
    else if(path.extension()==".lasm")p=lmc::decode(lumino_lasm::assemble(path,false).bytes,&format,false);
    else if(path.extension()==".lmc")p=lmc::load(path,&format,false);
    else throw Error("expected .lmno, .lasm or .lmc file");
    cout<<"Input: "<<path.extension().string()<<" ("<<fs::file_size(path)<<" bytes)\n";
    if(format)cout<<"LMC format: "<<format<<"\n";
    if(path.extension()==".lasm")cout<<"LASM line markers are instruction ordinals, not physical file lines.\n";
    lvm::inspect_bytecode(p,cout);return 0;
}
if(!a.empty()&&(a[0]=="--verify"||a[0]=="--info"||a[0]=="--disassemble")){
    if(a.size()!=2)throw Error("expected one .lmc file");
    auto path=lpm_paths::from_utf8(a[1]);if(path.extension()!=".lmc")throw Error("expected .lmc file");
    uint32_t actual=0;auto p=lmc::load(path,&actual,false);
    if(a[0]=="--disassemble")lvm::disassemble(p,cout);
    else if(a[0]=="--info")cout<<"LMC format: "<<actual<<"\nEngine: LumVM (GenVM + reconstructed OptVM)\nTop-level instructions: "<<p->ins.size()<<"\nBytes: "<<fs::file_size(path)<<"\n";
    else cout<<"LMC verified\n";
    return 0;
}
if(!a.empty()&&(a[0]=="--mdl"||a[0]=="--module"||a[0]=="-mdl")){
    if(a.size()<2)throw Error("--mdl requires MODULE [ARGS...]");
    const auto& name=a[1];
    // Match package identifiers, never interpret a module name as a path or code.
    auto letter=[](char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z');};
    if(name.empty()||name.size()>64||!letter(name.front())||!all_of(name.begin(),name.end(),[&](char c){return letter(c)||c=='_'||(c>='0'&&c<='9');}))
        throw Error("invalid module identifier: "+name);
    code_extension::set(a,2,name,"module");
    Runtime r(fs::current_path(),base);
    auto module=r.load(name);
    r.initialize(module);
    A args;args.reserve(a.size()-2);
    for(size_t i=2;i<a.size();++i)args.push_back(text(a[i]));
    auto arguments=arr(std::move(args));
    V result;
    if(module->native_path()){
        if(!module->scope()->data.count("main"))throw Error("module "+name+" has no native main entry point");
        result=r.call(r.member(module,"main"),{arguments});
    }else{
        if(!module->scope()||!module->scope()->data.count(r.pkg_binding())||!module->scope()->data.count(r.pkg_key("main")))
            throw Error("module "+name+" has no public pkgExtension main entry point");
        auto exported=r.member(module,"pkgExtension");
        result=r.call(r.member(exported,"method"),{text("main"),arr({arguments},"tuple")});
    }
    if(result->k()=="void")return 0;
    if(!result->is_integer())throw Error("module main must return VOID or an integer exit status from 0 to 255");
    auto status=asint(result);
    if(status<0||status>255)throw Error("module main exit status out of range (0 to 255)");
    return status.convert_to<int>();
}
if(!a.empty()&&a[0]=="--debug"){
    int code=0;
    try{
        if(a.size()<2)throw Error("--debug requires FILE.lmno [ARGS...]");
        fs::path path=fs::absolute(lpm_paths::from_utf8(a[1]));
        if(path.extension()!=".lmno")throw Error("expected .lmno file");
        code_extension::set(a,2,lpm_paths::utf8(path),"debug");
        auto program=lvm::Compiler().block(Parser(readfile(path)).seq());
        Runtime r(path.parent_path(),base,false);
        lumino_debug::Session session(r.root);set<const lvm::Code*> visited;session.collect(program,visited);
        lumino_debug::SessionGuard guard(session);
        lumino_debug::emit("{\"event\":\"ready\",\"version\":1}");
        try{session.commands();r.execute_statement(program,r.root);}catch(const lumino_debug::Terminate&){if(r.tasks)for(auto& [id,t]:r.tasks->tasks)r.tasks->stop(*t);throw;}
    }catch(const lumino_debug::Terminate&){code=0;}
    catch(const Exit& e){code=e.code;}
    catch(const Jump& e){cerr<<"LuminoError: invalid "<<e.k<<" target "<<e.target<<'\n';code=1;}
    catch(const exception& e){cerr<<"LuminoError: "<<runtime_error_text(e)<<'\n';code=1;}
    catch(...){cerr<<"LuminoError: debugger execution failed\n";code=1;}
    lumino_debug::emit("{\"event\":\"exited\",\"code\":"+to_string(code)+"}");return code;
}if(a.empty()){Runtime r(fs::current_path(),base);cout<<"Lumino 2.6.5-alpha21 — full LumVM console\nCopyright (c) 2026 JJCookieLabs\nLicensed under the Apache License, Version 2.0 (Apache-2.0)\nhttps://www.apache.org/licenses/LICENSE-2.0\n\nType exit() or quit() to exit.\n";string line,buf;while(true){cout<<(buf.empty()?">>> ":"... ")<<flush;if(!getline(cin,line))break;if(buf.empty()&&line=="quit()")break;buf+=line+"\n";try{auto t=Parser(buf).seq();buf.clear();for(auto&st:t->a()){if(st->k()=="expr"){auto v=r.execute(lvm::Compiler().expression(st->a()[0]),r.root);if(v->k()!="void")cout<<show(v)<<'\n';}else r.execute(lvm::Compiler().statement(st),r.root);}}catch(Incomplete&){continue;}catch(Exit&e){return e.code;}catch(Jump&){cerr<<"LuminoError: invalid control flow\n";buf.clear();}catch(exception&e){cerr<<"LuminoError: "<<runtime_error_text(e)<<'\n';buf.clear();}}return 0;}if(a[0]=="--benchmark"){
    if(a.size()!=1)throw Error("--benchmark takes no arguments");
    Runtime r(fs::current_path(),base);
    auto ready=chrono::steady_clock::now();
    auto code=Parser(R"LMBENCH(addm //Console//
addm //rescon//
Console.init()
rescon.init()
var baseline:(int)=rescon.memory()
var start:(float)=rescon.elapsed()
addm //math//
math.init()
var module_ms:(float)=(rescon.elapsed()-start)*1000
var n:(int)=100000
var total:(int)=0
start=rescon.elapsed()
for(i:(int)=0,i<n,i++):{total+=i}
var loop_seconds:(float)=rescon.elapsed()-start
assert(total==4999950000)
addm //smanip//
smanip.init()
var sample:(string)="  Lumino Resource Control  "
var result:(string)=""
start=rescon.elapsed()
for(j:(int)=0,j<10000,j++):{result=sample.smanip.trim().smanip.upper()}
var string_seconds:(float)=rescon.elapsed()-start
assert(result=="LUMINO RESOURCE CONTROL")
Console.print("LUMINO BENCHMARK\n")
Console.print("Loop iterations/s: ",n/loop_seconds,"\n")
Console.print("String transformations/s: ",10000/string_seconds,"\n")
Console.print("Baseline RAM (bytes): ",baseline,"\n")
Console.print("Peak RAM (bytes): ",rescon.memory_peak(),"\n")
Console.print("Math import + init (ms): ",module_ms,"\n")
Console.print("Runtime elapsed (s): ",rescon.elapsed(),"\n")
Console.print("CPU time (s): ",rescon.cpu_time(),"\n")
)LMBENCH").seq();
    auto parsed=chrono::steady_clock::now();
    cout<<"Engine initialization since main (ms): "<<chrono::duration<double,milli>(ready-main_start).count()<<"\n";
    cout<<"Benchmark lex + parse (ms): "<<chrono::duration<double,milli>(parsed-ready).count()<<"\n";
    r.run(std::move(code),r.root);cout<<"VM loops executed: "<<r.vm_loops<<"\nGenVM loops: "<<r.lvm_generic_loops<<"\nGenVM instructions: "<<r.lvm_instructions<<"\n";return 0;
}if(a[0]=="--version"||a[0]=="-V"){cout<<"Lumino 2.6.5-alpha21 (LumVM + CLVS + LAVS + LVCS, native C++23)\n";return 0;}if((a[0]=="--lumvm-opcodes"||a[0]=="--lvm-opcodes")){cout<<"GenVM:\n";for(unsigned i=0;i<=static_cast<unsigned>(lvm::Op::ImportDefault);++i)cout<<lvm::opname(static_cast<lvm::Op>(i))<<" ";cout<<"\nTypVM:\n";cout<<"Move Add Sub Mul Less LessEq Greater GreaterEq Eq Ne Jump Halt\nStrMove StrConcat StrClear StrAppendInt StrAppendFloat StrAppendBool StrTrim StrLTrim StrRTrim StrUpper StrLower StrCapitalize StrSwapcase StrReplace StrFind StrRFind\nFloatMove FloatAdd FloatSub FloatMul FloatDiv IntToFloat FloatLess FloatLessEq FloatGreater FloatGreaterEq FloatEq FloatNe\nBoolMove BoolNot BoolFalseJump BoolTrueJump Mod FloorDiv BitAnd BitOr BitXor AddJump ListGetInt ListAppendInt ListSetInt DictGetInt DictSetInt MathUnary PointerGetInt PointerSetInt\n";return 0;}if((a[0]=="--lumvm-disassemble"||a[0]=="--lvm-disassemble")){
    if(a.size()!=2)throw Error("--lumvm-disassemble requires FILE.lmno");
    auto path=lpm_paths::from_utf8(a[1]);auto p=path.extension()==".lmc"?lmc::load(path):path.extension()==".lasm"?lmc::decode(lumino_lasm::assemble(path,false).bytes):lvm::Compiler().block(Parser(readfile(path)).seq());
    lvm::disassemble(p,cout);return 0;
}if(a[0]=="--help"||a[0]=="-h"){cout<<"lumino [run] FILE.lmno|FILE.lasm|FILE.lmc [--disk-cache|--progressive-run] [--low-memory] [--stack-trace] [--] [ARGS...]\nlumino profile [--json] FILE.lmno|FILE.lasm|FILE.lmc [run options] [--] [ARGS...]\nlumino check FILE.lmno|FILE.lasm|FILE.lmc\nlumino --compile FILE.lmno|FILE.lasm [-o FILE.lmc] [--format 1|2]\nlumino --compile-internals DIRECTORY\nlumino --info|--verify|--disassemble FILE.lmc\nlumino --inspect FILE.lmno|FILE.lasm|FILE.lmc\nlumino --mdl MODULE [ARGS...] (alias --module)\nlumino new PROJECT | docs | --version | --benchmark | --lumvm-opcodes | --lumvm-disassemble FILE.lmno\nLarge .lmno sources (128 KiB or more; 64 KiB with --low-memory) automatically use temporary mapped bytecode in ./#lumcache# when available.\nNo arguments: interactive console.\n";return 0;}if(a[0]=="docs"){auto p=base/"LANGUAGE.md";if(!fs::exists(p))p=base.parent_path()/"LANGUAGE.md";cout<<readfile(p);return 0;}if(a[0]=="new"){if(a.size()!=2||fs::exists(a[1]))throw Error("new requires a nonexistent directory");fs::create_directories(a[1]);ofstream f(fs::path(a[1])/"main.lmno");f<<"addm //Console//\nConsole.init()\nConsole.print(\"Hello World!\\n\")\n";return 0;}bool checkonly=a[0]=="check"||a[0]=="--check";if(a[0]=="run"||checkonly)a.erase(a.begin());
if(a.empty())throw Error("expected source or bytecode file");
fs::path path=fs::absolute(lpm_paths::from_utf8(a[0]));bool compiled=path.extension()==".lmc";bool assembly=path.extension()==".lasm";
if(!compiled&&!assembly&&path.extension()!=".lmno")throw Error("expected .lmno, .lasm or .lmc file");
bool disk_run=false,progressive_run=false,low_memory=false;
size_t arg=1;for(;arg<a.size();++arg){
    if(a[arg]=="--"){++arg;break;}
    if(a[arg]=="--disk-cache"){if(disk_run)throw Error("duplicate --disk-cache");disk_run=true;}
    else if(a[arg]=="--progressive-run"){if(progressive_run)throw Error("duplicate --progressive-run");progressive_run=true;}
    else if(a[arg]=="--cache-run"||a[arg]=="--cached-run"||a[arg]=="--disk-run"||a[arg]=="--instant-run"||a[arg]=="--incremental-run"||a[arg]=="--lazy-run"||a[arg]=="--profile"||a[arg]=="--profile-json"||a[arg]=="--cache-info"||a[arg]=="--cache-clear")throw Error("obsolete run option: use --disk-cache, --progressive-run or --low-memory; profiling is available via lumino profile [--json] FILE");
    else if(a[arg]=="--low-memory"){if(low_memory)throw Error("duplicate --low-memory");low_memory=true;}
    else if(a[arg]=="--stack-trace"){if(diagnostics_stack::enabled)throw Error("duplicate --stack-trace");diagnostics_stack::enabled=true;}
    else break;
}
if(disk_run&&progressive_run)throw Error("disk and progressive run strategies are mutually exclusive");
if((disk_run||progressive_run)&&(compiled||assembly||checkonly))throw Error("adaptive run requires running .lmno source");
code_extension::set(a,arg,lpm_paths::utf8(path),compiled?"bytecode":assembly?"assembly":"source");
if(low_memory&&checkonly)throw Error("--low-memory requires running a program");
adaptive_low_memory_enabled=low_memory;
if(low_memory)lvs_gc_threshold=768;
if(diagnostics_stack::enabled&&checkonly)throw Error("--stack-trace requires running a program");
if(profile_run)profile=make_unique<adaptive_profile::Session>(main_start,progressive_run?"progressive":disk_run?"disk":compiled?"bytecode":"normal",profile_json);
if(progressive_run){
    auto start=chrono::steady_clock::now();Parser parser(path,Parser::Streaming{});
    Runtime r(path.parent_path(),base);if(profile)profile->runtime_init_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
    struct Stats{
        adaptive_profile::Session* profile;Runtime& r;
        ~Stats(){if(profile)profile->collect(r,true);}
    } stats{profile.get(),r};
    while(true){
        auto parse_start=chrono::steady_clock::now();
        if(parser.p()=="<EOF>")break;
        if(parser.accept(";")){parser.discard_consumed();continue;}
        int line=parser.token(parser.i).line;N st;{DepthGuard guard(parse_depth,512,"Parser nesting limit exceeded");st=parser.stmt();}
        vector<N> statements;
        if(st->k()=="stmt_group")statements=std::move(st->a());else statements.push_back(std::move(st));
        parser.discard_consumed();
        if(profile)profile->compile_ms+=adaptive_profile::ms(chrono::steady_clock::now()-parse_start);
        for(auto& node:statements){
            auto begin=chrono::steady_clock::now();node->line=line;auto code=lvm::Compiler().statement(node);node.reset();
            if(profile){profile->compile_ms+=adaptive_profile::ms(chrono::steady_clock::now()-begin);++profile->streamed_statements;profile->peak_statement_instructions=max<uint64_t>(profile->peak_statement_instructions,code->ins.size());}
            begin=chrono::steady_clock::now();r.execute_statement(code,r.root);gc_maybe();
            if(profile)profile->execution_ms+=adaptive_profile::ms(chrono::steady_clock::now()-begin);
        }
    }
    return 0;
}
if(disk_run){
    auto start=chrono::steady_clock::now();
    adaptive_disk::MappedFile mapped;{auto bytes=compile_disk_image(path);if(profile)profile->bytecode_bytes=bytes.size();mapped.open(bytes);}
    adaptive_disk::Stream stream(mapped.view());
    if(profile)profile->compile_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
    start=chrono::steady_clock::now();Runtime r(path.parent_path(),base);
    if(profile)profile->runtime_init_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
    adaptive_profile::RuntimeTrace trace(profile.get(),r);
    while(auto statement=stream.next()){if(adaptive_low_memory_enabled)stream.release_consumed_pages(mapped);if(profile){++profile->streamed_statements;profile->peak_statement_instructions=max<uint64_t>(profile->peak_statement_instructions,statement->ins.size());}r.execute_statement(statement,r.root);gc_maybe();}return 0;
}
if(compiled||assembly){
    auto start=chrono::steady_clock::now();
    if(assembly){
        auto image=lumino_lasm::assemble(path,true);
        if(!image.native){
            if(checkonly){cout<<"LASM parsed\n";return 0;}
            if(profile_run||low_memory||arg<a.size())throw Error("legacy LASM does not support profiling, low-memory or program arguments");
            if(diagnostics_stack::enabled)throw Error("legacy LASM does not support stack traces");
            return lumino_lasm::run_legacy(path,image.bytes);
        }
        auto p=lmc::decode(image.bytes);if(checkonly){cout<<"LASM verified\n";return 0;}
        if(profile){profile->compile_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);profile->bytecode_bytes=image.bytes.size();}
        string().swap(image.bytes);
        start=chrono::steady_clock::now();Runtime r(path.parent_path(),base);
        if(profile)profile->runtime_init_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
        adaptive_profile::RuntimeTrace trace(profile.get(),r);r.execute_statement(p,r.root);gc_maybe();return 0;
    }
    auto p=lmc::load(path);if(checkonly){cout<<"LMC verified\n";return 0;}
    if(profile){profile->compile_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);error_code ec;auto bytes=fs::file_size(path,ec);if(!ec)profile->bytecode_bytes=bytes;}
    start=chrono::steady_clock::now();Runtime r(path.parent_path(),base);
    if(profile)profile->runtime_init_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
    adaptive_profile::RuntimeTrace trace(profile.get(),r);r.execute_statement(p,r.root);gc_maybe();return 0;
}
// Normal mode compiles eagerly. Medium source uses compact RAM bytecode;
// large source automatically maps the same canonical image into a private
// temporary file. Only preparation errors may fall back to RAM. No code
// executes until compilation is complete, and runtime failures never retry.
if(!checkonly){
    error_code ec;const auto bytes=fs::file_size(path,ec);
    if(!ec&&bytes>=64*1024){
        auto start=chrono::steady_clock::now();auto source=readfile(path);string image;
        const bool auto_disk=low_memory||source.size()>=128*1024;
        try{image=compile_compact_memory(source,!auto_disk);}catch(const exception&){
            // Some compact format limits can be stricter than source syntax.
            // Compile using the full ordinary implementation before running.
        }
        if(!image.empty()){
            string().swap(source);const auto image_size=image.size();
            unique_ptr<adaptive_disk::MappedFile> mapped;
            if(auto_disk){
                try{mapped=make_unique<adaptive_disk::MappedFile>();mapped->open(image,true);}
                catch(const exception&){mapped.reset();} // unavailable disk: preserve the RAM execution path
                if(mapped)string().swap(image);
            }
            adaptive_disk::Stream stream(mapped?mapped->view():string_view(image));
            if(profile){profile->compile_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);profile->bytecode_bytes=image_size;
                profile->mode=mapped?"disk":"normal";profile->storage=mapped?"mapped-disk":"compact-memory";}
            start=chrono::steady_clock::now();Runtime r(path.parent_path(),base);if(profile)profile->runtime_init_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
            adaptive_profile::RuntimeTrace trace(profile.get(),r);
            while(auto statement=stream.next()){
                if(mapped)stream.release_consumed_pages(*mapped);
                if(mapped&&profile){++profile->streamed_statements;profile->peak_statement_instructions=max<uint64_t>(profile->peak_statement_instructions,statement->ins.size());}
                r.execute_statement(statement,r.root);gc_maybe();
            }return 0;
        }
        // Reuse the exact source snapshot, rather than reopening a possibly
        // changed file, when the compact compiler could not handle it.
        auto p=compile_ordinary_source(std::move(source));
        if(profile){profile->compile_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);profile->measure_bytecode(p);}
        start=chrono::steady_clock::now();Runtime r(path.parent_path(),base);if(profile)profile->runtime_init_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
        adaptive_profile::RuntimeTrace trace(profile.get(),r);r.execute_statement(p,r.root);gc_maybe();return 0;
    }
}
if(profile){
    auto start=chrono::steady_clock::now();auto p=compile_ordinary_source(readfile(path));
    profile->compile_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
    start=chrono::steady_clock::now();Runtime r(path.parent_path(),base);
    profile->runtime_init_ms=adaptive_profile::ms(chrono::steady_clock::now()-start);
    profile->measure_bytecode(p);adaptive_profile::RuntimeTrace trace(profile.get(),r);r.execute_statement(p,r.root);gc_maybe();return 0;
}
auto p=compile_ordinary_source(readfile(path));if(checkonly){cout<<"Syntax OK\n";return 0;}
Runtime r(path.parent_path(),base);r.execute_statement(p,r.root);gc_maybe();return 0;}catch(Exit&e){if(profile)profile->exit_code=e.code;return e.code;}catch(Jump&j){cerr<<"LuminoError: invalid "<<j.k<<" target "<<j.target<<'\n';}catch(exception&e){cerr<<"LuminoError: "<<runtime_error_text(e)<<'\n';}if(profile)profile->exit_code=1;return 1;}


