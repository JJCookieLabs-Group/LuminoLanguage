#pragma once
// Disk Run maps a private temporary canonical LMC2 image. It decodes one
// complete top-level statement at a time; function bodies and loops own the
// bytecode they keep, so the file can be unmapped when the program finishes.
#ifndef _WIN32
#include <sys/mman.h>
#endif
namespace adaptive_disk {
inline fs::path temp_root(bool local_cache=false){
    if(auto p=adaptive_cache::environment_path("LUMINO_DISK_TEMP_DIR"))return fs::absolute(*p);
    if(!local_cache)return fs::temp_directory_path();
    // Automatic runs prefer a cache directory in the invocation directory.
    // Refuse existing non-directories (including symlinks); never delete or
    // overwrite anything belonging to a previous run or the user.
    auto root=fs::current_path()/"#lumcache#";
#ifdef _WIN32
    // Reuse an existing directory directly; creating it again can report
    // ERROR_ALREADY_EXISTS on Windows even when it is a valid cache root.
    auto attrs=GetFileAttributesW(root.c_str());
    if(attrs==INVALID_FILE_ATTRIBUTES){
        const auto err=GetLastError();
        if(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND){
            (void)CreateDirectoryW(root.c_str(),nullptr);
            attrs=GetFileAttributesW(root.c_str());
        }
    }
    if(attrs==INVALID_FILE_ATTRIBUTES||!(attrs&FILE_ATTRIBUTE_DIRECTORY)||(attrs&FILE_ATTRIBUTE_REPARSE_POINT))
        throw Error("disk-cache: cannot create local #lumcache# directory");
#else
    error_code ec;auto status=fs::symlink_status(root,ec);
    if(status.type()==fs::file_type::not_found){
        ec.clear();(void)fs::create_directory(root,ec);
        ec.clear();status=fs::symlink_status(root,ec);
    }
    if(ec||!fs::is_directory(status))throw Error("disk-cache: cannot create local #lumcache# directory");
#endif
    return root;
}
struct MappedFile{
    const char* data=nullptr;size_t length=0;
#ifdef _WIN32
    HANDLE file=INVALID_HANDLE_VALUE,mapping=nullptr;
#else
    int fd=-1;
#endif
    MappedFile()=default;
    MappedFile(const MappedFile&)=delete;
    MappedFile& operator=(const MappedFile&)=delete;
    ~MappedFile(){
#ifdef _WIN32
        if(data)UnmapViewOfFile(data);if(mapping)CloseHandle(mapping);if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
#else
        if(data)munmap(const_cast<char*>(data),length);if(fd>=0)close(fd);
#endif
    }
    void open(string_view bytes,bool local_cache=false){
        if(bytes.empty()||data)throw Error("disk-run: invalid temporary image");
        auto root=temp_root(local_cache);length=bytes.size();
#ifdef _WIN32
        // CREATE_NEW prevents races and DELETE_ON_CLOSE handles exceptions
        // and process termination without depending on a cleanup callback.
        for(unsigned n=0;n<64;++n){
            auto path=root/lpm_paths::from_utf8("lumino-disk-"+to_string(GetCurrentProcessId())+"-"+to_string(chrono::steady_clock::now().time_since_epoch().count())+"-"+to_string(n)+".lmc");
            file=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
            if(file!=INVALID_HANDLE_VALUE)break;
            if(GetLastError()!=ERROR_ALREADY_EXISTS&&GetLastError()!=ERROR_FILE_EXISTS)break;
        }
        if(file==INVALID_HANDLE_VALUE)throw Error("disk-run: cannot create private temporary LMC");
        DWORD count=0;if(!WriteFile(file,bytes.data(),DWORD(bytes.size()),&count,nullptr)||count!=bytes.size())throw Error("disk-run: cannot write LMC");
        mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr);if(!mapping)throw Error("disk-run: cannot map LMC");
        data=static_cast<const char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));if(!data)throw Error("disk-run: cannot view LMC");
