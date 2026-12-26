// Native file manager. Included after Lumino's value model.
static fs::path file_path(V v){return lpm_paths::from_utf8(stringval(v));}
static string file_data(const fs::path& p){ifstream in(p,ios::binary);if(!in)throw Error("OSError: cannot read file");string r((istreambuf_iterator<char>(in)),{});if(in.bad())throw Error("OSError: read failed");return r;}
static string binary_string(V v){if(v->k()!="bytes"&&v->k()!="lst"&&v->k()!="tuple")throw Error("TypeError: expected bytes or integer sequence");if(auto p=clvs_native_bytes(v))return string(p->begin(),p->end());string r;for(auto x:v->a()){check(x,"byte");r+=static_cast<char>(small(x));}return r;}
static void save_data(const fs::path& p,const string& data,bool append=false){ofstream out(p,ios::binary|(append?ios::app:ios::trunc));if(!out)throw Error("OSError: cannot open file for writing");out.write(data.data(),static_cast<streamsize>(data.size()));out.close();if(!out)throw Error("OSError: write failed");}
static void new_destination(const fs::path& p){if(fs::exists(p)||fs::is_symlink(p))throw Error("FileExistsError: destination exists");}
static double file_timestamp(const fs::path& p,bool accessed){
#ifdef _WIN32
    struct _stat64 st{};if(_wstat64(p.c_str(),&st)!=0)throw Error("OSError: stat failed");
#else
    struct stat st{};if(stat(p.c_str(),&st)!=0)throw Error("OSError: stat failed");
#endif
    return static_cast<double>(accessed?st.st_atime:st.st_mtime);
}
static map<string,V> filemgr_functions(){
    map<string,V> f;
    auto reg=[&](string n,size_t count,function<V(A)> fn){f[n]=native([count,fn](A a){if(a.size()!=count)throw Error("invalid argument count");return fn(a);});};
    reg("exists",1,[](A a){return make_lumino_bool(fs::exists(file_path(a[0])));});
    reg("isfile",1,[](A a){return make_lumino_bool(fs::is_regular_file(file_path(a[0])));});
    reg("isdir",1,[](A a){return make_lumino_bool(fs::is_directory(file_path(a[0])));});
    reg("islink",1,[](A a){return make_lumino_bool(fs::is_symlink(file_path(a[0])));});
    reg("read",1,[](A a){auto s=file_data(file_path(a[0]));string r;for(size_t i=0;i<s.size();i++){if(s[i]=='\r'){if(i+1<s.size()&&s[i+1]=='\n')i++;r+='\n';}else r+=s[i];}return text(r);});
    for(string n:{"write","append","writebytes","appendbytes"})reg(n,2,[n](A a){bool bin=n.find("bytes")!=string::npos;auto s=bin?binary_string(a[1]):stringval(a[1]);save_data(file_path(a[0]),s,n.rfind("append",0)==0);return integer(bin?s.size():iterable(text(s)).size());});
    reg("readbytes",1,[](A a){auto raw=file_data(file_path(a[0]));return packed_bytes(vector<unsigned char>(raw.begin(),raw.end()));});
    reg("create",1,[](A a){auto p=file_path(a[0]);new_destination(p);save_data(p,"");return val();});
    reg("delete",1,[](A a){auto p=file_path(a[0]);if((fs::is_directory(p)&&!fs::is_symlink(p))||!fs::remove(p))throw Error("OSError: cannot delete file");return val();});
    reg("mkdir",1,[](A a){fs::create_directories(file_path(a[0]));return val();});
    reg("rmdir",1,[](A a){auto p=file_path(a[0]);if(!fs::is_directory(p)||fs::is_symlink(p)||!fs::remove(p))throw Error("OSError: cannot remove directory");return val();});
    reg("size",1,[](A a){return integer(fs::file_size(file_path(a[0])));});
    for(string n:{"copy","move","rename","copytree"})reg(n,2,[n](A a){auto src=file_path(a[0]),dst=file_path(a[1]);new_destination(dst);if(n=="copy")fs::copy_file(src,dst);else if(n=="copytree"){if(!fs::is_directory(src))throw Error("expected directory");auto s=fs::canonical(src),d=fs::weakly_canonical(dst);auto si=s.begin(),di=d.begin();while(si!=s.end()&&di!=d.end()&&*si==*di){++si;++di;}if(si==s.end())throw Error("cannot copy directory into itself");fs::copy(src,dst,fs::copy_options::recursive|fs::copy_options::copy_symlinks);}else fs::rename(src,dst);return text(lpm_paths::utf8(dst));});
    reg("listdir",1,[](A a){vector<string> names;for(auto& x:fs::directory_iterator(file_path(a[0])))names.push_back(lpm_paths::utf8(x.path().filename()));sort(names.begin(),names.end());A r;for(auto& n:names)r.push_back(text(n));return arr(r);});
    reg("readlines",1,[](A a){auto s=file_data(file_path(a[0]));A r;string line;for(size_t i=0;i<s.size();i++){if(s[i]=='\n'||s[i]=='\r'){r.push_back(text(line));line.clear();if(s[i]=='\r'&&i+1<s.size()&&s[i+1]=='\n')i++;}else line+=s[i];}if(!line.empty())r.push_back(text(line));return arr(r);});
    reg("writelines",2,[](A a){if(a[1]->k()!="lst"&&a[1]->k()!="tuple")throw Error("expected lst or tuple");string r;for(auto v:a[1]->a())r+=stringval(v)+"\n";save_data(file_path(a[0]),r);return integer(iterable(text(r)).size());});
    for(string n:{"basename","dirname","extension","stem","absolute","resolve","isabsolute","modified","accessed"})reg(n,1,[n](A a){auto p=file_path(a[0]);if(n=="basename")return text(lpm_paths::utf8(p.filename()));if(n=="dirname")return text(p.parent_path().empty()?".":lpm_paths::utf8(p.parent_path()));if(n=="extension")return text(lpm_paths::utf8(p.extension()));if(n=="stem")return text(lpm_paths::utf8(p.stem()));if(n=="absolute")return text(lpm_paths::utf8(fs::absolute(p)));if(n=="resolve")return text(lpm_paths::utf8(fs::weakly_canonical(fs::absolute(p))));if(n=="isabsolute")return make_lumino_bool(p.is_absolute());return num(file_timestamp(p,n=="accessed"));});
    reg("cwd",0,[](A){return text(lpm_paths::utf8(fs::current_path()));});
    f["join"]=native([](A a){fs::path p;for(auto v:a)p/=file_path(v);return text(p.empty()?".":lpm_paths::utf8(p));});
    reg("glob",2,[](A a){auto p=file_path(a[0]);auto pat=stringval(a[1]);if(pat.empty()||lpm_paths::from_utf8(pat).is_absolute())throw Error("expected relative glob pattern");string re="^";for(size_t i=0;i<pat.size();i++){char c=pat[i];if(c=='*'){if(i+1<pat.size()&&pat[i+1]=='*'){i++;if(i+1<pat.size()&&pat[i+1]=='/'){i++;re+="(?:.*/)?";}else re+=".*";}else re+="[^/]*";}else if(c=='?')re+="[^/]";else{if(string(".[]{}()+^$|\\").find(c)!=string::npos)re+='\\';re+=c;}}re+='$';regex pattern(re);vector<string> names;if(fs::is_directory(p))for(auto& x:fs::recursive_directory_iterator(p,fs::directory_options::skip_permission_denied)){auto rel=lpm_paths::generic_utf8(x.path().lexically_relative(p));if(regex_match(rel,pattern))names.push_back(lpm_paths::utf8(x.path()));}sort(names.begin(),names.end());A r;for(auto& n:names)r.push_back(text(n));return arr(r);});
    return f;
}
