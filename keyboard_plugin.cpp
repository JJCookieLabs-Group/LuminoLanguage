#include "native_module.hpp"
#include <chrono>
#include <mutex>
#include <optional>
#include <map>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace kb {
using Clock = std::chrono::steady_clock;
static std::mutex input_mutex;

struct Deadline {
    bool infinite;
    Clock::time_point end;
    explicit Deadline(int ms):infinite(ms<0),end(Clock::now()+std::chrono::milliseconds(ms<0?0:ms)){}
    int remaining() const {
        if(infinite)return -1;
        auto d=std::chrono::ceil<std::chrono::milliseconds>(end-Clock::now()).count();
        return d>0?static_cast<int>(d):0;
    }
};
static std::string utf8(unsigned cp) {
    if(cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return "\xef\xbf\xbd";
    std::string s;
    if(cp<0x80)s+=char(cp);
    else if(cp<0x800){s+=char(0xc0|(cp>>6));s+=char(0x80|(cp&63));}
    else if(cp<0x10000){s+=char(0xe0|(cp>>12));s+=char(0x80|((cp>>6)&63));s+=char(0x80|(cp&63));}
    else {s+=char(0xf0|(cp>>18));s+=char(0x80|((cp>>12)&63));s+=char(0x80|((cp>>6)&63));s+=char(0x80|(cp&63));}
    return s;
}
static std::string character(unsigned c) {
    if(c==13||c==10)return "ENTER";
    if(c==8||c==127)return "BACKSPACE";
    if(c==9)return "TAB";
    if(c==27)return "ESC";
    if(c==0)return "CTRL+SPACE";
    if(c>=1&&c<=26)return "CTRL+"+std::string(1,char('A'+c-1));
    if(c<32)return "UNKNOWN";
    return utf8(c);
}
#ifdef _WIN32
static HANDLE handle(){return GetStdHandle(STD_INPUT_HANDLE);}
static bool available(){DWORD m;auto h=handle();return h&&h!=INVALID_HANDLE_VALUE&&GetConsoleMode(h,&m);}
struct InputMode {
    HANDLE h;DWORD old;
    explicit InputMode(HANDLE input):h(input) {
        if(!GetConsoleMode(h,&old))throw Error("keyboard: interactive console required");
        DWORD mode=(old|ENABLE_EXTENDED_FLAGS)&~(ENABLE_LINE_INPUT|ENABLE_ECHO_INPUT|ENABLE_PROCESSED_INPUT|ENABLE_QUICK_EDIT_MODE|ENABLE_VIRTUAL_TERMINAL_INPUT);
        if(!SetConsoleMode(h,mode))throw Error("keyboard: cannot configure console");
    }
    ~InputMode(){SetConsoleMode(h,old);}
};
static std::string special(WORD vk) {
    switch(vk){
    case VK_UP:return "UP";case VK_DOWN:return "DOWN";case VK_LEFT:return "LEFT";case VK_RIGHT:return "RIGHT";
    case VK_HOME:return "HOME";case VK_END:return "END";case VK_PRIOR:return "PAGEUP";case VK_NEXT:return "PAGEDOWN";
    case VK_INSERT:return "INSERT";case VK_DELETE:return "DELETE";case VK_ESCAPE:return "ESC";
    case VK_BACK:return "BACKSPACE";case VK_RETURN:return "ENTER";case VK_TAB:return "TAB";
    }
    if(vk>=VK_F1&&vk<=VK_F12)return "F"+std::to_string(vk-VK_F1+1);
    return "";
}
static std::string read_key(int ms) {
    static std::string repeat;static unsigned repeats=0;static unsigned high=0;
    if(!available())throw Error("keyboard: interactive console required");
    if(repeats){--repeats;return repeat;}
    auto h=handle();InputMode mode(h);Deadline deadline(ms);
    while(true){
        int left=deadline.remaining();
        DWORD result=WaitForSingleObject(h,left<0?INFINITE:static_cast<DWORD>(left));
        if(result==WAIT_TIMEOUT)return "";
        if(result!=WAIT_OBJECT_0)throw Error("keyboard: console wait failed");
        INPUT_RECORD event{};DWORD count=0;
        if(!ReadConsoleInputW(h,&event,1,&count))throw Error("keyboard: console read failed");
        if(!count||event.EventType!=KEY_EVENT||!event.Event.KeyEvent.bKeyDown){
            if(ms>=0&&deadline.remaining()==0)return "";
            continue;
        }
        const auto& key=event.Event.KeyEvent;
        unsigned cp=key.uChar.UnicodeChar;
        std::string s=special(key.wVirtualKeyCode);
        if(s.empty()){
            if(cp>=0xd800&&cp<=0xdbff){high=cp;continue;}
            if(cp>=0xdc00&&cp<=0xdfff){cp=high?0x10000+((high-0xd800)<<10)+(cp-0xdc00):0xfffd;high=0;}
            else if(cp)high=0;
            if(cp)s=character(cp);
            else if((key.dwControlKeyState&(LEFT_CTRL_PRESSED|RIGHT_CTRL_PRESSED))&&key.wVirtualKeyCode==VK_SPACE)s="CTRL+SPACE";
        }else high=0;
        if(s.empty()){if(ms>=0&&deadline.remaining()==0)return "";continue;}
        repeat=s;repeats=key.wRepeatCount>0?key.wRepeatCount-1:0;return s;
    }
}
#else
static bool available(){
    if(!isatty(STDIN_FILENO))return false;
    auto group=tcgetpgrp(STDIN_FILENO);
    return group<0||group==getpgrp();
}
struct InputMode {
    termios old{};
    InputMode(){
        if(!available()||tcgetattr(STDIN_FILENO,&old)!=0)throw Error("keyboard: interactive terminal required");
        auto mode=old;
        mode.c_lflag &= ~(ICANON|ECHO|ISIG|IEXTEN);
        mode.c_iflag &= ~(ICRNL|INLCR|IGNCR|IXON|ISTRIP);
        mode.c_cc[VMIN]=1;mode.c_cc[VTIME]=0;
        if(tcsetattr(STDIN_FILENO,TCSANOW,&mode)!=0)throw Error("keyboard: cannot configure terminal");
    }
    ~InputMode(){while(tcsetattr(STDIN_FILENO,TCSANOW,&old)!=0&&errno==EINTR){}}
};
static std::optional<unsigned> byte(Deadline& d){
    for(;;){
        pollfd p{STDIN_FILENO,POLLIN,0};int r=poll(&p,1,d.remaining());
        if(r==0)return {};
        if(r<0){if(errno==EINTR)continue;throw Error("keyboard: terminal poll failed");}
        if(!(p.revents&POLLIN))throw Error("keyboard: terminal closed");
        unsigned char c;auto n=::read(STDIN_FILENO,&c,1);
        if(n==1)return c;
        if(n<0&&(errno==EINTR||errno==EAGAIN))continue;
        throw Error("keyboard: terminal read failed");
    }
}
static std::string escape(){
    Deadline continuation(30);
    auto c=byte(continuation);
    if(!c)return "ESC";
    if(*c!='['&&*c!='O')return "ALT+"+character(*c);
    std::string seq(1,char(*c));
    for(int i=0;i<16;++i){
        auto v=byte(continuation);if(!v)break;
        seq+=char(*v);
        if(*v>=0x40&&*v<=0x7e)break;
    }
    static const std::map<std::string,std::string> names={
        {"[A","UP"},{"[B","DOWN"},{"[C","RIGHT"},{"[D","LEFT"},{"[H","HOME"},{"[F","END"},
        {"OA","UP"},{"OB","DOWN"},{"OC","RIGHT"},{"OD","LEFT"},{"OH","HOME"},{"OF","END"},
        {"[1~","HOME"},{"[2~","INSERT"},{"[3~","DELETE"},{"[4~","END"},{"[5~","PAGEUP"},{"[6~","PAGEDOWN"},
        {"[7~","HOME"},{"[8~","END"},{"OP","F1"},{"OQ","F2"},{"OR","F3"},{"OS","F4"},
        {"[11~","F1"},{"[12~","F2"},{"[13~","F3"},{"[14~","F4"},{"[15~","F5"},{"[17~","F6"},
        {"[18~","F7"},{"[19~","F8"},{"[20~","F9"},{"[21~","F10"},{"[23~","F11"},{"[24~","F12"},{"[Z","SHIFT+TAB"}
    };
    auto found=names.find(seq);return found==names.end()?"UNKNOWN":found->second;
}
static std::string read_key(int ms){
    InputMode mode;Deadline deadline(ms);
    auto c=byte(deadline);if(!c)return "";
    if(*c==27)return escape();
    if(*c<128)return character(*c);
    unsigned cp;int n;unsigned min;
    if((*c&0xe0)==0xc0){cp=*c&31;n=1;min=0x80;}
    else if((*c&0xf0)==0xe0){cp=*c&15;n=2;min=0x800;}
    else if((*c&0xf8)==0xf0){cp=*c&7;n=3;min=0x10000;}
    else return utf8(0xfffd);
    Deadline continuation(30);
    while(n--){
        auto v=byte(continuation);
        if(!v||(*v&0xc0)!=0x80)return utf8(0xfffd);
        cp=(cp<<6)|(*v&63);
    }
    return utf8(cp<min?0xfffd:cp);
}
#endif
static void arity(const A& args,size_t max){if(args.size()>max)throw Error("keyboard: invalid argument count");}
static int timeout(const A& args){
    arity(args,1);if(args.empty())return -1;
    auto n=asint(args[0]);
    if(n<-1||n>2147483647)throw Error("keyboard: timeout must be -1 or 0..2147483647 milliseconds");
    return n.convert_to<int>();
}
}
LUMINO_EXPORT const char* lumino_native_abi(){return native_abi();}
LUMINO_EXPORT const char* lumino_native_name(){return "keyboard";}
LUMINO_EXPORT NativeModule* lumino_native_open(const NativeHost*){
    auto out=make_unique<NativeModule>();
    out->functions["available"]=native([](A args){kb::arity(args,0);return make_lumino_bool(kb::available());});
    out->functions["read"]=native([](A args){int ms=kb::timeout(args);std::lock_guard lock(kb::input_mutex);return text(kb::read_key(ms));});
    out->functions["poll"]=native([](A args){kb::arity(args,0);std::lock_guard lock(kb::input_mutex);return text(kb::read_key(0));});
    return out.release();
}
LUMINO_EXPORT void lumino_native_close(NativeModule* module){delete module;}
