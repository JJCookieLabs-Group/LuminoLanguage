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
#include <climits>
#include <memory>
namespace fs=std::filesystem;
using std::wstring;using std::string;
enum { NEW=100,OPEN,SAVE,SAVEAS,QUIT,UNDO,REDO,CUT,COPY,PASTE,SELECTALL,FIND,CHECK,RUN,STOP,SHELL,LPM,CLEAR,ZOOMIN,ZOOMOUT,ABOUT,SHOWSHELL,NATIVECONSOLE,SENDINPUT,EOF_INPUT,CLOSESHELL,EDIT=201,OUTPUT,STATUS,INPUT_CONTROL,SHELLSTATUS };
static HWND mainWindow,editor,output,status,shellWindow,shellInput,shellStatus,shellLabel,findWindow;
static UINT findMessage;
static FINDREPLACEW findData{};
static wchar_t findBuffer[512]{};
static HFONT uiFont,codeFont;
static HINSTANCE instance;
static HMODULE rich;
static HANDLE inputThread=nullptr;
static bool testing=false;
static wstring testError;
static fs::path home,document;
static wstring runtimeLabel=L"Lumino";
static bool dirty=false,painting=false,highlightPending=false;
static int fontSize=16;
static HANDLE child=nullptr,pipeRead=nullptr,pipeInput=nullptr,childJob=nullptr;
static string captured,exitNote;
static bool outputTruncated=false;
static const size_t maxOutput=2*1024*1024,maxFile=2*1024*1024;
static const COLORREF normal=RGB(30,34,41),keyword=RGB(143,43,119),typeColor=RGB(19,87,163),comment=RGB(133,105,73),literal=RGB(0,127,70),moduleColor=RGB(40,102,152),numberColor=RGB(168,76,15);
static void error(const wstring& s){if(testing){testError=s;return;}MessageBoxW(mainWindow,s.c_str(),L"Lumino Studio",MB_OK|MB_ICONERROR);}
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
    wstring t=(dirty?L"* ":L"")+name+L" - Lumino Studio";SetWindowTextW(mainWindow,t.c_str());
}
static void statusText(const wstring& message=L""){
    if(!editor||!status)return;
    CHARRANGE sel{};SendMessageW(editor,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&sel));
    auto line=SendMessageW(editor,EM_EXLINEFROMCHAR,0,sel.cpMin);
    auto start=SendMessageW(editor,EM_LINEINDEX,line,0);
    wstring pos=L"Ln: "+std::to_wstring(line+1)+L"   Col: "+std::to_wstring(sel.cpMin-start+1);
    wstring info=message.empty()?L"UTF-8  |  "+runtimeLabel:message;
    SendMessageW(status,SB_SETTEXTW,0,reinterpret_cast<LPARAM>(info.c_str()));
    SendMessageW(status,SB_SETTEXTW,1,reinterpret_cast<LPARAM>(pos.c_str()));
}
static bool ident(wchar_t c){return iswalnum(c)||c==L'_';}
struct Span{LONG a,b;COLORREF color;};
static std::vector<Span> scan(const wstring& s){
    const static std::set<wstring> words={L"var",L"const",L"tmp",L"global",L"list",L"dict",L"tuple",L"set",L"if",L"else",L"while",L"for",L"in",L"break",L"continue",L"return",L"try",L"except",L"finally",L"raise",L"assert",L"switch",L"case",L"default",L"enum",L"pass",L"addm",L"as",L"from",L"use",L"load",L"defin",L"class",L"defclass",L"extends",L"lambda",L"function",L"self",L"AND",L"OR",L"NOT",L"BAND",L"BOR",L"BNOT",L"XOR",L"LSHIFT",L"RSHIFT"};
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
        auto s=richText(editor);if(s.size()>180000){painting=false;return;}auto spans=scan(s);
        if(spans.size()>20000){painting=false;return;}
        CHARRANGE selection{};SendMessageW(editor,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&selection));
        POINT scroll{};SendMessageW(editor,EM_GETSCROLLPOS,0,reinterpret_cast<LPARAM>(&scroll));
        auto modified=SendMessageW(editor,EM_GETMODIFY,0,0);
        auto events=SendMessageW(editor,EM_GETEVENTMASK,0,0);
        IRichEditOle* ole=nullptr;ITextDocument* tom=nullptr;
        static const GUID iid={0x8cc497c0,0xa1df,0x11ce,{0x80,0x98,0x00,0xaa,0x00,0x47,0xbe,0x5d}};
        if(SendMessageW(editor,EM_GETOLEINTERFACE,0,reinterpret_cast<LPARAM>(&ole))&&ole){ole->QueryInterface(iid,reinterpret_cast<void**>(&tom));ole->Release();}
        if(!tom){painting=false;return;} // do not damage undo history if TOM is unavailable
        if(FAILED(tom->Undo(tomSuspend,nullptr))){tom->Release();painting=false;return;}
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
static bool lmnoPath(const fs::path& path){
    auto ext=path.extension().wstring();
    std::transform(ext.begin(),ext.end(),ext.begin(),[](wchar_t c){return static_cast<wchar_t>(towlower(c));});
    return ext==L".lmno";
}
static void saveBytesAtomic(const fs::path& path,const string& bytes){
    if(bytes.size()>maxFile||bytes.find('\0')!=string::npos)throw std::runtime_error("File exceeds UTF-8 limit or contains NUL");
    DWORD attr=GetFileAttributesW(path.c_str());
    if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&(FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))throw std::runtime_error("File cannot be safely replaced");
    fs::path temp;HANDLE file=INVALID_HANDLE_VALUE;
    static unsigned serial=0;
    for(int attempt=0;attempt<32;++attempt){
        temp=path.parent_path()/(L".lumino-save-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(++serial)+L".tmp");
        file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file!=INVALID_HANDLE_VALUE)break;
        if(GetLastError()!=ERROR_FILE_EXISTS&&GetLastError()!=ERROR_ALREADY_EXISTS)throw std::runtime_error("Cannot create staged file");
    }
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create staged file");
    try{
        DWORD written=0;
        if(!bytes.empty()&&(!WriteFile(file,bytes.data(),DWORD(bytes.size()),&written,nullptr)||written!=bytes.size()))throw std::runtime_error("Write failed");
        if(!FlushFileBuffers(file))throw std::runtime_error("Flush failed");
        CloseHandle(file);file=INVALID_HANDLE_VALUE;
        if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot replace original file");
    }catch(...){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);DeleteFileW(temp.c_str());throw;}
}
static string readDocumentBytes(const fs::path& path){
    std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("Cannot open");
    string bytes(maxFile+1,'\0');f.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
    if(f.bad()||f.gcount()>static_cast<std::streamsize>(maxFile))throw std::runtime_error("Cannot read or file too large");
    bytes.resize(static_cast<size_t>(f.gcount()));
    if(bytes.compare(0,3,"\xef\xbb\xbf")==0)bytes.erase(0,3);
    if(bytes.find('\0')!=string::npos)throw std::runtime_error("Binary file");
    return bytes;
}
static bool saveFile(bool as=false){
    auto path=(as||document.empty())?dialog(true):document;if(path.empty())return false;
    try{
        path=fs::absolute(path).lexically_normal();
        auto bytes=encode(lf(richText(editor)));
        saveBytesAtomic(path,bytes);
        document=path;dirty=false;title();statusText(L"Saved");return true;
    }catch(...){error(L"Unable to save the file. Check permissions, available space and the 2 MB UTF-8 limit. The previous file is unchanged.");return false;}
}
static bool confirmSave(){
    if(!dirty)return true;int r=MessageBoxW(mainWindow,L"Save changes to the current file?",L"Lumino Studio",MB_YESNOCANCEL|MB_ICONQUESTION);
    return r==IDNO||(r==IDYES&&saveFile());
}
static void openFile(fs::path p={}){
    if(!confirmSave())return;if(p.empty())p=dialog(false);if(p.empty())return;
    try{
        p=fs::absolute(p).lexically_normal();
        setDocument(decode(readDocumentBytes(p),true),p);
    }catch(...){error(L"Unable to open file. It must be UTF-8 text, at most 2 MB.");}
}
static wstring quote(const wstring& s){
    wstring out=L"\"";size_t slashes=0;
    for(wchar_t c:s){if(c==L'\\'){++slashes;continue;}if(c==L'"'){out.append(slashes*2+1,L'\\');out+=c;}else{out.append(slashes,L'\\');out+=c;}slashes=0;}
    out.append(slashes*2,L'\\');return out+L"\"";
}
static void closeHandle(HANDLE& h){if(h){CloseHandle(h);h=nullptr;}}
static void showShell(){
    if(!testing&&shellWindow){ShowWindow(shellWindow,SW_SHOWNORMAL);SetForegroundWindow(shellWindow);}
}
static void shellState(const wchar_t* message){
    if(shellStatus)SendMessageW(shellStatus,SB_SETTEXTW,0,reinterpret_cast<LPARAM>(message));
    if(shellInput)EnableWindow(shellInput,child&&pipeInput&&!inputThread);
}
static void showOutput(){
    try{auto w=crlf(decode(captured));if(outputTruncated)w+=L"\r\n[Output limit reached; remaining output discarded.]";w+=crlf(decode(exitNote));std::replace(w.begin(),w.end(),L'\0',L'\u2400');SetWindowTextW(output,w.c_str());SendMessageW(output,EM_SETSEL,LONG_MAX,LONG_MAX);SendMessageW(output,EM_SCROLLCARET,0,0);}catch(...){}
}
static bool appendLog(const string& s){
    auto count=std::min(s.size(),maxOutput-captured.size());bool changed=count!=0;
    if(count)captured.append(s,0,count);
    if(count<s.size()&&!outputTruncated){outputTruncated=true;changed=true;}
    return changed;
}
static void drain(){
    if(inputThread&&WaitForSingleObject(inputThread,0)==WAIT_OBJECT_0){
        DWORD result=0;GetExitCodeThread(inputThread,&result);closeHandle(inputThread);
        if(result)closeHandle(pipeInput);
        shellState(!child?L"Ready":result?L"Input unavailable":L"Running");
    }
    if(!child)return;bool changed=false;
    // Closing a kill-on-close job when its main process exits stops descendants
    // before draining their remaining output; do not wait indefinitely for EOF.
    bool finished=WaitForSingleObject(child,0)==WAIT_OBJECT_0;
    if(finished)closeHandle(childJob);
    for(int round=0;round<32&&pipeRead;++round){DWORD avail=0;if(!PeekNamedPipe(pipeRead,nullptr,0,nullptr,&avail,nullptr)||!avail)break;char buf[8192];DWORD n=0;if(!ReadFile(pipeRead,buf,std::min<DWORD>(avail,sizeof(buf)),&n,nullptr)||!n)break;changed=appendLog(string(buf,n))||changed;}
    if(finished){
        DWORD code=0;if(GetExitCodeProcess(child,&code))exitNote="\n[Process exited: "+std::to_string(code)+"]\n";else exitNote="\n[Process exited; exit code unavailable]\n";
        if(inputThread)CancelSynchronousIo(inputThread);
        closeHandle(pipeRead);closeHandle(pipeInput);closeHandle(child);changed=true;statusText(L"Process finished");shellState(L"Ready");
    }
    if(changed)showOutput();
}
static void stopChild(){
    if(child){if(!childJob||!TerminateJobObject(childJob,1))TerminateProcess(child,1);if(inputThread)CancelSynchronousIo(inputThread);closeHandle(pipeInput);statusText(L"Stopping...");shellState(L"Stopping...");}
}
static void launch(bool check,bool repl=false){
    if(child||inputThread){showShell();error(L"A process is already running. Stop it first (F6).");return;}
    if(!repl&&(dirty||document.empty())&&!saveFile())return;
    if(!repl&&!lmnoPath(document)){error(L"Save as a .lmno file before running.");return;}
    fs::path exe=home/L"lumino.exe";if(!fs::exists(exe)){error(L"lumino.exe is missing from this distribution.");return;}
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};HANDLE write=nullptr,readIn=nullptr;
    if(!CreatePipe(&pipeRead,&write,&sa,0)||!CreatePipe(&readIn,&pipeInput,&sa,0)){
        closeHandle(pipeRead);closeHandle(write);closeHandle(readIn);closeHandle(pipeInput);error(L"Cannot create process pipes.");return;
    }
    SetHandleInformation(pipeRead,HANDLE_FLAG_INHERIT,0);SetHandleInformation(pipeInput,HANDLE_FLAG_INHERIT,0);
    STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdOutput=write;si.hStdError=write;si.hStdInput=readIn;
    PROCESS_INFORMATION pi{};
    wstring cmd=quote(exe.wstring());if(!repl)cmd+=(check?L" check ":L" ")+quote(document.wstring());auto cwd=(document.empty()?home:document.parent_path()).wstring();
    BOOL ok=CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,cwd.c_str(),&si,&pi);
    closeHandle(write);closeHandle(readIn);
    if(!ok){closeHandle(pipeRead);closeHandle(pipeInput);error(L"Cannot start lumino.exe.");return;}
    child=pi.hProcess;childJob=CreateJobObjectW(nullptr,nullptr);
    if(childJob){JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;if(!SetInformationJobObject(childJob,JobObjectExtendedLimitInformation,&lim,sizeof(lim))||!AssignProcessToJobObject(childJob,child))closeHandle(childJob);}
    if(ResumeThread(pi.hThread)==DWORD(-1)){
        TerminateProcess(child,1);CloseHandle(pi.hThread);closeHandle(pipeRead);closeHandle(pipeInput);closeHandle(childJob);closeHandle(child);error(L"Cannot resume lumino.exe.");return;
    }CloseHandle(pi.hThread);
    if(!exitNote.empty()){appendLog(exitNote);exitNote.clear();}
    if(outputTruncated||captured.size()>=maxOutput){captured.clear();outputTruncated=false;}
    if(!captured.empty())appendLog("\n");
    appendLog(repl?"Lumino interactive session\n":(check?"--- Check: ":"--- Run: ")+encode(document.wstring())+" ---\n");
    if(check)closeHandle(pipeInput);
    showOutput();shellState(check?L"Checking syntax":repl?L"Interactive session":L"Running");
    statusText(check?L"Checking...":L"Running...");showShell();
    if(!testing&&pipeInput)SetFocus(shellInput);
}
struct InputWrite {HANDLE pipe;string data;};
static DWORD WINAPI writeInput(void* ptr){
    std::unique_ptr<InputWrite> request(static_cast<InputWrite*>(ptr));DWORD written=0;
    BOOL ok=WriteFile(request->pipe,request->data.data(),DWORD(request->data.size()),&written,nullptr);
    CloseHandle(request->pipe);return ok&&written==request->data.size()?0:1;
}
static void sendInput(){
    if(!child||!pipeInput||inputThread)return;
    int n=GetWindowTextLengthW(shellInput);wstring line(n+1,L'\0');GetWindowTextW(shellInput,line.data(),n+1);line.resize(n);
    auto request=std::make_unique<InputWrite>();request->data=encode(line)+"\n";
    if(!DuplicateHandle(GetCurrentProcess(),pipeInput,GetCurrentProcess(),&request->pipe,0,FALSE,DUPLICATE_SAME_ACCESS))return;
    auto raw=request.release();inputThread=CreateThread(nullptr,0,writeInput,raw,0,nullptr);
    if(!inputThread){CloseHandle(raw->pipe);delete raw;return;}
    appendLog(encode(line)+"\n");SetWindowTextW(shellInput,L"");showOutput();shellState(L"Sending input...");

}
static void external(bool lpm){
    fs::path exe=home/L"lumino.exe";wstring command;
    if(lpm){wchar_t sys[MAX_PATH]{};GetSystemDirectoryW(sys,MAX_PATH);exe=fs::path(sys)/L"cmd.exe";command=quote(exe.wstring())+L" /D /K";}
    else command=quote(exe.wstring());
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};auto cwd=(lpm||document.empty()?home:document.parent_path()).wstring();
    if(CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NEW_CONSOLE,nullptr,cwd.c_str(),&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}else error(L"Cannot open console.");
}
static void findNext(){
    wstring needle=findBuffer;if(needle.empty())return;
    auto s=richText(editor);CHARRANGE r{};SendMessageW(editor,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&r));
    if(!(findData.Flags&FR_MATCHCASE)){auto lower=[](wchar_t c){return static_cast<wchar_t>(towlower(c));};std::transform(s.begin(),s.end(),s.begin(),lower);std::transform(needle.begin(),needle.end(),needle.begin(),lower);}
    size_t p=s.find(needle,size_t(std::max<LONG>(0,r.cpMax)));if(p==wstring::npos)p=s.find(needle);
    if(p==wstring::npos){statusText(L"No match");MessageBeep(MB_ICONASTERISK);return;}r={LONG(p),LONG(p+needle.size())};SendMessageW(editor,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&r));SendMessageW(editor,EM_SCROLLCARET,0,0);statusText(L"Match");
}
static void openFind(){
    if(findWindow){SetForegroundWindow(findWindow);return;}
    findData={};findData.lStructSize=sizeof(findData);findData.hwndOwner=mainWindow;findData.lpstrFindWhat=findBuffer;findData.wFindWhatLen=512;findData.Flags=FR_DOWN|FR_HIDEUPDOWN|FR_HIDEWHOLEWORD;
    findWindow=FindTextW(&findData);
}
static int dpFor(HWND h,int n){using Fn=UINT(WINAPI*)(HWND);static auto f=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));return MulDiv(n,h&&f?f(h):96,96);}
static void fonts(){
    HFONT previous=codeFont;
    codeFont=CreateFontW(-dpFor(mainWindow,16),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FIXED_PITCH|FF_MODERN,L"Consolas");
    for(HWND w:{editor,output})if(w){
        SendMessageW(w,WM_SETFONT,reinterpret_cast<WPARAM>(codeFont),TRUE);
        CHARFORMAT2W f{};f.cbSize=sizeof(f);f.dwMask=CFM_FACE|CFM_SIZE|CFM_COLOR;f.yHeight=240;f.crTextColor=w==output?RGB(28,78,157):normal;wcscpy(f.szFaceName,L"Consolas");
        SendMessageW(w,EM_SETCHARFORMAT,SCF_DEFAULT,reinterpret_cast<LPARAM>(&f));SendMessageW(w,EM_SETZOOM,fontSize,16);
    }
    if(shellInput)SendMessageW(shellInput,WM_SETFONT,reinterpret_cast<WPARAM>(codeFont),TRUE);
    if(previous)DeleteObject(previous);
}
static LRESULT CALLBACK editorProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_PASTE){SendMessageW(h,EM_PASTESPECIAL,CF_UNICODETEXT,0);return 0;}
    if(m==WM_CHAR&&w==L'\t'){SendMessageW(h,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(L"    "));return 0;}
    if(m==WM_CHAR&&w==L'\r'){
        try{auto s=richText(h);CHARRANGE r{};SendMessageW(h,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&r));size_t pos=std::min<size_t>(size_t(std::max<LONG>(0,r.cpMin)),s.size()),start=pos;while(start>0&&s[start-1]!=L'\r'&&s[start-1]!=L'\n')--start;wstring indent;for(size_t i=start;i<pos&&(s[i]==L' '||s[i]==L'\t');++i)indent+=s[i];size_t end=pos;while(end>start&&iswspace(s[end-1]))--end;if(end>start&&s[end-1]==L'{')indent+=L"    ";wstring insertion=L"\r"+indent;SendMessageW(h,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(insertion.c_str()));return 0;}catch(...){}
    }return DefSubclassProc(h,m,w,l);
}
static HWND make(HWND parent,const wchar_t* cls,const wchar_t* caption,DWORD style,int id,DWORD ex=0){return CreateWindowExW(ex,cls,caption,WS_CHILD|WS_VISIBLE|style,0,0,1,1,parent,reinterpret_cast<HMENU>(INT_PTR(id)),instance,nullptr);}
static void menuItem(HMENU h,int id,const wchar_t* name){AppendMenuW(h,MF_STRING,id,name);}
static void popup(HMENU m,HMENU h,const wchar_t* title){AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(h),title);}
static void separator(HMENU h){AppendMenuW(h,MF_SEPARATOR,0,nullptr);}
static HMENU menus(){
    HMENU m=CreateMenu(),f=CreatePopupMenu(),e=CreatePopupMenu(),r=CreatePopupMenu(),v=CreatePopupMenu(),w=CreatePopupMenu(),help=CreatePopupMenu();
    menuItem(f,NEW,L"&New\tCtrl+N");menuItem(f,OPEN,L"&Open...\tCtrl+O");separator(f);menuItem(f,SAVE,L"&Save\tCtrl+S");menuItem(f,SAVEAS,L"Save &as...\tCtrl+Shift+S");separator(f);menuItem(f,QUIT,L"E&xit");
    menuItem(e,UNDO,L"Undo\tCtrl+Z");menuItem(e,REDO,L"Redo\tCtrl+Y");separator(e);menuItem(e,CUT,L"Cut\tCtrl+X");menuItem(e,COPY,L"Copy\tCtrl+C");menuItem(e,PASTE,L"Paste\tCtrl+V");menuItem(e,SELECTALL,L"Select all\tCtrl+A");separator(e);menuItem(e,FIND,L"Find...\tCtrl+F");
    menuItem(r,CHECK,L"Check syntax\tF4");menuItem(r,RUN,L"Run module\tF5");menuItem(r,STOP,L"Stop process\tF6");separator(r);menuItem(r,SHELL,L"Start interactive session");menuItem(r,NATIVECONSOLE,L"Native Lumino console");menuItem(r,LPM,L"LPM terminal");
    menuItem(v,ZOOMIN,L"Larger text\tCtrl++");menuItem(v,ZOOMOUT,L"Smaller text\tCtrl+-");
    menuItem(w,SHOWSHELL,L"Show Lumino Shell");menuItem(help,ABOUT,L"About Lumino Studio");
    popup(m,f,L"&File");popup(m,e,L"&Edit");popup(m,r,L"&Run");popup(m,v,L"&View");popup(m,w,L"&Window");popup(m,help,L"&Help");return m;
}
static HMENU shellMenus(){
    HMENU m=CreateMenu(),f=CreatePopupMenu(),e=CreatePopupMenu(),r=CreatePopupMenu(),v=CreatePopupMenu();
    menuItem(f,CLOSESHELL,L"Close Shell");menuItem(e,COPY,L"Copy\tCtrl+C");menuItem(e,SELECTALL,L"Select all\tCtrl+A");menuItem(e,CLEAR,L"Clear transcript");
    menuItem(r,SHELL,L"Start interactive session");menuItem(r,STOP,L"Stop process\tF6");menuItem(r,EOF_INPUT,L"Close input (EOF)");separator(r);menuItem(r,LPM,L"LPM terminal");menuItem(v,ZOOMIN,L"Larger text");menuItem(v,ZOOMOUT,L"Smaller text");
    popup(m,f,L"&File");popup(m,e,L"&Edit");popup(m,r,L"&Session");popup(m,v,L"&View");return m;
}
static int dp(int n){return dpFor(mainWindow,n);}
static void layout(){
    RECT r{};GetClientRect(mainWindow,&r);int w=std::max(1,int(r.right)),h=std::max(1,int(r.bottom)),foot=dp(24);
    MoveWindow(editor,0,0,w,std::max(1,h-foot),TRUE);
    MoveWindow(status,0,h-foot,w,foot,TRUE);int parts[]={std::max(0,w-dp(156)),-1};SendMessageW(status,SB_SETPARTS,2,reinterpret_cast<LPARAM>(parts));statusText();
}
static void shellLayout(){
    if(!shellWindow||!output)return;
    RECT r{};GetClientRect(shellWindow,&r);int w=std::max(1,int(r.right)),h=std::max(1,int(r.bottom));
    int foot=dpFor(shellWindow,24),row=dpFor(shellWindow,30),pad=dpFor(shellWindow,5),label=dpFor(shellWindow,52);
    MoveWindow(output,0,0,w,std::max(1,h-foot-row),TRUE);
    MoveWindow(shellLabel,pad,h-foot-row+pad,label,row-pad,TRUE);
    MoveWindow(shellInput,label+pad,h-foot-row+2,std::max(1,w-label-pad*2),row-4,TRUE);
    MoveWindow(shellStatus,0,h-foot,w,foot,TRUE);
}
static LRESULT CALLBACK inputProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_CHAR&&w==L'\r'){try{sendInput();}catch(...){error(L"Cannot send input.");}return 0;}
    return DefSubclassProc(h,m,w,l);
}
static LRESULT CALLBACK shellProc(HWND h,UINT m,WPARAM w,LPARAM l){
    try{
        switch(m){
        case WM_CREATE:
            shellWindow=h;
            output=make(h,MSFTEDIT_CLASS,L"",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,OUTPUT,WS_EX_CLIENTEDGE);
            shellLabel=make(h,L"STATIC",L"Input:",SS_LEFT,0);
            shellInput=make(h,L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,INPUT_CONTROL,WS_EX_CLIENTEDGE);
            shellStatus=make(h,STATUSCLASSNAMEW,L"",SBARS_SIZEGRIP,SHELLSTATUS);
            if(!output||!shellInput||!shellStatus||!shellLabel)return -1;
            SendMessageW(shellInput,EM_SETLIMITTEXT,4096,0);SetWindowSubclass(shellInput,inputProc,1,0);
            SendMessageW(shellLabel,WM_SETFONT,reinterpret_cast<WPARAM>(uiFont),TRUE);
            SendMessageW(output,EM_EXLIMITTEXT,0,maxOutput*2+1024);SendMessageW(output,EM_SETBKGNDCOLOR,0,RGB(255,255,255));
            SendMessageW(output,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(dpFor(h,6),dpFor(h,6)));
            shellState(L"Ready");return 0;
        case WM_SIZE:shellLayout();return 0;
        case WM_GETMINMAXINFO:{auto p=reinterpret_cast<MINMAXINFO*>(l);p->ptMinTrackSize={dpFor(h,340),dpFor(h,240)};return 0;}
        case WM_DPICHANGED:{auto r=reinterpret_cast<RECT*>(l);SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);shellLayout();return 0;}
        case WM_COMMAND:{
            HWND target=GetFocus()==shellInput?shellInput:output;
            switch(LOWORD(w)){
            case CLOSESHELL:ShowWindow(h,SW_HIDE);return 0;
            case COPY:SendMessageW(target,WM_COPY,0,0);return 0;
            case SELECTALL:SendMessageW(target,EM_SETSEL,0,-1);return 0;
            case EOF_INPUT:if(!inputThread){closeHandle(pipeInput);shellState(L"Input closed");}return 0;
            case INPUT_CONTROL:return 0;
            default:SendMessageW(mainWindow,WM_COMMAND,w,l);return 0;
            }
        }
        case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
        }
    }catch(...){if(m==WM_CREATE)return -1;error(L"A Shell operation failed.");}
    return DefWindowProcW(h,m,w,l);
}
static int selfTest(){
    testing=true;
    if(!shellWindow||GetParent(output)!=shellWindow||GetParent(editor)!=mainWindow)return 16;
    HICON appIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));
    HICON fileIcon=LoadIconW(instance,MAKEINTRESOURCEW(102));
    if(!appIcon||!fileIcon||appIcon==fileIcon||GetClassLongPtrW(mainWindow,GCLP_HICON)!=reinterpret_cast<LONG_PTR>(appIcon)||GetClassLongPtrW(shellWindow,GCLP_HICON)!=reinterpret_cast<LONG_PTR>(appIcon)||!GetClassLongPtrW(mainWindow,GCLP_HICONSM))return 21;
    if(scan(L"var x:(int)=42 ^comment^ \"hello\" //math//").size()!=6)return 11;
    auto s=richText(editor);auto spans=scan(s);if(spans.empty()||spans[0].a!=0||spans[0].color!=keyword)return 12;
    CHARRANGE sel{0,4};SendMessageW(editor,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&sel));
    CHARFORMAT2W f{};f.cbSize=sizeof(f);SendMessageW(editor,EM_GETCHARFORMAT,SCF_SELECTION,reinterpret_cast<LPARAM>(&f));if(!(f.dwMask&CFM_COLOR)||f.crTextColor!=keyword)return 13;
    auto direct=scan(L"from //math// load {sqrt}");
    if(direct.size()!=3||direct[2].color!=keyword)return 22;
    struct TestDir{
        fs::path path;
        ~TestDir(){std::error_code ec;fs::remove_all(path,ec);}
    };
    auto temp=fs::temp_directory_path()/(L"lumino-studio-test-"+std::to_wstring(GetCurrentProcessId()));
    if(!fs::create_directory(temp))return 23;
    TestDir cleanup{temp};
    auto test=temp/L"\u4e2d\u6587 & test.LmNo";
    const wstring source=L"addm //lumlan//\nlumlan.init()\nlumlan.cprint(\"Studio OK\\n\")\n";
    setDocument(source,test);dirty=true;if(!saveFile())return 14;
    if(!lmnoPath(test)||readDocumentBytes(test)!=encode(source))return 24;

    // Failed or oversized saves must not overwrite the existing source.
    if(!SetFileAttributesW(test.c_str(),FILE_ATTRIBUTE_READONLY))return 25;
    setDocument(L"changed",test);dirty=true;testError.clear();bool saved=saveFile();
    if(!SetFileAttributesW(test.c_str(),FILE_ATTRIBUTE_NORMAL))return 25;
    if(saved||!dirty||testError.empty()||readDocumentBytes(test)!=encode(source))return 26;
    bool rejected=false;
    try{saveBytesAtomic(test,string(maxFile+1,'x'));}catch(...){rejected=true;}
    if(!rejected||readDocumentBytes(test)!=encode(source))return 27;
    // Open a relative Unicode path; keep the resulting document absolute.
    setDocument(L"",{});auto oldCwd=fs::current_path();fs::current_path(temp);
    openFile(test.filename());fs::current_path(oldCwd);
    if(!document.is_absolute()||lf(richText(editor))!=source)return 28;

    auto resetLog=[](){captured.clear();exitNote.clear();outputTruncated=false;};
    auto finish=[](int count){for(int i=0;i<count&&child;++i){Sleep(50);drain();}if(child){stopChild();return false;}return true;};
    auto runTest=[&](bool check,const string& needle,int code=0){resetLog();launch(check);if(!child)return false;return finish(200)&&captured.find(needle)!=string::npos&&exitNote.find("[Process exited: "+std::to_string(code)+"]")!=string::npos;};
    if(!runTest(true,"Syntax OK")||!runTest(false,"Studio OK"))return 15;
    setDocument(L"var broken:(",test);dirty=true;
    if(!saveFile()||!runTest(true,"LuminoError",1))return 29;

    // Once the cap is reached, extra output is discarded without repeated redraws;
    // the separate exit code must still be visible in the terminal.
    resetLog();if(!appendLog(string(maxOutput,'x'))||outputTruncated)return 30;
    if(!appendLog("overflow")||!outputTruncated||appendLog("discarded"))return 31;
    exitNote="\n[Process exited: 5]\n";showOutput();
    auto rendered=richText(output);if(rendered.find(L"[Output limit reached;")==wstring::npos||rendered.find(L"[Process exited: 5]")==wstring::npos)return 32;

    resetLog();appendLog(string("A\0B",3));exitNote="\n[Process exited: 0]\n";showOutput();
    if(richText(output).find(L"A\u2400B")==wstring::npos||richText(output).find(L"[Process exited: 0]")==wstring::npos)return 37;

    // Stop a live native runtime without waiting for normal completion.
    setDocument(L"var i:(int)=0\nwhile (TRUE):{i++}\n",test);dirty=true;if(!saveFile())return 33;
    resetLog();launch(false);if(!child)return 33;stopChild();
    if(!finish(100)||exitNote.find("[Process exited: 1]")==string::npos)return 34;

    resetLog();launch(false,true);if(!child)return 17;
    for(int i=0;i<100&&captured.find("Type exit() or quit()")==string::npos&&child;++i){Sleep(50);drain();}
    if(!child||captured.find("Type exit() or quit()")==string::npos){stopChild();return 18;}
    SetWindowTextW(shellInput,L"exit()");sendInput();
    if(!finish(100))return 19;
    if(exitNote.find("[Process exited: 0]")==string::npos)return 20;
    // Wait for input writer cleanup before launching the next session.
    for(int i=0;i<100&&inputThread;++i){Sleep(10);drain();}
    resetLog();launch(false,true);if(!child)return 35;
    closeHandle(pipeInput);shellState(L"Input closed");
    if(IsWindowEnabled(shellInput)||!finish(100)||exitNote.find("[Process exited: 0]")==string::npos)return 36;
    setDocument(L"",{});return 0;
}
static void command(int id){
    HWND editTarget=editor;
    switch(id){
    case NEW:if(confirmSave())setDocument(L"",{});break;case OPEN:openFile();break;case SAVE:saveFile();break;case SAVEAS:saveFile(true);break;case QUIT:SendMessageW(mainWindow,WM_CLOSE,0,0);break;
    case UNDO:SendMessageW(editTarget,WM_UNDO,0,0);break;case REDO:SendMessageW(editTarget,EM_REDO,0,0);break;case CUT:SendMessageW(editTarget,WM_CUT,0,0);break;case COPY:SendMessageW(editTarget,WM_COPY,0,0);break;case PASTE:SendMessageW(editTarget,WM_PASTE,0,0);break;case SELECTALL:SendMessageW(editTarget,EM_SETSEL,0,-1);break;
    case FIND:openFind();break;
    case CHECK:launch(true);break;case RUN:launch(false);break;case STOP:stopChild();break;case SHELL:launch(false,true);break;case SHOWSHELL:showShell();break;case NATIVECONSOLE:external(false);break;case LPM:external(true);break;case CLEAR:captured.clear();exitNote.clear();outputTruncated=false;showOutput();break;
    case ZOOMIN:case ZOOMOUT:{fontSize=std::clamp(fontSize+(id==ZOOMIN?1:-1),10,32);SendMessageW(editor,EM_SETZOOM,fontSize,16);SendMessageW(output,EM_SETZOOM,fontSize,16);break;}
    case ABOUT:{wstring about=L"Lumino Studio 2.0 — Classic\nNative C++ / Win32 / RichEdit\nRuntime: "+runtimeLabel;MessageBoxW(mainWindow,about.c_str(),L"About",MB_OK);break;}
    }
}
static LRESULT CALLBACK wnd(HWND h,UINT m,WPARAM w,LPARAM l){
    try{
        if(m==findMessage&&findMessage){
            auto f=reinterpret_cast<FINDREPLACEW*>(l);if(f->Flags&FR_DIALOGTERM)findWindow=nullptr;else if(f->Flags&FR_FINDNEXT)findNext();return 0;
        }
        switch(m){
        case WM_CREATE:{
            mainWindow=h;uiFont=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
            editor=make(h,MSFTEDIT_CLASS,L"",ES_MULTILINE|ES_WANTRETURN|ES_AUTOVSCROLL|ES_AUTOHSCROLL|WS_VSCROLL|WS_HSCROLL|WS_TABSTOP,EDIT,WS_EX_CLIENTEDGE);
            status=make(h,STATUSCLASSNAMEW,L"",SBARS_SIZEGRIP,STATUS);
            if(!editor||!status)throw std::runtime_error("Editor creation failed");
            SendMessageW(editor,EM_EXLIMITTEXT,0,maxFile);SendMessageW(editor,EM_SETBKGNDCOLOR,0,RGB(255,255,255));
            SendMessageW(editor,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(dp(6),dp(6)));
            SendMessageW(editor,EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SELCHANGE);SendMessageW(editor,EM_SETOPTIONS,ECOOP_OR,ECO_NOHIDESEL);
            SetWindowSubclass(editor,editorProc,1,0);fonts();DragAcceptFiles(h,TRUE);SetTimer(h,1,100,nullptr);setDocument(L"addm //lumlan//\nlumlan.init()\n\nlumlan.cprint(\"Hello Lumino!\\n\")\n",{});SetFocus(editor);return 0;}
        case WM_SIZE:if(editor)layout();return 0;
        case WM_GETMINMAXINFO:{auto p=reinterpret_cast<MINMAXINFO*>(l);p->ptMinTrackSize={dp(340),dp(280)};return 0;}
        case WM_DPICHANGED:{auto r=reinterpret_cast<RECT*>(l);SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);fonts();layout();highlight();return 0;}
        case WM_COMMAND:if(LOWORD(w)==EDIT&&HIWORD(w)==EN_CHANGE){if(!painting){dirty=true;highlightPending=true;title();}return 0;}if(LOWORD(w)!=EDIT)command(LOWORD(w));return 0;
        case WM_NOTIFY:if(reinterpret_cast<NMHDR*>(l)->idFrom==EDIT&&reinterpret_cast<NMHDR*>(l)->code==EN_SELCHANGE&&!painting)statusText();return 0;
        case WM_TIMER:if(highlightPending)highlight();drain();return 0;
        case WM_DROPFILES:{HDROP d=reinterpret_cast<HDROP>(w);UINT n=DragQueryFileW(d,0,nullptr,0);wstring p(n+1,L'\0');DragQueryFileW(d,0,p.data(),n+1);p.resize(n);DragFinish(d);openFile(fs::path(p));return 0;}
        case WM_CLOSE:if(!confirmSave())return 0;if(child){if(MessageBoxW(h,L"Stop running process and exit?",L"Lumino Studio",MB_YESNO)!=IDYES)return 0;stopChild();}DestroyWindow(h);return 0;
        case WM_DESTROY:KillTimer(h,1);if(child)stopChild();closeHandle(pipeRead);closeHandle(pipeInput);closeHandle(childJob);closeHandle(child);if(inputThread){CancelSynchronousIo(inputThread);closeHandle(inputThread);}if(shellWindow)DestroyWindow(shellWindow);if(codeFont)DeleteObject(codeFont);PostQuitMessage(0);return 0;
        }
    }catch(...){if(m==WM_CREATE)return -1;error(L"An editor operation failed.");}
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int show){
    instance=h;using DPI=BOOL(WINAPI*)(HANDLE);auto dpi=reinterpret_cast<DPI>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"));if(dpi)dpi(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
    wchar_t exe[32768]{};DWORD len=GetModuleFileNameW(nullptr,exe,32768);if(!len||len>=32768)return 1;home=fs::path(exe).parent_path();
    // Portable builds optionally declare their bundled runtime version here.
    std::ifstream versionFile(home/L"runtime-version.txt",std::ios::binary);
    char version[81]{};if(versionFile.getline(version,sizeof(version))){
        string v(version);if(!v.empty()&&v.back()=='\r')v.pop_back();
        if(!v.empty()&&v.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz.-_")==string::npos)runtimeLabel=L"Lumino "+decode(v,true);
    }
    SetEnvironmentVariableW(L"LUMINO_HOME",home.c_str());DWORD size=GetEnvironmentVariableW(L"PATH",nullptr,0);wstring path(size,L'\0');if(size){GetEnvironmentVariableW(L"PATH",path.data(),size);path.resize(wcslen(path.c_str()));}path=home.wstring()+L";"+path;SetEnvironmentVariableW(L"PATH",path.c_str());
    rich=LoadLibraryW(L"Msftedit.dll");if(!rich){error(L"Windows RichEdit is unavailable.");return 1;}
    INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_STANDARD_CLASSES|ICC_BAR_CLASSES};InitCommonControlsEx(&cc);
    WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=wnd;wc.hInstance=h;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(101));wc.hIconSm=static_cast<HICON>(LoadImageW(h,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));if(!wc.hIcon||!wc.hIconSm)return 1;wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);wc.lpszClassName=L"LuminoStudioWindow";
    if(!RegisterClassExW(&wc))return 1;
    WNDCLASSEXW sc=wc;sc.lpfnWndProc=shellProc;sc.lpszClassName=L"LuminoStudioShell";if(!RegisterClassExW(&sc))return 1;
    findMessage=RegisterWindowMessageW(FINDMSGSTRINGW);

    HWND w=CreateWindowExW(0,wc.lpszClassName,L"Lumino Studio",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,760,710,nullptr,menus(),h,nullptr);if(!w)return 1;
    RECT wr{};GetWindowRect(w,&wr);MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&mi);
    int sx=wr.right+dp(12),sy=wr.top,sw=dp(690),sh=dp(650);
    if(sx+sw>mi.rcWork.right)sx=std::max(mi.rcWork.left,mi.rcWork.right-sw);
    if(sy+sh>mi.rcWork.bottom)sy=std::max(mi.rcWork.top,mi.rcWork.bottom-sh);
    shellWindow=CreateWindowExW(0,sc.lpszClassName,L"Lumino Shell",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,sx,sy,sw,sh,nullptr,shellMenus(),h,nullptr);
    if(!shellWindow){DestroyWindow(w);return 1;}fonts();highlight();shellLayout();captured=encode(runtimeLabel)+" | Lumino Studio Shell\nCopyright (c) 2026 JJCookieLabs\nLicensed under the Apache License, Version 2.0 (Apache-2.0)\nhttps://www.apache.org/licenses/LICENSE-2.0\n\n";showOutput();
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(argv&&argc>1&&wstring(argv[1])==L"--self-test"){LocalFree(argv);int result=selfTest();DestroyWindow(w);FreeLibrary(rich);return result;}if(argv&&argc>1)openFile(fs::path(argv[1]));if(argv)LocalFree(argv);
    ACCEL keys[]={{FVIRTKEY|FCONTROL,'N',NEW},{FVIRTKEY|FCONTROL,'O',OPEN},{FVIRTKEY|FCONTROL,'S',SAVE},{FVIRTKEY|FCONTROL|FSHIFT,'S',SAVEAS},{FVIRTKEY|FCONTROL,'F',FIND},{FVIRTKEY,VK_F4,CHECK},{FVIRTKEY,VK_F5,RUN},{FVIRTKEY,VK_F6,STOP},{FVIRTKEY|FCONTROL,VK_OEM_PLUS,ZOOMIN},{FVIRTKEY|FCONTROL,VK_OEM_MINUS,ZOOMOUT}};
    auto accel=CreateAcceleratorTableW(keys,sizeof(keys)/sizeof(keys[0]));ShowWindow(w,show);UpdateWindow(w);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(findWindow&&IsDialogMessageW(findWindow,&msg))continue;HWND root=GetAncestor(msg.hwnd,GA_ROOT);if(root==shellWindow){if(msg.message==WM_KEYDOWN&&msg.wParam==VK_F6){stopChild();continue;}TranslateMessage(&msg);DispatchMessageW(&msg);}else if(!TranslateAcceleratorW(w,accel,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}DestroyAcceleratorTable(accel);FreeLibrary(rich);return int(msg.wParam);
}