#else
        auto name=lpm_paths::utf8(root/"lumino-disk-XXXXXX");
        vector<char> buf(name.begin(),name.end());buf.push_back('\0');fd=mkstemp(buf.data());
        if(fd<0)throw Error("disk-run: cannot create private temporary LMC");
        // Remove the directory entry immediately; the open inode remains usable.
        if(unlink(buf.data())!=0)throw Error("disk-run: cannot unlink temporary LMC");
        if(fcntl(fd,F_SETFD,FD_CLOEXEC)==-1)throw Error("disk-run: cannot protect temporary LMC handle");
        size_t off=0;while(off<bytes.size()){
            auto n=::write(fd,bytes.data()+off,bytes.size()-off);
            if(n<0&&errno==EINTR)continue;if(n<=0)throw Error("disk-run: cannot write LMC");off+=size_t(n);
        }
        auto p=mmap(nullptr,length,PROT_READ,MAP_PRIVATE,fd,0);if(p==MAP_FAILED)throw Error("disk-run: cannot map LMC");
        data=static_cast<const char*>(p);
        (void)madvise(const_cast<char*>(data),length,MADV_SEQUENTIAL);
#endif
    }
    string_view view()const{return {data,length};}
};
inline string wrap(string payload){
    lmc::Writer h;h.b.assign(lmc::magic,8);h.u32(2);h.u32(lumino_legacy_syntax()?1:0);h.u32(payload.size());h.u32(lmc::checksum(payload));
    payload.insert(0,h.b);return payload;
}
inline string_view checked_payload(string_view bytes){
    if(bytes.size()<24||bytes.size()>lmc::max_size+24||bytes.compare(0,8,lmc::magic,8))lmc::fail("invalid mapped image");
    lmc::Reader header{bytes};header.pos=8;
    if(header.u32()!=2)lmc::fail("disk-run requires LMC2");
    if(header.u32()!=(lumino_legacy_syntax()?1u:0u))lmc::fail("syntax mode mismatch");
    auto len=header.u32(),crc=header.u32();auto payload=bytes.substr(24);
    if(len!=payload.size()||lmc::checksum(payload)!=crc)lmc::fail("mapped payload checksum mismatch");
    return payload;
}
struct Stream{
    lmc::CompactReader reader;
    size_t remaining=0,offset=0,body_start=0,release_cursor=0;
    lvm::Compiler plans;
    explicit Stream(string_view bytes):reader{checked_payload(bytes)}{
        reader.mapped=true;reader.pools();auto count=reader.bounded(lmc::max_items+1);if(!count)lmc::fail("missing mapped program");
        remaining=reader.claim(count-1);plans.symbols=reader.symbols;body_start=reader.pos;
        if(!remaining&&reader.pos!=reader.b.size())lmc::fail("trailing bytes");
    }
    void release_consumed_pages(const MappedFile& file){
#ifndef _WIN32
        long page=sysconf(_SC_PAGESIZE);if(page<=0)return;auto n=size_t(page);
        // Borrowed constant/string pools live before body_start. Only
        // discard whole file-backed instruction pages already decoded.
        if(!release_cursor)release_cursor=((24+body_start+n-1)/n)*n;
        auto end=((24+reader.pos)/n)*n;
        if(end>release_cursor&&end-release_cursor>=64*1024){
            (void)madvise(const_cast<char*>(file.data)+release_cursor,end-release_cursor,MADV_DONTNEED);release_cursor=end;
        }
#else
        (void)file; // Windows owns the reclamation of clean mapped pages.
#endif
    }
    lvm::P next(){
        if(!remaining)return {};
        if(!reader.next_has_line())lmc::fail("missing mapped statement boundary");
        auto p=lvm::program();p->symbols=reader.symbols;
        do{reader.instruction(p,0);--remaining;}while(remaining&&!reader.next_has_line());
        const auto end=offset+p->ins.size();
        for(auto& i:p->ins)if(i.op==lvm::Op::Jump||i.op==lvm::Op::JumpFalse||i.op==lvm::Op::JumpTrue){
            if(i.target<offset||i.target>end)lmc::fail("jump crosses mapped statement");i.target-=offset;
        }
        offset=end;lmc::validate(p);lmc::rebuild_plans(p,plans,lumino_vm::enabled());
        if(!remaining&&reader.pos!=reader.b.size())lmc::fail("trailing bytes");
        return p;
    }
};
}
