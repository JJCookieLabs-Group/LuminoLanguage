#pragma once
#ifndef _WIN32
#include <unistd.h>
#endif
#include <cstdio>
#include <locale>
namespace console_impl {
// Caller holds the same mutex used by legacy cprint, including in workers.
inline string color_state="\x1b[0m";
inline size_t columns=0;
inline bool terminal(){
    static const bool result=[](){
#ifdef _WIN32
        auto h=GetStdHandle(STD_OUTPUT_HANDLE);DWORD mode=0;
        return h!=INVALID_HANDLE_VALUE&&GetConsoleMode(h,&mode)&&SetConsoleMode(h,mode|ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
        return ::isatty(fileno(stdout))!=0;
#endif
    }();return result;
}
inline void write(const string& s){
    cout<<s;
    for(unsigned char c:s){
        if(c=='\n'||c=='\r')columns=0;
        else if(c=='\b'){if(columns)--columns;}
        else if(c=='\t')columns+=8-columns%8;
        else if(c>=32&&(c&0xc0)!=0x80)++columns;
    }
    cout.flush();
}
inline string joined(const A& a){string s;for(auto& x:a)s+=show(x);return s;}
inline int channel(const V& v){if(!v->is_integer())throw Error("Console.color: RGB channels must be integers");auto n=small(v);if(n<0||n>255)throw Error("Console.color: RGB channel out of range");return static_cast<int>(n);}
inline string color(const V& v){
    if(v->type_id==LVSId::Tuple||v->type_id==LVSId::List){
        auto a=clvs_sequence(v);if(a.size()!=3)throw Error("Console.color: RGB needs three channels");
        return "\x1b[38;2;"+to_string(channel(a[0]))+";"+to_string(channel(a[1]))+";"+to_string(channel(a[2]))+"m";
    }
    const string n=stringval(v);
    static const map<string,string> colors={{"black","30"},{"red","31"},{"green","32"},{"yellow","33"},{"blue","34"},{"magenta","35"},{"cyan","36"},{"white","97"},{"gray","90"},{"grey","90"},{"purple","95"},{"orange","38;2;255;140;0"},{"default","0"}};
    auto it=colors.find(n);if(it==colors.end())throw Error("Console.color: unknown color "+n);
    return "\x1b["+it->second+"m";
}
inline string formatted(const A& a){
    if(a.empty())throw Error("Console.printf: expected format string");
    const auto fmt=stringval(a[0]);string out;size_t arg=1;
    for(size_t i=0;i<fmt.size();++i){
        if(fmt[i]!='%'){out+=fmt[i];continue;}
        if(++i==fmt.size())throw Error("Console.printf: incomplete format");
        if(fmt[i]=='%'){out+='%';continue;}
        bool left=false,zero=false,plus=false;
        while(i<fmt.size()&&(fmt[i]=='-'||fmt[i]=='0'||fmt[i]=='+')){
            left|=fmt[i]=='-';zero|=fmt[i]=='0';plus|=fmt[i]=='+';++i;
        }
        auto digits=[&](){int n=0;while(i<fmt.size()&&fmt[i]>='0'&&fmt[i]<='9'){
            n=n*10+(fmt[i++]-'0');if(n>10000)throw Error("Console.printf: field too large");
        }return n;};
        int width=digits(),precision=-1;
        if(i<fmt.size()&&fmt[i]=='.'){++i;precision=digits();}
        if(i==fmt.size()||arg>=a.size())throw Error("Console.printf: missing format or argument");
        char spec=fmt[i];auto v=a[arg++];string field;
        if(spec=='s'){field=show(v);if(precision>=0){size_t p=0;for(int j=0;j<precision&&p<field.size();++j){++p;while(p<field.size()&&CLVSStringIndex::continuation(field[p]))++p;}field.resize(p);}}
        else if(spec=='c'){field=stringval(v);if(string_group_count(field)!=1)throw Error("Console.printf: %c expects a character");}
        else if(spec=='b'){if(v->type_id!=LVSId::Bool)throw Error("Console.printf: %b expects bool");field=show(v);}
        else if(spec=='d'||spec=='i'||spec=='x'||spec=='X'){
            if(!v->is_integer())throw Error("Console.printf: integer expected");
            auto n=v->i();bool neg=n<0;if(neg)n=-n;ostringstream stream;stream.imbue(locale::classic());
            if(spec=='x'||spec=='X')stream<<hex;if(spec=='X')stream<<uppercase;stream<<n;
            field=stream.str();if(precision>=0&&size_t(precision)>field.size())field.insert(0,precision-field.size(),'0');
            if(neg)field.insert(0,"-");else if(plus)field.insert(0,"+");
        }else if(spec=='f'||spec=='e'||spec=='g'){
            if(!numeric(v))throw Error("Console.printf: number expected");ostringstream stream;stream.imbue(locale::classic());
            if(spec=='f')stream<<fixed;else if(spec=='e')stream<<scientific;else stream<<defaultfloat;
            if(plus)stream<<showpos;stream<<setprecision(precision<0?6:precision)<<real(v);field=stream.str();
        }else throw Error("Console.printf: unsupported format");
        size_t count=string_group_count(field);
        if(size_t(width)>count){size_t pad=width-count;if(left)field.append(pad,' ');else if(zero){size_t sign=!field.empty()&&(field[0]=='-'||field[0]=='+');field.insert(sign,pad,'0');}else field.insert(0,pad,' ');}
        out+=field;
    }
    if(arg!=a.size())throw Error("Console.printf: too many arguments");return out;
}
inline void install(const function<void(string,V)>& add){
    add("print",native([](A a){auto s=joined(a);lock_guard<mutex> lock(multitasks_impl::console_mutex);write(s);return val();}));
    add("println",native([](A a){auto s=joined(a)+"\n";lock_guard<mutex> lock(multitasks_impl::console_mutex);write(s);return val();}));
    add("printf",native([](A a){auto s=formatted(a);lock_guard<mutex> lock(multitasks_impl::console_mutex);write(s);return val();}));
    add("scan",native([](A){throw Error("Console.scan requires a direct variable argument");return val();}));
    add("question",native([](A a){
        if(a.size()>1)throw Error("Console.question: expected zero or one argument");
        lumino_debug::reject_input();if(multitasks_impl::worker)throw Error("multitasks: console input not available in workers");
        {lock_guard<mutex> lock(multitasks_impl::console_mutex);if(!a.empty())write(show(a[0]));}
        string s;if(!getline(cin,s))throw Error("end of input");return text(s);
    }));
    add("clear",native([](A a){if(!a.empty())throw Error("Console.clear: no arguments");lock_guard<mutex> lock(multitasks_impl::console_mutex);if(terminal())cout<<"\x1b[2J\x1b[H"<<flush;columns=0;return val();}));
    add("color",native([](A a){if(a.size()!=1)throw Error("Console.color: one argument");auto c=color(a[0]);lock_guard<mutex> lock(multitasks_impl::console_mutex);color_state=c;if(terminal())cout<<c<<flush;return val();}));
    add("colorReset",native([](A a){if(!a.empty())throw Error("Console.colorReset: no arguments");lock_guard<mutex> lock(multitasks_impl::console_mutex);color_state="\x1b[0m";if(terminal())cout<<color_state<<flush;return val();}));
    add("delete",native([](A a){
        if(a.size()!=1||!a[0]->is_integer())throw Error("Console.delete: expected integer count");auto n=small(a[0]);if(n<0)throw Error("Console.delete: negative count");
        lock_guard<mutex> lock(multitasks_impl::console_mutex);size_t count=min(columns,static_cast<size_t>(n));if(count&&terminal()){cout<<"\x1b["<<count<<"D\x1b["<<count<<"X"<<flush;columns-=count;}return val();
    }));
    add("lumino",native([](A a){
        if(!a.empty())throw Error("Console.lumino: no arguments");
        static const char* lines[]={
"              #",
"              ###",
"          ########",
"      ###########     #",
"   ############     ###",
"  ##########     #######",
"  #######     ##########",
"   #####    ##########",
"     ###   #######",
"       #   ####",
"            #",
"",
"       L U M I N O"};
        lock_guard<mutex> lock(multitasks_impl::console_mutex);bool ansi=terminal();
        for(size_t i=0;i<13;++i){if(ansi)cout<<(i<4?"\x1b[38;2;255;225;53m":i<8?"\x1b[38;2;255;176;0m":"\x1b[38;2;255;121;0m");write(string(lines[i])+"\n");}
        if(ansi)cout<<color_state<<flush;return val();
    }));
}
}
