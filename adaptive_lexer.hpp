#pragma once
#include <deque>
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <array>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif
// Streaming lexer uses the same canonical lex() for token validation and
// classification. Only one lexical atom is buffered at a time; the Parser
// owns the tokens for its current statement and grammar lookahead.
class AdaptiveLexer {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    // libc++ filebuf may use fread(), which attempts to fill its entire
    // buffer even on a FIFO. read() returns the bytes currently available,
    // so an interactive producer need not close before we can execute.
    struct SourceInput {
        int fd=-1;array<unsigned char,4096> bytes{};size_t pos=0,end=0;
        explicit SourceInput(const fs::path& path):fd(::open(path.c_str(),O_RDONLY|O_CLOEXEC)){
            if(fd<0)throw Error("cannot open "+lpm_paths::utf8(path));
        }
        ~SourceInput(){if(fd>=0)::close(fd);}
        SourceInput(const SourceInput&)=delete;SourceInput& operator=(const SourceInput&)=delete;
        int get(){
            if(pos==end){ssize_t n;do{n=::read(fd,bytes.data(),bytes.size());}while(n<0&&errno==EINTR);
                if(n<0)throw Error("instant-run: source read failed");if(n==0)return -1;pos=0;end=static_cast<size_t>(n);}
            return bytes[pos++];
        }
    } input;
#else
    ifstream input;
#endif
    deque<unsigned char> pending;
    int line=1;size_t column=1;
    int peek(size_t n=0){
        while(pending.size()<=n){
            auto c=input.get();if(c==char_traits<char>::eof()){
#if defined(_WIN32) || defined(__EMSCRIPTEN__)
                if(input.bad())throw Error("instant-run: source read failed");
#endif
                return -1;
            }pending.push_back(static_cast<unsigned char>(c));
        }
        return pending[n];
    }
    char consume(){
        int v=peek();if(v<0)throw Incomplete("instant-run: unexpected end of input");
        pending.pop_front();if(v=='\n'){++line;column=1;}else ++column;return char(v);
    }
    static bool is_ident(int c){return c>=0&&identc(char(c));}
    static bool is_digit(int c){return c>=0&&isdigit(static_cast<unsigned char>(c));}
    void quoted_atom(string& raw,int delimiter){
        raw+=consume();
        while(peek()>=0&&peek()!=delimiter){
            if(peek()=='\\'){raw+=consume();if(peek()>=0)raw+=consume();}
            else raw+=consume();
        }
        if(peek()==delimiter)raw+=consume();
    }
public:
    explicit AdaptiveLexer(const fs::path& path)
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
        :input(path){
#else
        :input(path,ios::binary){
        if(!input)throw Error("cannot open "+lpm_paths::utf8(path));
#endif
        // readfile() strips the UTF-8 BOM; do the same without shifting coordinates.
        if(peek()==0xef&&peek(1)==0xbb&&peek(2)==0xbf){pending.pop_front();pending.pop_front();pending.pop_front();}
    }
    Tok next(){
        for(;;){
            while(peek()>=0&&isspace(static_cast<unsigned char>(peek())))consume();
            if(peek()!='^')break;
            int start=line;size_t col=column;consume();
            while(peek()>=0&&peek()!='^')consume();
            if(peek()<0)throw Incomplete(syntax_location("unterminated comment",start,col,1));consume();
        }
        int start=line;size_t col=column;int c=peek();if(c<0)return {"<EOF>","eof",line,column};
        string raw;
        auto get=[&](){raw+=consume();};
        if(c=='"'||c=='\'')quoted_atom(raw,c);
        else if((c=='/'&&peek(1)=='/')||(c=='#'&&peek(1)=='[')){
            bool group=c=='#';get();get();int a=group?']':'/',b=group?'#':'/';
            while(peek()>=0&&(peek()!=a||peek(1)!=b)){
                if(!is_ident(peek())&&!isspace(static_cast<unsigned char>(peek()))&&peek()!=','&&(group?peek()!='.':peek()!=':'))
                    throw Error(syntax_location("invalid module list character",line,column,1));
                get();
            }
            if(peek()==a&&peek(1)==b){get();get();}
        }else if(c=='#'&&peek(1)=='"'){
            get();quoted_atom(raw,'"');if(peek()=='#')get();
        }else if(c=='#'){
            get();while(is_ident(peek()))get();if(peek()=='#')get();
        }else if(ident0(char(c))){
            while(is_ident(peek()))get();
        }else if(is_digit(c)){
            while(is_digit(peek()))get();
            if(peek()=='.'&&is_digit(peek(1))){get();while(is_digit(peek()))get();}
            if(peek()=='e'||peek()=='E'){get();if(peek()=='+'||peek()=='-')get();while(is_digit(peek()))get();}
        }else{
            get();int d=peek();string pair=raw;if(d>=0)pair+=char(d);
            static const set<string> ops={"==","!=","<=",">=","**","/%","++","--","+=","-=","*=","/=","%="};
            if(ops.count(pair))get();
            else if(c>=128)while(peek()>=0&&(static_cast<unsigned char>(peek())&0xc0)==0x80)get();
        }
        auto tokens=lex(raw,start,col); // canonical errors and exact token kinds
        if(tokens.size()!=2||tokens.front().k=="eof")throw Error(syntax_location("invalid streaming token",start,col,raw.size()));
        return std::move(tokens.front());
    }
};
