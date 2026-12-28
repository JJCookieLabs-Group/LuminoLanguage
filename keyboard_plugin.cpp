#include "native_module.hpp"
#include <chrono>
#include <mutex>
#include <optional>
#include <map>
#include <deque>
#include <memory>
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
static std::unique_ptr<InputMode> session;
static std::deque<INPUT_RECORD> events;
static std::string repeat;
static unsigned repeats=0, high=0;
static void start(){if(!session)session=std::make_unique<InputMode>(handle());}
static void stop(){session.reset();events.clear();repeat.clear();repeats=high=0;}
static std::string read_key(int ms) {
    auto h=session?session->h:handle();
    if(!session&&!available())throw Error("keyboard: interactive console required");
    if(repeats){--repeats;return repeat;}
    // No mode changes when there is no queued input in a nonblocking call.
    if(!session&&ms==0&&events.empty()){
        DWORD count=0;if(!GetNumberOfConsoleInputEvents(h,&count))throw Error("keyboard: console count failed");
        if(!count)return "";
    }
    std::unique_ptr<InputMode> temporary;
    if(!session)temporary=std::make_unique<InputMode>(h);
    Deadline deadline(ms);
    unsigned ignored=0;
    while(true){
        if(events.empty()){
            int left=deadline.remaining();
            DWORD result=WaitForSingleObject(h,left<0?INFINITE:static_cast<DWORD>(left));
            if(result==WAIT_TIMEOUT)return "";
            if(result!=WAIT_OBJECT_0)throw Error("keyboard: console wait failed");
            INPUT_RECORD batch[64];DWORD ready=0,count=0;
            if(!GetNumberOfConsoleInputEvents(h,&ready))throw Error("keyboard: console count failed");
            if(!ready){if(ms>=0&&deadline.remaining()==0)return "";continue;}
            if(!ReadConsoleInputW(h,batch,ready<64?ready:64,&count))throw Error("keyboard: console read failed");
            for(DWORD i=0;i<count;++i)events.push_back(batch[i]);
            if(events.empty())continue;
        }
        auto event=events.front();events.pop_front();
        if(event.EventType!=KEY_EVENT||!event.Event.KeyEvent.bKeyDown){
            if(++ignored>=256 && ms>=0 && deadline.remaining()==0)return "";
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
        if(s.empty()){if(++ignored>=256&&ms>=0&&deadline.remaining()==0)return "";continue;}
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
static std::unique_ptr<InputMode> session;
static std::deque<unsigned char> bytes;
static std::optional<Clock::time_point> partial_since;
static constexpr int sequence_ms=10;
static void start(){if(!session)session=std::make_unique<InputMode>();}
static void stop(){session.reset();bytes.clear();partial_since.reset();}
static bool fill(int ms){
    Deadline d(ms);
    for(;;){
        pollfd p{STDIN_FILENO,POLLIN,0};int r=poll(&p,1,d.remaining());
        if(r==0)return false;
        if(r<0){if(errno==EINTR)continue;throw Error("keyboard: terminal poll failed");}
        if(!(p.revents&POLLIN))throw Error("keyboard: terminal closed");
        unsigned char buf[64];auto n=::read(STDIN_FILENO,buf,sizeof(buf));
        if(n>0){for(ssize_t i=0;i<n;++i)bytes.push_back(buf[i]);return true;}
        if(n<0&&(errno==EINTR||errno==EAGAIN))continue;
        throw Error("keyboard: terminal read failed");
    }
}
static std::string take(size_t n,std::string value){
    while(n--)bytes.pop_front();
    partial_since.reset();return value;
}
static std::string parse(bool expired){
    if(bytes.empty())return "";
    unsigned c=bytes[0];
    if(c==27){
        if(bytes.size()==1)return expired?take(1,"ESC"):"";
        if(bytes[1]!='['&&bytes[1]!='O'){
            if(bytes[1]==27)return take(1,"ESC");
            return take(2,"ALT+"+character(bytes[1]));
        }
        std::string seq(1,char(bytes[1]));
        for(size_t i=2;i<bytes.size()&&i<18;++i){
            unsigned v=bytes[i];seq+=char(v);
            if(v>=0x40&&v<=0x7e){
    static const std::map<std::string,std::string> names={
        {"[A","UP"},{"[B","DOWN"},{"[C","RIGHT"},{"[D","LEFT"},{"[H","HOME"},{"[F","END"},
        {"OA","UP"},{"OB","DOWN"},{"OC","RIGHT"},{"OD","LEFT"},{"OH","HOME"},{"OF","END"},
        {"[1~","HOME"},{"[2~","INSERT"},{"[3~","DELETE"},{"[4~","END"},{"[5~","PAGEUP"},{"[6~","PAGEDOWN"},
        {"[7~","HOME"},{"[8~","END"},{"OP","F1"},{"OQ","F2"},{"OR","F3"},{"OS","F4"},
        {"[11~","F1"},{"[12~","F2"},{"[13~","F3"},{"[14~","F4"},{"[15~","F5"},{"[17~","F6"},
        {"[18~","F7"},{"[19~","F8"},{"[20~","F9"},{"[21~","F10"},{"[23~","F11"},{"[24~","F12"},{"[Z","SHIFT+TAB"}
    };

                auto found=names.find(seq);return take(i+1,found==names.end()?"UNKNOWN":found->second);
            }
        }
        if(bytes.size()>=18||expired)return take(1,"ESC");
        return "";
    }
    if(c<128)return take(1,character(c));
    unsigned cp,min;size_t n;
    if((c&0xe0)==0xc0){cp=c&31;n=2;min=0x80;}
    else if((c&0xf0)==0xe0){cp=c&15;n=3;min=0x800;}
    else if((c&0xf8)==0xf0){cp=c&7;n=4;min=0x10000;}
    else return take(1,utf8(0xfffd));
    for(size_t i=1;i<n&&i<bytes.size();++i)
        if((bytes[i]&0xc0)!=0x80)return take(1,utf8(0xfffd));
    if(bytes.size()<n)return expired?take(1,utf8(0xfffd)):"";
    for(size_t i=1;i<n;++i)cp=(cp<<6)|(bytes[i]&63);
    return take(n,utf8(cp<min?0xfffd:cp));
}
static std::string read_key(int ms){
    std::unique_ptr<InputMode> temporary;
    if(!session)temporary=std::make_unique<InputMode>();
    Deadline deadline(ms);
    while(true){
        if(!bytes.empty()){
            if(!partial_since)partial_since=Clock::now();
            auto s=parse(false);if(!s.empty())return s;
            // Accept all already-available continuation bytes before interpreting a lone Escape.
            if(fill(0))continue;
            int left=static_cast<int>(std::chrono::ceil<std::chrono::milliseconds>(
                *partial_since+std::chrono::milliseconds(sequence_ms)-Clock::now()).count());
            if(left<=0)return parse(true);
            int rem=deadline.remaining();
            if(ms==0||rem==0)return "";
            if(rem>0&&rem<left)left=rem;
            fill(left);continue;
        }
        if(!fill(deadline.remaining()))return "";
    }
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
    out->functions["start"]=native([](A args){kb::arity(args,0);std::lock_guard lock(kb::input_mutex);kb::start();return make_lumino_bool(true);});
    out->functions["stop"]=native([](A args){kb::arity(args,0);std::lock_guard lock(kb::input_mutex);kb::stop();return make_lumino_bool(true);});
    out->functions["available"]=native([](A args){kb::arity(args,0);return make_lumino_bool(kb::available());});
    out->functions["read"]=native([](A args){int ms=kb::timeout(args);std::lock_guard lock(kb::input_mutex);return text(kb::read_key(ms));});
    out->functions["poll"]=native([](A args){kb::arity(args,0);std::lock_guard lock(kb::input_mutex);return text(kb::read_key(0));});
    return out.release();
}
LUMINO_EXPORT void lumino_native_close(NativeModule* module){{std::lock_guard lock(kb::input_mutex);kb::stop();}delete module;}
