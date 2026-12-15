#include "native_module.hpp"
#ifndef _WIN32
#error LGUI 1.0.0 requires Windows
#endif
#include <commctrl.h>
#include <commdlg.h>
#include <deque>
#include <exception>
#include "css.hpp"
#include <fstream>
#include <iterator>

namespace lgui {
wstring wide(const string& s){
    if(s.size()>1048576||s.find('\0')!=string::npos)throw Error("LGUI: invalid text length or NUL");
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    if(!n)throw Error("LGUI: invalid UTF-8");
    wstring w(n,L'\0');
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),w.data(),n)!=n)throw Error("LGUI: UTF-8 conversion failed");
    return w;
}
string utf8(const wstring& w){
    if(w.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);
    if(!n)throw Error("LGUI: invalid UTF-16");
    string s(n,'\0');
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w.data(),int(w.size()),s.data(),n,nullptr,nullptr)!=n)throw Error("LGUI: UTF-16 conversion failed");
    return s;
}
void argc(const A& a,size_t lo,size_t hi){if(a.size()<lo||a.size()>hi)throw Error("LGUI: incorrect number of arguments");}
int number(V v,int lo,int hi){auto x=asint(v);if(x<lo||x>hi)throw Error("LGUI: integer out of range");return x.convert_to<int>();}
int argnum(const A& a,size_t i,int fallback,int lo,int hi){return i<a.size()?number(a[i],lo,hi):fallback;}
bool boolean(V v){if(v->k()!="bool")throw Error("LGUI: expected bool");return v->b();}
struct Widget{
    HWND h;string kind;
    int x=0,y=0,w=0,height=0;
    string cssId;set<string> classes;
    HFONT font=nullptr;HBRUSH brush=nullptr;
    COLORREF brushColor=CLR_INVALID;
    bool hover=false;
};
static COLORREF wincolor(uint32_t c){return RGB((c>>16)&255,(c>>8)&255,c&255);}
static uint32_t csscolor(COLORREF c){return (uint32_t(GetRValue(c))<<16)|(uint32_t(GetGValue(c))<<8)|GetBValue(c);}
static UINT windowdpi(HWND h){
    using F=UINT(WINAPI*)(HWND);
    auto f=reinterpret_cast<F>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
    if(f){UINT n=f(h);if(n)return n;}return 96;
}
static int scale(int value,UINT dpi){return MulDiv(value,int(dpi),96);}
static int unscale(int value,UINT dpi){return MulDiv(value,96,int(dpi));}
struct DpiScope{
    using F=HANDLE(WINAPI*)(HANDLE);F f=nullptr;HANDLE previous=nullptr;
    DpiScope(){f=reinterpret_cast<F>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetThreadDpiAwarenessContext"));if(f)previous=f(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));}
    ~DpiScope(){if(f&&previous)f(previous);}
};
struct Event{int id;string kind;};
struct Callback{V fn;A args;};
Callback bindCallback(const A& a,size_t pos){
    auto f=a.at(pos);
    if(f->k()!="function"&&f->k()!="native")throw Error("LGUI: pass a function reference without calling it");
    return {f,a.size()>pos+1?tupleargs(a[pos+1]):A{}};
}
struct State {
    HWND window=nullptr;
    DWORD owner=GetCurrentThreadId();
    int next=100;
    bool looping=false,dispatching=false,overflow=false;
    map<int,Widget> widgets;
    set<int> timers;
    map<int,Callback> callbacks;
    deque<Event> pending,events;
    exception_ptr failure;
    vector<lgui_css::Rule> rules;
    HBRUSH windowBrush=nullptr;
    UINT dpi=96;
    function<V(V,A)> invoke;
    explicit State(const NativeHost& host):invoke(host.invoke){}
    ~State(){if(window&&GetCurrentThreadId()==owner)DestroyWindow(window);}
    void thread(){if(GetCurrentThreadId()!=owner)throw Error("LGUI: wrong GUI thread");}
    void require(){thread();if(!window)throw Error("LGUI: call window() first");}
    int id(){if(next>65000)throw Error("LGUI: too many allocated handles");return next++;}
    Widget& widget(int n){require();auto i=widgets.find(n);if(i==widgets.end()||!IsWindow(i->second.h))throw Error("LGUI: invalid widget handle");return i->second;}
    int handle(V v){return number(v,100,65000);}
    void emit(int n,string kind){
        if(events.size()==1024)events.pop_front();
        events.push_back({n,kind});
        if(callbacks.count(n)){
            if(pending.size()>=1024){overflow=true;return;}
            pending.push_back({n,move(kind)});
        }
    }
    void destroyed(){
        window=nullptr;
        for(auto& p:widgets){if(p.second.font)DeleteObject(p.second.font);if(p.second.brush)DeleteObject(p.second.brush);}
        if(windowBrush){DeleteObject(windowBrush);windowBrush=nullptr;}
        widgets.clear();timers.clear();callbacks.clear();pending.clear();
    }
    lgui_css::Props rootStyle(){return lgui_css::cascade(rules,{"window","",{}, {}});}
    lgui_css::Props style(Widget& w,bool states=true){
        lgui_css::Node n{w.kind,w.cssId,w.classes,{}};
        if(states){
            if(w.hover)n.states.insert("hover");
            if(GetFocus()==w.h)n.states.insert("focus");
            if(!IsWindowEnabled(w.h))n.states.insert("disabled");
            if(w.kind=="button"&&(SendMessageW(w.h,BM_GETSTATE,0,0)&BST_PUSHED))n.states.insert("active");
            if((w.kind=="checkbox"||w.kind=="radio")&&SendMessageW(w.h,BM_GETCHECK,0,0)==BST_CHECKED)n.states.insert("checked");
        }
        lgui_css::Props inherited;auto root=rootStyle();
        for(string key:{"color","font-family","font-size","font-weight"}){auto it=root.find(key);if(it!=root.end())inherited[key]=it->second;}
        return lgui_css::cascade(rules,n,inherited);
    }
    COLORREF color(const lgui_css::Props& p,const string& name,COLORREF fallback){
        return wincolor(lgui_css::color(lgui_css::get(p,name),csscolor(fallback)));
    }
    void font(Widget& w){
        auto p=style(w,false);auto family=lgui_css::unquote(lgui_css::get(p,"font-family","Segoe UI"));
        int size=std::clamp(lgui_css::length(lgui_css::get(p,"font-size"),0,14),6,96);
        auto weight=lgui_css::lower(lgui_css::get(p,"font-weight","normal"));
        int fw=weight=="bold"?700:weight=="normal"?400:std::clamp(lgui_css::length(weight,0,400),100,900);
        auto name=wide(family);
        HFONT f=CreateFontW(-scale(size,dpi),0,0,0,fw,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,name.c_str());
        if(!f)throw Error("LGUI: cannot create font");
        SendMessageW(w.h,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE);
        if(w.font)DeleteObject(w.font);w.font=f;
    }
    void layout(){
        if(!window)return;
        RECT rect{};GetClientRect(window,&rect);
        int width=unscale(rect.right,dpi),height=unscale(rect.bottom,dpi);
        auto root=rootStyle();
        bool flex=lgui_css::get(root,"display")=="flex";
        bool row=lgui_css::get(root,"flex-direction","row")!="column";
        int padding=std::max(0,lgui_css::length(lgui_css::get(root,"padding"),width,0));
        int gap=std::max(0,lgui_css::length(lgui_css::get(root,"gap"),width,0));
        int innerW=std::max(1,width-2*padding),innerH=std::max(1,height-2*padding);
        int cursor=padding;
        for(auto& item:widgets){
            auto& w=item.second;auto p=style(w,false);
            int cw=std::max(1,lgui_css::length(lgui_css::get(p,"width"),innerW,w.w));
            int ch=std::max(1,lgui_css::length(lgui_css::get(p,"height"),innerH,w.height));
            cw=std::max(cw,lgui_css::length(lgui_css::get(p,"min-width"),innerW,1));
            ch=std::max(ch,lgui_css::length(lgui_css::get(p,"min-height"),innerH,1));
            cw=std::min(cw,std::max(1,lgui_css::length(lgui_css::get(p,"max-width"),innerW,32768)));
            ch=std::min(ch,std::max(1,lgui_css::length(lgui_css::get(p,"max-height"),innerH,32768)));
            int x=w.x,y=w.y;
            if(flex&&lgui_css::get(p,"position")!="absolute"){
                x=row?cursor:padding;y=row?padding:cursor;
                if(lgui_css::get(root,"align-items")=="center"){if(row)y=padding+(innerH-ch)/2;else x=padding+(innerW-cw)/2;}
                if(lgui_css::get(root,"align-items")=="stretch"){if(row&&lgui_css::get(p,"height").empty())ch=innerH;else if(!row&&lgui_css::get(p,"width").empty())cw=innerW;}
                cursor+=(row?cw:ch)+gap;
            }else{
                x=lgui_css::length(lgui_css::get(p,"left"),width,x);y=lgui_css::length(lgui_css::get(p,"top"),height,y);
                if(p.count("right")&&!p.count("left"))x=width-cw-lgui_css::length(p.at("right"),width,0);
                if(p.count("bottom")&&!p.count("top"))y=height-ch-lgui_css::length(p.at("bottom"),height,0);
                if(p.count("left")&&p.count("right")&&!p.count("width"))cw=std::max(1,width-x-lgui_css::length(p.at("right"),width,0));
                if(p.count("top")&&p.count("bottom")&&!p.count("height"))ch=std::max(1,height-y-lgui_css::length(p.at("bottom"),height,0));
            }
            MoveWindow(w.h,scale(x,dpi),scale(y,dpi),scale(cw,dpi),scale(ch,dpi),TRUE);
        }
    }
    void refresh(){
        if(!window)return;
        auto p=rootStyle();HBRUSH b=CreateSolidBrush(color(p,"background-color",GetSysColor(COLOR_WINDOW)));
        if(!b)throw Error("LGUI: cannot create background brush");
        if(windowBrush)DeleteObject(windowBrush);windowBrush=b;
        for(auto& item:widgets){font(item.second);InvalidateRect(item.second.h,nullptr,TRUE);}
        layout();InvalidateRect(window,nullptr,TRUE);
    }
    HBRUSH controlColor(HWND child,HDC dc){
        for(auto& item:widgets){auto& w=item.second;if(w.h!=child)continue;
            auto p=style(w),root=rootStyle();
            COLORREF base=(w.kind=="input"||w.kind=="textarea"||w.kind=="dropdown")?GetSysColor(COLOR_WINDOW):color(root,"background-color",GetSysColor(COLOR_WINDOW));
            COLORREF bg=color(p,"background-color",base),fg=color(p,"color",GetSysColor(COLOR_WINDOWTEXT));
            if(!w.brush||w.brushColor!=bg){HBRUSH b=CreateSolidBrush(bg);if(!b)throw Error("LGUI: cannot create control brush");if(w.brush)DeleteObject(w.brush);w.brush=b;w.brushColor=bg;}
            SetTextColor(dc,fg);SetBkColor(dc,bg);return w.brush;
        }return nullptr;
    }
    void drawButton(const DRAWITEMSTRUCT& d){
        auto& w=widget(int(d.CtlID));auto p=style(w);auto root=rootStyle();
        COLORREF bg=color(p,"background-color",GetSysColor(COLOR_BTNFACE));
        COLORREF fg=color(p,"color",GetSysColor(COLOR_BTNTEXT));
        COLORREF border=color(p,"border-color",GetSysColor(COLOR_BTNSHADOW));
        if(d.itemState&ODS_DISABLED){bg=color(p,"background-color",RGB(220,220,220));fg=color(p,"color",RGB(120,120,120));}
        HBRUSH background=CreateSolidBrush(color(root,"background-color",GetSysColor(COLOR_WINDOW)));
        if(background){FillRect(d.hDC,&d.rcItem,background);DeleteObject(background);}
        int radius=scale(std::max(0,lgui_css::length(lgui_css::get(p,"border-radius"),0,6)),dpi);
        radius=std::min(radius,std::min(int(d.rcItem.right-d.rcItem.left),int(d.rcItem.bottom-d.rcItem.top))/2);
        int bw=std::max(0,lgui_css::length(lgui_css::get(p,"border-width"),0,1));
        string shorthand=lgui_css::get(p,"border");
        if(shorthand=="none")bw=0;
        else if(!shorthand.empty()){
            std::istringstream ss(shorthand);string word;ss>>word;bw=std::max(0,lgui_css::length(word,0,bw));
            while(ss>>word)if(word!="solid")border=wincolor(lgui_css::color(word,csscolor(border)));
        }
        HBRUSH fill=CreateSolidBrush(bg);HPEN pen=bw?CreatePen(PS_SOLID,std::max(1,scale(bw,dpi)),border):nullptr;
        if(!fill||(bw&&!pen)){if(fill)DeleteObject(fill);if(pen)DeleteObject(pen);throw Error("LGUI: button paint resources");}
        auto oldBrush=SelectObject(d.hDC,fill);auto oldPen=SelectObject(d.hDC,pen?static_cast<HGDIOBJ>(pen):GetStockObject(NULL_PEN));
        if(radius)RoundRect(d.hDC,d.rcItem.left,d.rcItem.top,d.rcItem.right,d.rcItem.bottom,radius*2,radius*2);
        else Rectangle(d.hDC,d.rcItem.left,d.rcItem.top,d.rcItem.right,d.rcItem.bottom);
        SelectObject(d.hDC,oldBrush);SelectObject(d.hDC,oldPen);DeleteObject(fill);if(pen)DeleteObject(pen);
        int n=GetWindowTextLengthW(w.h);wstring caption(n+1,L'\0');caption.resize(GetWindowTextW(w.h,caption.data(),n+1));
        auto oldFont=SelectObject(d.hDC,w.font?static_cast<HGDIOBJ>(w.font):GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,fg);
        RECT textRect=d.rcItem;std::istringstream ps(lgui_css::get(p,"padding","6px"));string pv,ph;ps>>pv;if(!(ps>>ph))ph=pv;int padding=scale(std::max(0,lgui_css::length(ph,0,6)),dpi);padding=std::min(padding,int((textRect.right-textRect.left)/2));InflateRect(&textRect,-padding,0);
        auto align=lgui_css::get(p,"text-align","center");
        DrawTextW(d.hDC,caption.c_str(),int(caption.size()),&textRect,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|(align=="left"?DT_LEFT:align=="right"?DT_RIGHT:DT_CENTER));
        SelectObject(d.hDC,oldFont);
        if(d.itemState&ODS_FOCUS){RECT focus=d.rcItem;InflateRect(&focus,-scale(4,dpi),-scale(4,dpi));DrawFocusRect(d.hDC,&focus);}
    }
    static LRESULT CALLBACK childProc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
        auto* s=reinterpret_cast<State*>(data);
        auto i=s->widgets.find(int(id));
        if(i!=s->widgets.end()){
            auto& w=i->second;
            if(msg==WM_MOUSEMOVE&&!w.hover){w.hover=true;TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);InvalidateRect(h,nullptr,TRUE);}
            if(msg==WM_MOUSELEAVE){w.hover=false;InvalidateRect(h,nullptr,TRUE);}
            if(msg==WM_SETFOCUS||msg==WM_KILLFOCUS||msg==WM_ENABLE||msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP){auto result=DefSubclassProc(h,msg,wp,lp);InvalidateRect(h,nullptr,TRUE);return result;}
        }
        if(msg==WM_NCDESTROY)RemoveWindowSubclass(h,childProc,id);
        return DefSubclassProc(h,msg,wp,lp);
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) noexcept {
        State* s=reinterpret_cast<State*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            s=static_cast<State*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));
            s->window=h;
        }
        try{
            if(s){
                if(msg==WM_ERASEBKGND&&s->windowBrush){RECT r{};GetClientRect(h,&r);FillRect(reinterpret_cast<HDC>(wp),&r,s->windowBrush);return 1;}
                if(msg==WM_DRAWITEM&&lp){auto* d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d->CtlType==ODT_BUTTON&&s->widgets.count(int(d->CtlID))){s->drawButton(*d);return TRUE;}}
                if(msg==WM_CTLCOLORSTATIC||msg==WM_CTLCOLOREDIT||msg==WM_CTLCOLORBTN||msg==WM_CTLCOLORLISTBOX){auto brush=s->controlColor(reinterpret_cast<HWND>(lp),reinterpret_cast<HDC>(wp));if(brush)return reinterpret_cast<LRESULT>(brush);}
                if(msg==WM_SIZE&&wp!=SIZE_MINIMIZED){s->layout();s->emit(0,"resize");}
                if(msg==WM_DPICHANGED&&lp){s->dpi=HIWORD(wp);auto* r=reinterpret_cast<RECT*>(lp);SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);s->refresh();return 0;}
                if(msg==WM_COMMAND&&lp){
                    int n=LOWORD(wp),code=HIWORD(wp);
                    auto i=s->widgets.find(n);
                    if(i!=s->widgets.end()&&i->second.h==reinterpret_cast<HWND>(lp)){
                        auto& k=i->second.kind;
                        if((k=="button"||k=="checkbox"||k=="radio")&&code==BN_CLICKED)s->emit(n,"click");
                        else if((k=="input"||k=="textarea")&&code==EN_CHANGE)s->emit(n,"change");
                        else if(k=="dropdown"&&code==CBN_SELCHANGE)s->emit(n,"change");
                    }
                    return 0;
                }
                if(msg==WM_HSCROLL&&lp){
                    for(auto& p:s->widgets)if(p.second.h==reinterpret_cast<HWND>(lp)&&p.second.kind=="slider"){s->emit(p.first,"change");break;}
                    return 0;
                }
                if(msg==WM_TIMER&&s->timers.count(int(wp))){s->emit(int(wp),"timer");return 0;}
                if(msg==WM_CLOSE){DestroyWindow(h);return 0;}
                if(msg==WM_NCDESTROY){SetWindowLongPtrW(h,GWLP_USERDATA,0);s->destroyed();}
            }
        }catch(...){if(s)s->failure=current_exception();}
        return DefWindowProcW(h,msg,wp,lp);
    }
    void checkFailure(){if(failure){auto f=failure;failure=nullptr;rethrow_exception(f);}if(overflow){overflow=false;pending.clear();throw Error("LGUI: callback queue overflow");}}
    void dispatch(){
        checkFailure();
        if(dispatching)throw Error("LGUI: recursive event pump");
        dispatching=true;
        try{
            size_t count=0;
            while(!pending.empty()){
                if(++count>1024)throw Error("LGUI: callback limit exceeded");
                auto event=pending.front();pending.pop_front();
                auto i=callbacks.find(event.id);
                if(i!=callbacks.end()){auto cb=i->second;invoke(cb.fn,cb.args);}
                checkFailure();
            }
            dispatching=false;
        }catch(...){dispatching=false;pending.clear();throw;}
    }
    void open(const A& a){
        argc(a,3,3);thread();if(window||looping||dispatching)throw Error("LGUI: only one window at a time");
        DpiScope awareness;
        auto title=wide(stringval(a[0]));int w=number(a[1],120,8192),h=number(a[2],100,8192);
        INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES|ICC_PROGRESS_CLASS};
        if(!InitCommonControlsEx(&init))throw Error("LGUI: common controls unavailable");
        HINSTANCE instance=GetModuleHandleW(nullptr);
        const wchar_t* cls=L"Lumino.LGUI.Window.1";
        WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=proc;wc.hInstance=instance;
        wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);wc.lpszClassName=cls;
        if(!RegisterClassExW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw Error("LGUI: cannot register window class");
        events.clear();pending.clear();failure=nullptr;overflow=false;
        using SystemDpi=UINT(WINAPI*)();auto getDpi=reinterpret_cast<SystemDpi>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForSystem"));dpi=getDpi?getDpi():96;
        RECT rect{0,0,scale(w,dpi),scale(h,dpi)};using Adjust=BOOL(WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT);auto adjust=reinterpret_cast<Adjust>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"AdjustWindowRectExForDpi"));if(!(adjust?adjust(&rect,WS_OVERLAPPEDWINDOW,FALSE,0,dpi):AdjustWindowRectEx(&rect,WS_OVERLAPPEDWINDOW,FALSE,0)))throw Error("LGUI: cannot calculate window size");
        HWND result=CreateWindowExW(0,cls,title.c_str(),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,this);
        if(!result){window=nullptr;throw Error("LGUI: cannot create window "+to_string(GetLastError()));}
        dpi=windowdpi(window);refresh();ShowWindow(window,SW_SHOW);UpdateWindow(window);
    }
    V add(const string& kind,const A& a){
        require();argc(a,3,5);
        // Dropdown takes a list of strings; slider/progressbar take an integer value.
        wstring caption;vector<wstring> choices;int value=0;
        if(kind=="dropdown"){if(a[0]->k()!="lst"&&a[0]->k()!="tuple")throw Error("LGUI: dropdown requires a list or tuple of strings");for(auto& x:a[0]->a())choices.push_back(wide(stringval(x)));if(choices.size()>10000)throw Error("LGUI: too many choices");}
        else if(kind=="slider"||kind=="progressbar")value=number(a[0],0,100);
        else caption=wide(stringval(a[0]));
        int x=number(a[1],-8192,8192),y=number(a[2],-8192,8192),w=argnum(a,3,kind=="label"?240:180,1,8192),h=argnum(a,4,kind=="textarea"?100:kind=="dropdown"?180:28,1,8192);
        const wchar_t* cls=L"STATIC";DWORD style=WS_CHILD|WS_VISIBLE;DWORD ex=0;
        if(kind=="label")style|=SS_LEFT;
        else if(kind=="button"){cls=L"BUTTON";style|=BS_OWNERDRAW|WS_TABSTOP;}
        else if(kind=="checkbox"){cls=L"BUTTON";style|=BS_AUTOCHECKBOX|WS_TABSTOP;}
        else if(kind=="radio"){cls=L"BUTTON";style|=BS_AUTORADIOBUTTON|WS_TABSTOP;}
        else if(kind=="input"||kind=="textarea"){cls=L"EDIT";style|=WS_TABSTOP|ES_LEFT;ex=WS_EX_CLIENTEDGE;if(kind=="textarea")style|=ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|ES_WANTRETURN;else style|=ES_AUTOHSCROLL;}
        else if(kind=="dropdown"){cls=L"COMBOBOX";style|=CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL;}
        else if(kind=="slider"){cls=TRACKBAR_CLASSW;style|=TBS_AUTOTICKS|WS_TABSTOP;}
        else if(kind=="progressbar"){cls=PROGRESS_CLASSW;style|=PBS_SMOOTH;}
        int n=id();
        HWND child=CreateWindowExW(ex,cls,caption.c_str(),style,scale(x,dpi),scale(y,dpi),scale(w,dpi),scale(h,dpi),window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(n)),GetModuleHandleW(nullptr),nullptr);
        if(!child)throw Error("LGUI: cannot create "+kind);
        try{
            SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
            if(kind=="input"||kind=="textarea")SendMessageW(child,EM_SETLIMITTEXT,1048576,0);
            if(kind=="dropdown"){for(auto& item:choices)if(SendMessageW(child,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(item.c_str()))<0)throw Error("LGUI: cannot add choice");if(!choices.empty())SendMessageW(child,CB_SETCURSEL,0,0);}
            if(kind=="slider"){SendMessageW(child,TBM_SETRANGE,TRUE,MAKELPARAM(0,100));SendMessageW(child,TBM_SETPOS,TRUE,value);}
            if(kind=="progressbar"){SendMessageW(child,PBM_SETRANGE32,0,100);SendMessageW(child,PBM_SETPOS,value,0);}
            auto& entry=widgets.emplace(n,Widget{child,kind,x,y,w,h}).first->second;
            if(!SetWindowSubclass(child,childProc,n,reinterpret_cast<DWORD_PTR>(this)))throw Error("LGUI: subclass failed");
            font(entry);layout();
        }catch(...){DestroyWindow(child);auto it=widgets.find(n);if(it!=widgets.end()){if(it->second.font)DeleteObject(it->second.font);if(it->second.brush)DeleteObject(it->second.brush);widgets.erase(it);}throw;}
        return integer(n);
    }
    bool pump(bool wait){
        thread();if(dispatching)throw Error("LGUI: recursive event pump");
        if(!window)return false;
        if(wait&&pending.empty()){
            MSG msg{};int r=GetMessageW(&msg,nullptr,0,0);
            if(r<0)throw Error("LGUI: GetMessage failed");
            if(r==0){if(window)DestroyWindow(window);return false;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        MSG msg{};
        for(int count=0;window&&count<256&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++count){
            if(msg.message==WM_QUIT){DestroyWindow(window);break;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        dispatch();return window!=nullptr;
    }
    V nextEvent(){thread();if(events.empty())return val();auto e=events.front();events.pop_front();auto result=val("dct");dictput(result,text("id"),integer(e.id));dictput(result,text("type"),text(e.kind));return result;}
    V getText(int n){auto h=widget(n).h;int len=GetWindowTextLengthW(h);if(len<0||len>1048576)throw Error("LGUI: text too long");wstring s(len+1,L'\0');int actual=GetWindowTextW(h,s.data(),len+1);s.resize(actual);return text(utf8(s));}
    V call(const string& k,A a){
        thread();DpiScope awareness;
        if(k=="window"){open(a);return val();}
        if(k=="loadCSS"||k=="setCSS"||k=="clearCSS"){
            argc(a,k=="clearCSS"?0:1,k=="clearCSS"?0:1);
            string css;
            if(k=="loadCSS"){
                std::ifstream f(std::filesystem::u8path(stringval(a[0])),std::ios::binary);
                if(!f)throw Error("LGUI: cannot open CSS file");
                char buffer[4096];while(f){f.read(buffer,sizeof buffer);css.append(buffer,size_t(f.gcount()));if(css.size()>1048576)throw Error("LGUI: CSS file too large");}
                if(f.bad())throw Error("LGUI: cannot read CSS file");
            }else if(k=="setCSS")css=stringval(a[0]);
            if(css.compare(0,3,"\xef\xbb\xbf")==0)css.erase(0,3);
            auto parsed=lgui_css::parse(css);rules=move(parsed);refresh();return val();
        }
        if(k=="getDPI"||k=="getWindowSize"||k=="getScreenSize"||k=="maximize"||k=="restore"){
            argc(a,0,0);require();
            if(k=="getDPI")return integer(dpi);
            if(k=="maximize"||k=="restore"){ShowWindow(window,k=="maximize"?SW_MAXIMIZE:SW_RESTORE);return val();}
            RECT r{};
            if(k=="getWindowSize")GetClientRect(window,&r);
            else{MONITORINFO info{};info.cbSize=sizeof(info);if(!GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&info))throw Error("LGUI: monitor unavailable");r=info.rcWork;}
            return arr({integer(unscale(r.right-r.left,dpi)),integer(unscale(r.bottom-r.top,dpi))},"tuple");
        }
        if(k=="onResize"){argc(a,1,2);require();if(a[0]->k()=="void")callbacks.erase(0);else callbacks.insert_or_assign(0,bindCallback(a,0));return val();}
        if(k=="label"||k=="button"||k=="input"||k=="textarea"||k=="checkbox"||k=="radio"||k=="dropdown"||k=="slider"||k=="progressbar")return add(k,a);
        if(k=="poll"||k=="isOpen"||k=="mainloop"||k=="close"||k=="nextEvent"||k=="show"||k=="hide"){
            argc(a,0,0);
            if(k=="isOpen")return make_lumino_bool(window!=nullptr);
            if(k=="poll")return make_lumino_bool(pump(false));
            if(k=="nextEvent")return nextEvent();
            if(k=="close"){if(window)DestroyWindow(window);return val();}
            require();
            if(k=="show"||k=="hide"){ShowWindow(window,k=="show"?SW_SHOW:SW_HIDE);return val();}
            if(looping||dispatching)throw Error("LGUI: recursive mainloop");
            looping=true;try{while(window)pump(true);looping=false;}catch(...){looping=false;if(window)DestroyWindow(window);throw;}return val();
        }
        if(k=="alert"||k=="confirm"){
            argc(a,1,2);auto message=wide(stringval(a[0]));auto title=wide(a.size()==2?stringval(a[1]):"LGUI");
            int r=MessageBoxW(window,message.c_str(),title.c_str(),(k=="alert"?MB_OK|MB_ICONINFORMATION:MB_YESNO|MB_ICONQUESTION));
            if(!r)throw Error("LGUI: dialog failed");return k=="confirm"?make_lumino_bool(r==IDYES):val();
        }
        if(k=="filedialog"){
            argc(a,0,1);wchar_t file[32768]{};auto title=wide(a.empty()?"Open file":stringval(a[0]));
            OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=window;ofn.lpstrFile=file;ofn.nMaxFile=32768;ofn.lpstrTitle=title.c_str();ofn.lpstrFilter=L"All files\0*.*\0\0";ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
            if(GetOpenFileNameW(&ofn))return text(utf8(file));if(CommDlgExtendedError())throw Error("LGUI: file dialog failed");return val();
        }
        if(k=="colordialog"){
            argc(a,0,0);COLORREF custom[16]{};CHOOSECOLORW cc{};cc.lStructSize=sizeof(cc);cc.hwndOwner=window;cc.lpCustColors=custom;cc.Flags=CC_FULLOPEN|CC_RGBINIT;
            if(!ChooseColorW(&cc)){if(CommDlgExtendedError())throw Error("LGUI: color dialog failed");return val();}
            ostringstream out;out<<"#"<<hex<<setfill('0')<<setw(2)<<int(GetRValue(cc.rgbResult))<<setw(2)<<int(GetGValue(cc.rgbResult))<<setw(2)<<int(GetBValue(cc.rgbResult));return text(out.str());
        }
        if(k=="timer"){
            argc(a,1,3);require();int ms=number(a[0],10,86400000);
            Callback cb{};if(a.size()>1)cb=bindCallback(a,1);
            int n=id();if(!SetTimer(window,n,ms,nullptr))throw Error("LGUI: cannot create timer");
            try{timers.insert(n);if(cb.fn)callbacks.emplace(n,move(cb));}catch(...){KillTimer(window,n);timers.erase(n);callbacks.erase(n);throw;}
            return integer(n);
        }
        if(k=="setTitle"){argc(a,1,1);require();auto title=wide(stringval(a[0]));if(!SetWindowTextW(window,title.c_str()))throw Error("LGUI: cannot set title");return val();}
        argc(a,1,5);int n=handle(a[0]);
        if(k=="stopTimer"){argc(a,1,1);require();if(!timers.erase(n))throw Error("LGUI: invalid timer");KillTimer(window,n);callbacks.erase(n);return val();}
        if(k=="on"||k=="onClick"){
            argc(a,2,3);require();if(!timers.count(n))widget(n);
            if(a[1]->k()=="void"){if(a.size()==3&&!tupleargs(a[2]).empty())throw Error("LGUI: unbind requires an empty tuple");callbacks.erase(n);}
            else{auto cb=bindCallback(a,1);callbacks.insert_or_assign(n,move(cb));}return val();
        }
        auto& w=widget(n);HWND h=w.h;
        if(k=="setId"||k=="addClass"||k=="removeClass"){
            argc(a,2,2);string value=stringval(a[1]);
            if((value.empty()&&k!="setId")||!std::all_of(value.begin(),value.end(),lgui_css::ident))throw Error("LGUI: invalid CSS identifier");
            if(k=="setId"){for(auto& it:widgets)if(it.first!=n&&!value.empty()&&it.second.cssId==value)throw Error("LGUI: duplicate CSS ID");w.cssId=value;}
            else if(k=="addClass")w.classes.insert(value);else w.classes.erase(value);
            refresh();return val();
        }
        if(k=="getComputedStyle"){argc(a,1,1);auto result=val("dct");for(auto& p:style(w))dictput(result,text(p.first),text(p.second));return result;}
        if(k=="getBounds"){argc(a,1,1);RECT r{};GetWindowRect(h,&r);MapWindowPoints(HWND_DESKTOP,window,reinterpret_cast<POINT*>(&r),2);return arr({integer(unscale(r.left,dpi)),integer(unscale(r.top,dpi)),integer(unscale(r.right-r.left,dpi)),integer(unscale(r.bottom-r.top,dpi))},"tuple");}
        if(k=="getText"){argc(a,1,1);return getText(n);}
        if(k=="setText"){argc(a,2,2);auto s=wide(stringval(a[1]));if(!SetWindowTextW(h,s.c_str()))throw Error("LGUI: cannot set text");InvalidateRect(h,nullptr,TRUE);return val();}
        if(k=="setEnabled"||k=="setVisible"){argc(a,2,2);bool b=boolean(a[1]);if(k=="setEnabled")EnableWindow(h,b);else ShowWindow(h,b?SW_SHOW:SW_HIDE);return val();}
        if(k=="move"){argc(a,5,5);w.x=number(a[1],-8192,8192);w.y=number(a[2],-8192,8192);w.w=number(a[3],1,8192);w.height=number(a[4],1,8192);layout();return val();}
        if(k=="getChecked"||k=="setChecked"){
            if(w.kind!="checkbox"&&w.kind!="radio")throw Error("LGUI: not a checkable widget");
            if(k=="getChecked"){argc(a,1,1);return make_lumino_bool(SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED);}
            argc(a,2,2);SendMessageW(h,BM_SETCHECK,boolean(a[1])?BST_CHECKED:BST_UNCHECKED,0);return val();
        }
        if(k=="getIndex"||k=="setIndex"){
            if(w.kind!="dropdown")throw Error("LGUI: not a dropdown");
            if(k=="getIndex"){argc(a,1,1);return integer(SendMessageW(h,CB_GETCURSEL,0,0));}
            argc(a,2,2);int i=number(a[1],-1,10000);if(i>=SendMessageW(h,CB_GETCOUNT,0,0))throw Error("LGUI: invalid selection");SendMessageW(h,CB_SETCURSEL,i,0);return val();
        }
        if(k=="getValue"||k=="setValue"){
            if(w.kind!="slider"&&w.kind!="progressbar")throw Error("LGUI: not a numeric widget");
            bool slider=w.kind=="slider";
            if(k=="getValue"){argc(a,1,1);return integer(SendMessageW(h,slider?TBM_GETPOS:PBM_GETPOS,0,0));}
            argc(a,2,2);int v=number(a[1],0,100);SendMessageW(h,slider?TBM_SETPOS:PBM_SETPOS,slider?TRUE:v,slider?v:0);return val();
        }
        if(k=="click"){
            argc(a,1,1);if(w.kind!="button"&&w.kind!="checkbox"&&w.kind!="radio")throw Error("LGUI: not a clickable widget");if(!IsWindowEnabled(h))return val();
            if(w.kind=="checkbox")SendMessageW(h,BM_SETCHECK,SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED?BST_UNCHECKED:BST_CHECKED,0);
            if(w.kind=="radio")SendMessageW(h,BM_SETCHECK,BST_CHECKED,0);
            SendMessageW(window,WM_COMMAND,MAKEWPARAM(n,BN_CLICKED),reinterpret_cast<LPARAM>(h));return val();
        }
        throw Error("LGUI: unknown function");
    }
};
}
LUMINO_EXPORT const char* lumino_native_abi(){return native_abi();}
LUMINO_EXPORT const char* lumino_native_name(){return "LGUI";}
LUMINO_EXPORT NativeModule* lumino_native_open(const NativeHost* host){
    auto state=make_shared<lgui::State>(*host);auto out=make_unique<NativeModule>();out->lifetime=state;
    for(string k:{"window","label","button","input","textarea","checkbox","radio","dropdown","slider","progressbar","poll","mainloop","isOpen","close","nextEvent","show","hide","alert","confirm","filedialog","colordialog","timer","stopTimer","setTitle","on","onClick","getText","setText","setEnabled","setVisible","move","getChecked","setChecked","getIndex","setIndex","getValue","setValue","click","loadCSS","setCSS","clearCSS","setId","addClass","removeClass","getDPI","getWindowSize","getScreenSize","maximize","restore","onResize","getComputedStyle","getBounds"})
        out->functions[k]=native([state,k](A a){return state->call(k,move(a));});
    return out.release();
}
LUMINO_EXPORT void lumino_native_close(NativeModule* module){delete module;}
