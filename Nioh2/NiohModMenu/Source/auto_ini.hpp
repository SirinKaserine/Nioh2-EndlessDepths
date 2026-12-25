// Included inside nm::autos. Store the original bytes and replace only the selected token.
inline constexpr size_t max_ini=8*1024*1024;
inline std::wstring lower(std::wstring s){
 for(auto& c:s)c=std::towlower(c);
 return s;
}
inline std::string fold(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
inline std::string trim(const std::string& s){
 auto first=s.find_first_not_of(" \t\r\n");return first==s.npos?"":s.substr(first,s.find_last_not_of(" \t\r\n")-first+1);
}
inline bool contains(const std::wstring& s,std::initializer_list<const wchar_t*> words){
 for(auto w:words)if(s.find(w)!=s.npos)return true;return false;
}
inline std::wstring readable(const std::string& s){
 try{return wide(s);}catch(...){
  int n=MultiByteToWideChar(CP_ACP,0,s.data(),int(s.size()),nullptr,0);
  std::wstring w(n,0);MultiByteToWideChar(CP_ACP,0,s.data(),int(s.size()),w.data(),n);return w;
 }
}
inline uint64_t fingerprint(const std::string& bytes){
 uint64_t h=14695981039346656037ull;for(unsigned char c:bytes){h^=c;h*=1099511628211ull;}return h;
}
inline fs::path relative_to(const fs::path& p,const fs::path& root){return p.lexically_relative(root);}
inline bool safe_path(const fs::path& p){
 auto rel=relative_to(p,game);if(rel.empty()||rel.is_absolute())return false;
 fs::path check=game;
 for(const auto& part:rel){
  if(part==L"..")return false;
  check/=part;auto a=GetFileAttributesW(check.c_str());
  if(a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_REPARSE_POINT))return false;
 }
 return true;
}
inline bool regular(const fs::path& p){
 auto a=GetFileAttributesW(p.c_str());return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
}
inline std::optional<std::string> contents(const fs::path& p){
 if(!safe_path(p)||!regular(p))return {};
 std::ifstream in(p,std::ios::binary|std::ios::ate);auto n=in.tellg();
 if(n<0||uint64_t(n)>max_ini)return {};
 std::string b(size_t(n),'\0');in.seekg(0);if(!in.read(b.data(),n))return {};return b;
}
inline bool place_bytes(const fs::path& p,const std::string& bytes,bool replace){
 if(!safe_path(p))return false;
 std::error_code ec;fs::create_directories(p.parent_path(),ec);if(ec||!safe_path(p))return false;
 static std::atomic<unsigned> seq{0};
 auto tmp=p;tmp+=L".nmf-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(++seq)+L".tmp";
 HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;
 DWORD count=0;bool ok=WriteFile(h,bytes.data(),DWORD(bytes.size()),&count,nullptr)&&count==bytes.size()&&FlushFileBuffers(h);
 CloseHandle(h);
 if(ok)ok=MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0))!=0;
 if(!ok)DeleteFileW(tmp.c_str());return ok;
}
struct IniField{std::string section,name,token,comment;size_t start,length;};
struct IniText{
 std::string text;bool utf16=false,valid=true;std::vector<IniField> fields;
 explicit IniText(const std::string& bytes){
  utf16=bytes.compare(0,2,"\xff\xfe")==0;
  if(utf16){
   if((bytes.size()-2)%2){valid=false;return;}
   std::wstring s((bytes.size()-2)/2,0);memcpy(s.data(),bytes.data()+2,s.size()*2);
   int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
   if(!n){valid=false;return;}text.resize(n);WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),text.data(),n,nullptr,nullptr);
  }else text=bytes;
  if(text.find('\0')!=text.npos){valid=false;return;}
  std::string section,comment;
  size_t pos=text.compare(0,3,"\xef\xbb\xbf")==0?3:0;
  while(pos<text.size()){
   size_t end=text.find('\n',pos);if(end==text.npos)end=text.size();
   auto line=text.substr(pos,end-pos),s=trim(line);
   if(!s.empty()&&(s.front()==';'||s.front()=='#')){
    auto part=trim(s.substr(1));if(comment.size()+part.size()>2048)comment.clear();
    if(!comment.empty())comment+='\n';comment+=part;
   }
   else if(!s.empty()&&s.front()=='['){auto close=s.find(']');section=close==s.npos?"":trim(s.substr(1,close-1));comment.clear();}
   else{
    auto eq=line.find('=');
    if(eq!=line.npos&&!section.empty()){
     auto name=trim(line.substr(0,eq));auto first=line.find_first_not_of(" \t",eq+1);
     auto stop=line.find_first_of(";#\r",eq+1);
     if(stop==line.npos)stop=line.size();
     if(first!=line.npos&&first<stop&&!name.empty()){
      auto token=trim(line.substr(first,stop-first));auto hint=stop<line.size()&&line[stop]!='\r'?trim(line.substr(stop+1)):comment;
      fields.push_back({section,name,token,hint,pos+first,token.size()});
     }
    }
    comment.clear();
   }
   pos=end+1;
  }
 }
 std::string encode()const{
  if(!utf16)return text;auto w=wide(text);return std::string("\xff\xfe",2)+std::string((const char*)w.data(),w.size()*2);
 }
};
inline bool binary_token(const std::string& s,const std::string& key,std::string& off,std::string& on){
 for(auto p:{std::pair{"false","true"},{"off","on"},{"no","yes"}}){
  if(fold(s)!=p.first&&fold(s)!=p.second)continue;
  off=p.first;on=p.second;
  if(s==fold(s))return true;
  if(s.find_first_of("abcdefghijklmnopqrstuvwxyz")==s.npos){for(auto& c:off)c=char(toupper(c));for(auto& c:on)c=char(toupper(c));}
  else if(s[0]>='A'&&s[0]<='Z'){off[0]=char(toupper(off[0]));on[0]=char(toupper(on[0]));}
  return true;
 }
 auto k=fold(key);
 if((s=="0"||s=="1")&&(k=="enable"||k=="enabled"||k=="visible"||k=="active"||k=="invert"||k.rfind("enable",0)==0||k.rfind("show",0)==0||k.rfind("use",0)==0)){
  off="0";on="1";return true;
 }
 return false;
}
inline bool scalar(const IniField& f,Option& o){
 auto name=lower(readable(f.section+" "+f.name));
 if(contains(name,{L"memory",L"offset",L"address",L"pointer",L"rva",L"chain",L"hash",L"password",L"token",L"secret",L"steamid",L"hotkey",L"keycode",L"path",L"internal",L"version",L"debug",L"hook",L"signature",L"patch",L"command",L"socket",L"network",L"portnumber"}))return false;
 auto field=fold(f.name),section=fold(f.section);
 if(field=="anchor"||field=="depth"||section=="research"||section=="diagnostics"||
    section=="keys"||section=="keyboard"||section=="keybindings"||section=="logging")return false;
 auto s=f.token;std::string off,on;
 if(binary_token(s,f.name,off,on)){o.values={L"关",L"开"};o.value=fold(s)==fold(on);return true;}
 std::istringstream hints(f.comment);std::string line;int current=-1;
 while(std::getline(hints,line)){
  auto eq=line.find('=');if(eq==line.npos)continue;
  auto token=trim(line.substr(0,eq)),label=trim(line.substr(eq+1));
  if(token.empty()||token.size()>5||token.find_first_not_of("0123456789")!=token.npos||label.empty()||label.size()>90)continue;
  if(std::find(o.tokens.begin(),o.tokens.end(),token)!=o.tokens.end())break;
  if(token==s)current=int(o.tokens.size());
  o.tokens.push_back(token);o.values.push_back(readable(label));
 }
 if(o.tokens.size()>=2&&current>=0){o.value=current;return true;}
 o.tokens.clear();o.values.clear();
 if(s.empty()||s.size()>10)return false;
 auto t=s;if(t[0]=='-'||t[0]=='+')t.erase(0,1);auto dot=t.find('.');
 if(dot!=t.npos){o.precision=int(t.size()-dot-1);if(!o.precision||o.precision>4)return false;t.erase(dot,1);}
 if(t.empty()||t.find_first_not_of("0123456789")!=t.npos||(t.size()>1&&s[0]=='0'&&s[1]!='.'))return false;
 long long v=std::stoll(t);if(s[0]=='-')v=-v;if(std::abs(v)>1000000)return false;
 o.numeric=true;o.value=int(v);o.minimum=-1000000;o.maximum=1000000;return true;
}
inline bool looks_migoto(const std::string& bytes){
 size_t pos=bytes.compare(0,3,"\xef\xbb\xbf")==0?3:0;
 while(pos<bytes.size()){
  auto end=bytes.find('\n',pos);if(end==bytes.npos)end=bytes.size();
  auto start=bytes.find_first_not_of(" \t",pos);
  if(start<end&&bytes[start]=='['){
   auto line=fold(trim(bytes.substr(start,end-start)));
   if(line=="[present]"||line=="[constants]")return true;
   for(auto key:{"[textureoverride","[shaderoverride","[commandlist","[resource","[customshader","[shaderregex","[key","[preset"}){
    if(line.rfind(key,0)!=0||line==std::string(key)+"]"||line=="[keyboard]"||line=="[keys]"||line=="[keybindings]")continue;
    return true;
   }
   if(line=="[include]"&&bytes.find("include",end)!=bytes.npos)return true;
  }
  pos=end+1;
 }
 return false;
}
