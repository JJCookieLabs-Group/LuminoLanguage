// Lumino Studio: native Windows Unicode editor, no LGUI or Python required.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <richedit.h>
#include <richole.h>
#include <tom.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <set>
#include <algorithm>
#include <stdexcept>
#include <cwctype>
#include <iterator>
namespace fs=std::filesystem;
using std::wstring;using std::string;
enum { NEW=100,OPEN,SAVE,SAVEAS,QUIT,UNDO,REDO,CUT,COPY,PASTE,SELECTALL,FIND,CHECK,RUN,STOP,SHELL,LPM,CLEAR,ZOOMIN,ZOOMOUT,ABOUT,EDIT=201,OUTPUT,STATUS,SEARCH };
static HWND mainWindow,editor,output,status,searchBox;
static HFONT uiFont,codeFont;
static HINSTANCE instance;
static HMODULE rich;
static std::vector<HWND> buttons;
static fs::path home,document;
static bool dirty=false,painting=false,highlightPending=false;
static int fontSize=15;
static HANDLE child=nullptr,pipeRead=nullptr,pipeInput=nullptr,childJob=nullptr;
static string captured;
static bool outputTruncated=false;
static const size_t maxOutput=2*1024*1024,maxFile=2*1024*1024;
static const COLORREF normal=RGB(32,35,42),keyword=RGB(126,40,150),typeColor=RGB(0,104,144),comment=RGB(32,132,72),literal=RGB(173,70,30),moduleColor=RGB(27,100,176),numberColor=RGB(0,110,110);
static void error(const wstring& s){MessageBoxW(mainWindow,s.c_str(),L"Lumino Studio",MB_OK|MB_ICONERROR);}
static wstring decode(const string& s,bool strict=false){
    if(s.empty())return {};
    DWORD flag=strict?MB_ERR_INVALID_CHARS:0;
    int n=MultiByteToWideChar(CP_UTF8,flag,s.data(),int(s.size()),nullptr,0);
    if(!n)throw std::runtime_error("Invalid UTF-8");
    wstring r(n,L'\0');MultiByteToWideChar(CP_UTF8,flag,s.data(),int(s.size()),r.data(),n);return r;
}
static string encode(const wstring& s){
    if(s.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    if(!n)throw std::runtime_error("Invalid Unicode");
    string r(n,'\0');WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);return r;
}
static wstring richText(HWND w){
    GETTEXTLENGTHEX l{GTL_NUMCHARS|GTL_PRECISE,1200};auto n=SendMessageW(w,EM_GETTEXTLENGTHEX,reinterpret_cast<WPARAM>(&l),0);
    if(n<0||n>int(maxFile)*2)throw std::runtime_error("Text too large");
    wstring s(size_t(n)+2,L'\0');GETTEXTEX g{DWORD(s.size()*sizeof(wchar_t)),GT_DEFAULT,1200,nullptr,nullptr};
    auto count=SendMessageW(w,EM_GETTEXTEX,reinterpret_cast<WPARAM>(&g),reinterpret_cast<LPARAM>(s.data()));
    if(count<0)throw std::runtime_error("Cannot read editor");s.resize(size_t(count));return s;
}
static wstring lf(wstring s){
    wstring r;for(size_t i=0;i<s.size();++i){if(s[i]==L'\r'){if(i+1<s.size()&&s[i+1]==L'\n')++i;r+=L'\n';}else r+=s[i];}return r;
}
static wstring crlf(const wstring& s){wstring r;for(wchar_t c:lf(s)){if(c==L'\n')r+=L'\r';r+=c;}return r;}
static void title(){
    wstring name=document.empty()?L"Untitled.lmno":document.filename().wstring();
    wstring t=(dirty?L"* ":L"")+name+L" - Lumino Studio 1.0";SetWindowTextW(mainWindow,t.c_str());
}
static void statusText(const wstring& message=L""){
    CHARRANGE sel{};SendMessageW(editor,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&sel));
    auto line=SendMessageW(editor,EM_EXLINEFROMCHAR,0,sel.cpMin);
    auto start=SendMessageW(editor,EM_LINEINDEX,line,0);
    wstring s=L"Ln "+std::to_wstring(line+1)+L", Col "+std::to_wstring(sel.cpMin-start+1)+L"   |   UTF-8   |   Lumino 2.4.56";
    if(!message.empty())s+=L"   |   "+message;
    SetWindowTextW(status,s.c_str());
}
static bool ident(wchar_t c){return iswalnum(c)||c==L'_';}
struct Span{LONG a,b;COLORREF color;};
static std::vector<Span> scan(const wstring& s){
    const static std::set<wstring> words={L"var",L"const",L"tmp",L"global",L"list",L"dict",L"tuple",L"set",L"if",L"else",L"while",L"for",L"in",L"break",L"continue",L"return",L"try",L"except",L"finally",L"raise",L"assert",L"switch",L"case",L"default",L"enum",L"pass",L"addm",L"as",L"from",L"use",L"defin",L"class",L"defclass",L"extends",L"lambda",L"function",L"self",L"AND",L"OR",L"NOT",L"BAND",L"BOR",L"BNOT",L"XOR",L"LSHIFT",L"RSHIFT"};
    const static std::set<wstring> types={L"int",L"float",L"bool",L"string",L"str",L"char",L"byte",L"bytes",L"lst",L"dct",L"complex",L"any",L"VOID",L"void",L"TRUE",L"FALSE",L"NULL"};
    std::vector<Span> spans;
    auto put=[&](size_t a,size_t b,COLORREF c){spans.push_back({LONG(a),LONG(b),c});};
    for(size_t i=0;i<s.size();){
        size_t b=i;wchar_t c=s[i];
        if(c==L'^'){++i;while(i<s.size()&&s[i]!=L'^')++i;if(i<s.size())++i;put(b,i,comment);}
        else if(c==L'"'||c==L'\''){++i;while(i<s.size()){if(s[i]==L'\\'&&i+1<s.size()){i+=2;continue;}if(s[i++]==c)break;}put(b,i,literal);}
        else if(c==L'/'&&i+1<s.size()&&s[i+1]==L'/'){i+=2;while(i+1<s.size()&&!(s[i]==L'/'&&s[i+1]==L'/')&&s[i]!=L'\r'&&s[i]!=L'\n')++i;if(i+1<s.size()&&s[i]==L'/'&&s[i+1]==L'/')i+=2;put(b,i,moduleColor);}
        else if(c==L'#'){++i;while(i<s.size()&&s[i]!=L'#'&&s[i]!=L'\r'&&s[i]!=L'\n')++i;if(i<s.size()&&s[i]==L'#')++i;put(b,i,moduleColor);}
        else if(iswdigit(c)){++i;while(i<s.size()&&(iswdigit(s[i])||s[i]==L'.'))++i;put(b,i,numberColor);}
        else if(ident(c)){++i;while(i<s.size()&&ident(s[i]))++i;auto w=s.substr(b,i-b);if(words.count(w))put(b,i,keyword);else if(types.count(w))put(b,i,typeColor);}
        else ++i;
    }return spans;
}
static void colorRange(LONG a,LONG b,COLORREF color){
    CHARRANGE range{a,b};SendMessageW(editor,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&range));
    CHARFORMAT2W f{};f.cbSize=sizeof(f);f.dwMask=CFM_COLOR;f.crTextColor=color;SendMessageW(editor,EM_SETCHARFORMAT,SCF_SELECTION,reinterpret_cast<LPARAM>(&f));
}
static void highlight(){
    if(painting||!editor)return;painting=true;highlightPending=false;
    try{
        auto s=richText(editor);auto spans=scan(s);
        if(s.size()>180000||spans.size()>20000){painting=false;return;}
        CHARRANGE selection{};SendMessageW(editor,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&selection));
        POINT scroll{};SendMessageW(editor,EM_GETSCROLLPOS,0,reinterpret_cast<LPARAM>(&scroll));
        auto modified=SendMessageW(editor,EM_GETMODIFY,0,0);
        auto events=SendMessageW(editor,EM_GETEVENTMASK,0,0);
        IRichEditOle* ole=nullptr;ITextDocument* tom=nullptr;
        static const GUID iid={0x8cc497c0,0xa1df,0x11ce,{0x80,0x98,0x00,0xaa,0x00,0x47,0xbe,0x5d}};
        if(SendMessageW(editor,EM_GETOLEINTERFACE,0,reinterpret_cast<LPARAM>(&ole))&&ole){ole->QueryInterface(iid,reinterpret_cast<void**>(&tom));ole->Release();}
        if(!tom){painting=false;return;} // do not damage undo history if TOM is unavailable
        tom->Undo(tomSuspend,nullptr);
        SendMessageW(editor,WM_SETREDRAW,FALSE,0);SendMessageW(editor,EM_SETEVENTMASK,0,0);
        colorRange(0,LONG(s.size()),normal);for(auto& x:spans)colorRange(x.a,x.b,x.color);
        SendMessageW(editor,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&selection));SendMessageW(editor,EM_SETSCROLLPOS,0,reinterpret_cast<LPARAM>(&scroll));
        SendMessageW(editor,EM_SETMODIFY,modified,0);SendMessageW(editor,EM_SETEVENTMASK,0,events);SendMessageW(editor,WM_SETREDRAW,TRUE,0);
        tom->Undo(tomResume,nullptr);tom->Release();InvalidateRect(editor,nullptr,FALSE);
    }catch(...){}
    painting=false;
}
static void setDocument(const wstring& s,const fs::path& path){
    painting=true;auto text=crlf(s);SetWindowTextW(editor,text.c_str());SendMessageW(editor,EM_EMPTYUNDOBUFFER,0,0);SendMessageW(editor,EM_SETMODIFY,FALSE,0);painting=false;
    document=path;dirty=false;title();highlight();statusText();
}
static fs::path dialog(bool save){
    wchar_t buffer[32768]{};if(save&&!document.empty()){auto name=document.filename().wstring();wcsncpy(buffer,name.c_str(),32767);}
    OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=mainWindow;o.lpstrFile=buffer;o.nMaxFile=32768;o.lpstrFilter=L"Lumino files (*.lmno)\0*.lmno\0All files (*.*)\0*.*\0\0";o.lpstrDefExt=L"lmno";
    o.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&o):GetOpenFileNameW(&o))return fs::path(buffer);return {};
}
static bool saveFile(bool as=false){
    auto path=(as||document.empty())?dialog(true):document;if(path.empty())return false;
    try{
        auto bytes=encode(lf(richText(editor)));
        std::ofstream f(path,std::ios::binary|std::ios::trunc);if(!f)throw std::runtime_error("Cannot open file");f.write(bytes.data(),bytes.size());f.close();if(!f)throw std::runtime_error("Write failed");
        document=path;dirty=false;title();statusText(L"Saved");return true;
    }catch(...){error(L"Unable to save the file.");return false;}
}
static bool confirmSave(){
    if(!dirty)return true;int r=MessageBoxW(mainWindow,L"Save changes to the current file?",L"Lumino Studio",MB_YESNOCANCEL|MB_ICONQUESTION);
    return r==IDNO||(r==IDYES&&saveFile());
}
static void openFile(fs::path p={}){
    if(!confirmSave())return;if(p.empty())p=dialog(false);if(p.empty())return;
    try{
        if(fs::file_size(p)>maxFile)throw std::runtime_error("File too large");
        std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Cannot open");
        string s((std::istreambuf_iterator<char>(f)),{});if(s.compare(0,3,"\xef\xbb\xbf")==0)s.erase(0,3);
        if(s.find('\0')!=string::npos)throw std::runtime_error("Binary file");
        setDocument(decode(s,true),p);
    }catch(...){error(L"Unable to open file. It must be UTF-8 text, at most 2 MB.");}
}
static wstring quote(const wstring& s){
    wstring out=L"\"";size_t slashes=0;
    for(wchar_t c:s){if(c==L'\\'){++slashes;continue;}if(c==L'"'){out.append(slashes*2+1,L'\\');out+=c;}else{out.append(slashes,L'\\');out+=c;}slashes=0;}
    out.append(slashes*2,L'\\');return out+L"\"";
}
static void closeHandle(HANDLE& h){if(h){CloseHandle(h);h=nullptr;}}
static void showOutput(){
    try{auto w=crlf(decode(captured));if(outputTruncated)w+=L"\r\n[Output limit reached; remaining output discarded.]";SetWindowTextW(output,w.c_str());SendMessageW(output,EM_SETSEL,WPARAM(-1),LPARAM(-1));SendMessageW(output,EM_SCROLLCARET,0,0);}catch(...){}
}
static void appendLog(const string& s){if(captured.size()<maxOutput)captured.append(s,0,std::min(s.size(),maxOutput-captured.size()));if(captured.size()>=maxOutput)outputTruncated=true;}
static void drain(){
    if(!child)return;bool changed=false;
    for(int round=0;round<32&&pipeRead;++round){DWORD avail=0;if(!PeekNamedPipe(pipeRead,nullptr,0,nullptr,&avail,nullptr)||!avail)break;char buf[8192];DWORD n=0;if(!ReadFile(pipeRead,buf,std::min<DWORD>(avail,sizeof(buf)),&n,nullptr)||!n)break;appendLog(string(buf,n));changed=true;}
    if(WaitForSingleObject(child,0)==WAIT_OBJECT_0){
        DWORD avail=0;if(pipeRead&&PeekNamedPipe(pipeRead,nullptr,0,nullptr,&avail,nullptr)&&avail){if(changed)showOutput();return;}
        DWORD code=0;GetExitCodeProcess(child,&code);appendLog("\n[Process exited: "+std::to_string(code)+"]\n");
        closeHandle(pipeRead);closeHandle(pipeInput);closeHandle(child);closeHandle(childJob);changed=true;statusText(L"Process finished");
    }
    if(changed)showOutput();
}
static void stopChild(){
    if(child){if(childJob)TerminateJobObject(childJob,1);else TerminateProcess(child,1);closeHandle(pipeInput);statusText(L"Stopping...");}
}
static void launch(bool check){
    if(child){error(L"A process is already running. Stop it first.");return;}
    if((dirty||document.empty())&&!saveFile())return;
    if(document.extension()!=L".lmno"&&document.extension()!=L".LMNO"){error(L"Save as a .lmno file before running.");return;}
    fs::path exe=home/L"lumino.exe";if(!fs::exists(exe)){error(L"lumino.exe is missing from this distribution.");return;}
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};HANDLE write=nullptr,readIn=nullptr;
    if(!CreatePipe(&pipeRead,&write,&sa,0)||!CreatePipe(&readIn,&pipeInput,&sa,0)){
        closeHandle(pipeRead);closeHandle(write);closeHandle(readIn);closeHandle(pipeInput);error(L"Cannot create process pipes.");return;
    }
    SetHandleInformation(pipeRead,HANDLE_FLAG_INHERIT,0);SetHandleInformation(pipeInput,HANDLE_FLAG_INHERIT,0);
    STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdOutput=write;si.hStdError=write;si.hStdInput=readIn;
    PROCESS_INFORMATION pi{};
    wstring cmd=quote(exe.wstring())+(check?L" check ":L" ")+quote(document.wstring());auto cwd=document.parent_path().wstring();
    BOOL ok=CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,cwd.c_str(),&si,&pi);
    closeHandle(write);closeHandle(readIn);
    if(!ok){closeHandle(pipeRead);closeHandle(pipeInput);error(L"Cannot start lumino.exe.");return;}
    child=pi.hProcess;childJob=CreateJobObjectW(nullptr,nullptr);
    if(childJob){JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;if(!SetInformationJobObject(childJob,JobObjectExtendedLimitInformation,&lim,sizeof(lim))||!AssignProcessToJobObject(childJob,child))closeHandle(childJob);}
    ResumeThread(pi.hThread);CloseHandle(pi.hThread);
    captured=check?"[Syntax check]\n":"[Run: stdin closed; use Shell for interactive programs]\n";outputTruncated=false;closeHandle(pipeInput);showOutput();statusText(check?L"Checking...":L"Running...");
}
static void external(bool lpm){
    fs::path exe=home/L"lumino.exe";wstring command;
    if(lpm){wchar_t sys[MAX_PATH]{};GetSystemDirectoryW(sys,MAX_PATH);exe=fs::path(sys)/L"cmd.exe";command=quote(exe.wstring())+L" /D /K";}
    else command=quote(exe.wstring());
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};auto cwd=(lpm||document.empty()?home:document.parent_path()).wstring();
    if(CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NEW_CONSOLE,nullptr,cwd.c_str(),&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}else error(L"Cannot open console.");
}
static void findNext(){
    int n=GetWindowTextLengthW(searchBox);if(!n)return;wstring needle(n+1,L'\0');GetWindowTextW(searchBox,needle.data(),n+1);needle.resize(n);
    auto s=richText(editor);CHARRANGE r{};SendMessageW(editor,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&r));size_t p=s.find(needle,size_t(std::max<LONG>(0,r.cpMax)));if(p==wstring::npos)p=s.find(needle);
    if(p==wstring::npos){statusText(L"No match");return;}r={LONG(p),LONG(p+needle.size())};SendMessageW(editor,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&r));SetFocus(editor);SendMessageW(editor,EM_SCROLLCARET,0,0);statusText(L"Match");
}
static void fonts(){
    HFONT previous=codeFont;HDC dc=GetDC(mainWindow);int dpi=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(mainWindow,dc);
    codeFont=CreateFontW(-MulDiv(fontSize,dpi,96),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FIXED_PITCH|FF_MODERN,L"Consolas");
    for(HWND w:{editor,output}){SendMessageW(w,WM_SETFONT,reinterpret_cast<WPARAM>(codeFont),TRUE);CHARFORMAT2W f{};f.cbSize=sizeof(f);f.dwMask=CFM_FACE|CFM_SIZE;f.yHeight=fontSize*15;wcscpy(f.szFaceName,L"Consolas");SendMessageW(w,EM_SETCHARFORMAT,SCF_DEFAULT,reinterpret_cast<LPARAM>(&f));}
    if(previous)DeleteObject(previous);
}
static LRESULT CALLBACK editorProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_PASTE){SendMessageW(h,EM_PASTESPECIAL,CF_UNICODETEXT,0);return 0;}
    if(m==WM_CHAR&&w==L'\t'){SendMessageW(h,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(L"    "));return 0;}
    if(m==WM_CHAR&&w==L'\r'){
        try{auto s=richText(h);CHARRANGE r{};SendMessageW(h,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&r));size_t pos=std::min<size_t>(size_t(std::max<LONG>(0,r.cpMin)),s.size()),start=pos;while(start>0&&s[start-1]!=L'\r'&&s[start-1]!=L'\n')--start;wstring indent;for(size_t i=start;i<pos&&(s[i]==L' '||s[i]==L'\t');++i)indent+=s[i];size_t end=pos;while(end>start&&iswspace(s[end-1]))--end;if(end>start&&s[end-1]==L'{')indent+=L"    ";wstring insertion=L"\r"+indent;SendMessageW(h,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(insertion.c_str()));return 0;}catch(...){}
    }return DefSubclassProc(h,m,w,l);
}
static HWND make(const wchar_t* cls,const wchar_t* caption,DWORD style,int id,DWORD ex=0){return CreateWindowExW(ex,cls,caption,WS_CHILD|WS_VISIBLE|style,0,0,1,1,mainWindow,reinterpret_cast<HMENU>(INT_PTR(id)),instance,nullptr);}
static void menuItem(HMENU h,int id,const wchar_t* name){AppendMenuW(h,MF_STRING,id,name);}
static HMENU menus(){
    HMENU m=CreateMenu(),f=CreatePopupMenu(),e=CreatePopupMenu(),r=CreatePopupMenu(),v=CreatePopupMenu();
    menuItem(f,NEW,L"&New\tCtrl+N");menuItem(f,OPEN,L"&Open...\tCtrl+O");menuItem(f,SAVE,L"&Save\tCtrl+S");menuItem(f,SAVEAS,L"Save &as...");menuItem(f,QUIT,L"Exit");
    menuItem(e,UNDO,L"Undo\tCtrl+Z");menuItem(e,REDO,L"Redo\tCtrl+Y");menuItem(e,CUT,L"Cut\tCtrl+X");menuItem(e,COPY,L"Copy\tCtrl+C");menuItem(e,PASTE,L"Paste\tCtrl+V");menuItem(e,SELECTALL,L"Select all\tCtrl+A");menuItem(e,FIND,L"Find next\tCtrl+F");
    menuItem(r,CHECK,L"Check syntax\tF4");menuItem(r,RUN,L"Run module\tF5");menuItem(r,STOP,L"Stop\tF6");menuItem(r,SHELL,L"Lumino interactive shell");menuItem(r,LPM,L"LPM terminal");menuItem(r,CLEAR,L"Clear output");
    menuItem(v,ZOOMIN,L"Larger text");menuItem(v,ZOOMOUT,L"Smaller text");menuItem(v,ABOUT,L"About");
    AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(f),L"&File");AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(e),L"&Edit");AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(r),L"&Run");AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(v),L"&View");return m;
}
static int dp(int n){using Fn=UINT(WINAPI*)(HWND);static auto f=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));return MulDiv(n,f?f(mainWindow):96,96);}
static void layout(){
    RECT r{};GetClientRect(mainWindow,&r);int w=std::max(1,int(r.right)),h=std::max(1,int(r.bottom));int x=dp(8);
    for(auto b:buttons){MoveWindow(b,x,dp(8),dp(79),dp(30),TRUE);x+=dp(84);}
    MoveWindow(searchBox,dp(8),dp(44),std::max(dp(100),w-dp(120)),dp(27),TRUE);
    HWND find=GetDlgItem(mainWindow,FIND);MoveWindow(find,w-dp(104),dp(44),dp(96),dp(27),TRUE);
    int top=dp(79),foot=dp(26),available=std::max(dp(80),h-top-foot-dp(10)),console=std::max(dp(75),available/4),code=std::max(1,available-console-dp(6));
    MoveWindow(editor,dp(8),top,std::max(1,w-dp(16)),code,TRUE);
    MoveWindow(output,dp(8),top+code+dp(6),std::max(1,w-dp(16)),console,TRUE);
    MoveWindow(status,dp(8),h-foot,std::max(1,w-dp(16)),foot,TRUE);
}
static int selfTest(){
    if(scan(L"var x:(int)=42 ^comment^ \"hello\" //math//").size()!=6)return 11;
    auto s=richText(editor);auto spans=scan(s);if(spans.empty()||spans[0].a!=0||spans[0].color!=keyword)return 12;
    CHARRANGE sel{0,4};SendMessageW(editor,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&sel));
    CHARFORMAT2W f{};f.cbSize=sizeof(f);SendMessageW(editor,EM_GETCHARFORMAT,SCF_SELECTION,reinterpret_cast<LPARAM>(&f));if(!(f.dwMask&CFM_COLOR)||f.crTextColor!=keyword)return 13;
    fs::path test=home/(L"studio-test-"+std::to_wstring(GetCurrentProcessId())+L".lmno");
    setDocument(L"addm //lumlan//\nlumlan.init()\nlumlan.cprint(\"Studio OK\\n\")\n",test);
    dirty=true;if(!saveFile())return 14;
    auto runTest=[&](bool check,const string& needle){launch(check);if(!child)return false;for(int i=0;i<200&&child;++i){Sleep(50);drain();}if(child){stopChild();return false;}return captured.find(needle)!=string::npos&&captured.find("[Process exited: 0]")!=string::npos;};
    bool ok=runTest(true,"Syntax OK")&&runTest(false,"Studio OK");std::error_code ec;fs::remove(test,ec);return ok?0:15;
}
static void command(int id){
    HWND focused=GetFocus();HWND editTarget=(focused==searchBox||focused==output)?focused:editor;
    switch(id){
    case NEW:if(confirmSave())setDocument(L"",{});break;case OPEN:openFile();break;case SAVE:saveFile();break;case SAVEAS:saveFile(true);break;case QUIT:SendMessageW(mainWindow,WM_CLOSE,0,0);break;
    case UNDO:SendMessageW(editTarget,WM_UNDO,0,0);break;case REDO:SendMessageW(editTarget,EM_REDO,0,0);break;case CUT:SendMessageW(editTarget,WM_CUT,0,0);break;case COPY:SendMessageW(editTarget,WM_COPY,0,0);break;case PASTE:SendMessageW(editTarget,WM_PASTE,0,0);break;case SELECTALL:SendMessageW(editTarget,EM_SETSEL,0,-1);break;
    case FIND:if(focused!=searchBox&&GetWindowTextLengthW(searchBox)==0)SetFocus(searchBox);else findNext();break;
    case CHECK:launch(true);break;case RUN:launch(false);break;case STOP:stopChild();break;case SHELL:external(false);break;case LPM:external(true);break;case CLEAR:captured.clear();outputTruncated=false;showOutput();break;
    case ZOOMIN:case ZOOMOUT:{fontSize=std::clamp(fontSize+(id==ZOOMIN?1:-1),10,32);SendMessageW(editor,EM_SETZOOM,fontSize,15);SendMessageW(output,EM_SETZOOM,fontSize,15);break;}
    case ABOUT:MessageBoxW(mainWindow,L"Lumino Studio 1.0\nNative C++ / Win32 / RichEdit\nLumino 2.4.56 included.",L"About",MB_OK);break;
    }
}
static LRESULT CALLBACK wnd(HWND h,UINT m,WPARAM w,LPARAM l){
    try{
        switch(m){
        case WM_CREATE:{
            mainWindow=h;uiFont=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
            const std::pair<int,const wchar_t*> items[]={{NEW,L"New"},{OPEN,L"Open"},{SAVE,L"Save"},{CHECK,L"Check"},{RUN,L"Run"},{STOP,L"Stop"},{SHELL,L"Shell"},{LPM,L"LPM"}};
            for(auto& p:items){auto b=make(L"BUTTON",p.second,BS_PUSHBUTTON,p.first);buttons.push_back(b);SendMessageW(b,WM_SETFONT,reinterpret_cast<WPARAM>(uiFont),TRUE);}
            searchBox=make(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,SEARCH,WS_EX_CLIENTEDGE);SendMessageW(searchBox,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Find text..."));auto find=make(L"BUTTON",L"Find next",BS_PUSHBUTTON,FIND);
            editor=make(MSFTEDIT_CLASS,L"",ES_MULTILINE|ES_WANTRETURN|ES_AUTOVSCROLL|ES_AUTOHSCROLL|WS_VSCROLL|WS_HSCROLL|WS_TABSTOP,EDIT,WS_EX_CLIENTEDGE);
            output=make(MSFTEDIT_CLASS,L"",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL,OUTPUT,WS_EX_CLIENTEDGE);
            status=make(L"STATIC",L"",SS_LEFT,STATUS);
            if(!editor||!output)throw std::runtime_error("RichEdit creation failed");
            for(auto c:{status,searchBox,find})SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(uiFont),TRUE);
            SendMessageW(editor,EM_EXLIMITTEXT,0,maxFile);SendMessageW(output,EM_EXLIMITTEXT,0,maxOutput*2);
            SendMessageW(editor,EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SELCHANGE);SendMessageW(editor,EM_SETOPTIONS,ECOOP_OR,ECO_NOHIDESEL);
            SetWindowSubclass(editor,editorProc,1,0);fonts();DragAcceptFiles(h,TRUE);SetTimer(h,1,100,nullptr);setDocument(L"addm //lumlan//\nlumlan.init()\n\nlumlan.cprint(\"Hello Lumino!\\n\")\n",{});SetFocus(editor);return 0;}
        case WM_SIZE:if(editor)layout();return 0;
        case WM_GETMINMAXINFO:{auto p=reinterpret_cast<MINMAXINFO*>(l);p->ptMinTrackSize={dp(760),dp(450)};return 0;}
        case WM_DPICHANGED:{auto r=reinterpret_cast<RECT*>(l);SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);fonts();layout();highlight();return 0;}
        case WM_COMMAND:if(LOWORD(w)==EDIT&&HIWORD(w)==EN_CHANGE){if(!painting){dirty=true;highlightPending=true;title();}return 0;}if(LOWORD(w)!=SEARCH&&LOWORD(w)!=OUTPUT)command(LOWORD(w));return 0;
        case WM_NOTIFY:if(reinterpret_cast<NMHDR*>(l)->idFrom==EDIT&&reinterpret_cast<NMHDR*>(l)->code==EN_SELCHANGE&&!painting)statusText();return 0;
        case WM_TIMER:if(highlightPending)highlight();drain();return 0;
        case WM_DROPFILES:{HDROP d=reinterpret_cast<HDROP>(w);UINT n=DragQueryFileW(d,0,nullptr,0);wstring p(n+1,L'\0');DragQueryFileW(d,0,p.data(),n+1);p.resize(n);DragFinish(d);openFile(fs::path(p));return 0;}
        case WM_CLOSE:if(!confirmSave())return 0;if(child){if(MessageBoxW(h,L"Stop running process and exit?",L"Lumino Studio",MB_YESNO)!=IDYES)return 0;stopChild();}DestroyWindow(h);return 0;
        case WM_DESTROY:KillTimer(h,1);closeHandle(pipeRead);closeHandle(pipeInput);closeHandle(childJob);closeHandle(child);if(codeFont)DeleteObject(codeFont);PostQuitMessage(0);return 0;
        }
    }catch(...){if(m==WM_CREATE)return -1;error(L"An editor operation failed.");}
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int show){
    instance=h;using DPI=BOOL(WINAPI*)(HANDLE);auto dpi=reinterpret_cast<DPI>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"));if(dpi)dpi(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
    wchar_t exe[32768]{};DWORD len=GetModuleFileNameW(nullptr,exe,32768);if(!len||len>=32768)return 1;home=fs::path(exe).parent_path();
    SetEnvironmentVariableW(L"LUMINO_HOME",home.c_str());DWORD size=GetEnvironmentVariableW(L"PATH",nullptr,0);wstring path(size,L'\0');if(size){GetEnvironmentVariableW(L"PATH",path.data(),size);path.resize(wcslen(path.c_str()));}path=home.wstring()+L";"+path;SetEnvironmentVariableW(L"PATH",path.c_str());
    rich=LoadLibraryW(L"Msftedit.dll");if(!rich){error(L"Windows RichEdit is unavailable.");return 1;}
    INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&cc);
    WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=wnd;wc.hInstance=h;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);wc.lpszClassName=L"LuminoStudioWindow";
    if(!RegisterClassExW(&wc))return 1;
    HWND w=CreateWindowExW(0,wc.lpszClassName,L"Lumino Studio",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1150,760,nullptr,menus(),h,nullptr);if(!w)return 1;
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(argv&&argc>1&&wstring(argv[1])==L"--self-test"){LocalFree(argv);int result=selfTest();DestroyWindow(w);FreeLibrary(rich);return result;}if(argv&&argc>1)openFile(fs::path(argv[1]));if(argv)LocalFree(argv);
    ACCEL keys[]={{FVIRTKEY|FCONTROL,'N',NEW},{FVIRTKEY|FCONTROL,'O',OPEN},{FVIRTKEY|FCONTROL,'S',SAVE},{FVIRTKEY|FCONTROL|FSHIFT,'S',SAVEAS},{FVIRTKEY|FCONTROL,'F',FIND},{FVIRTKEY,VK_F4,CHECK},{FVIRTKEY,VK_F5,RUN},{FVIRTKEY,VK_F6,STOP}};
    auto accel=CreateAcceleratorTableW(keys,sizeof(keys)/sizeof(keys[0]));ShowWindow(w,show);UpdateWindow(w);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(!TranslateAcceleratorW(w,accel,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}DestroyAcceleratorTable(accel);FreeLibrary(rich);return int(msg.wParam);
}
