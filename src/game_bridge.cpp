#include "game_bridge.hpp"
#include "natives/resolver.hpp"
#include <Windows.h>
#include <TlHelp32.h>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <vector>
#include <limits>
namespace aurora {
namespace {
std::atomic<const char*> status{"disabled"};
std::atomic<std::uint64_t> count{0}, ambiguous{0};
class Bridge final:public GamePort {
public:
    GameSnapshot snapshot() const noexcept override {
        GameSnapshot s{};s.status=status.load();s.native_count=count.load();s.ambiguous_count=ambiguous.load();return s;
    }
    bool request_mission_hash() noexcept override{return false;}
};
Bridge bridge;
using Log=void(*)(const char*) noexcept;
bool read(std::uintptr_t addr,void* data,std::size_t bytes) noexcept {
    SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(addr),data,bytes,&got)&&got==bytes;
}
template<class T> bool read(std::uintptr_t addr,T& value)noexcept{return read(addr,&value,sizeof(T));}
struct Image { std::uintptr_t base{};DWORD size{};wchar_t name[MAX_MODULE_NAME32+1]{}; };
Image locate() noexcept {
    Image chosen{}, fallback{};
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,GetCurrentProcessId());
    if(snapshot==INVALID_HANDLE_VALUE)return {};
    MODULEENTRY32W m{};m.dwSize=sizeof(m);
    if(Module32FirstW(snapshot,&m))do{
        const bool known=_wcsnicmp(m.szModule,L"darner-image-",13)==0||_wcsnicmp(m.szModule,L"victory-image-",14)==0||_wcsicmp(m.szModule,L"game_scarlett_master.exe")==0||_wcsicmp(m.szModule,L"vox.exe")==0;
        auto save=[&](Image& img){img.base=reinterpret_cast<std::uintptr_t>(m.modBaseAddr);img.size=m.modBaseSize;wcscpy_s(img.name,m.szModule);};
        if(known&&m.modBaseSize>chosen.size)save(chosen);
        if(_wcsicmp(m.szModule,L"darner.exe")==0)save(fallback);
    }while(Module32NextW(snapshot,&m));
    CloseHandle(snapshot);return chosen.base?chosen:fallback;
}
bool span_ok(std::uint64_t start,std::uint64_t len,std::uint64_t size)noexcept{return start<=size&&len<=size-start;}
struct UnwindEntry {std::uint32_t begin,end,unwind;};
static_assert(sizeof(UnwindEntry)==12);
bool scan(const Image& im,Log log){
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
    if(!im.base||!read(im.base,dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<=0||!span_ok(dos.e_lfanew,sizeof(nt),im.size)||!read(im.base+dos.e_lfanew,nt)||nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt.FileHeader.SizeOfOptionalHeader<sizeof(IMAGE_OPTIONAL_HEADER64)||nt.OptionalHeader.NumberOfRvaAndSizes<=IMAGE_DIRECTORY_ENTRY_EXCEPTION||!nt.FileHeader.NumberOfSections||nt.FileHeader.NumberOfSections>96)return false;
    const auto size=nt.OptionalHeader.SizeOfImage;if(!size||size>im.size)return false;
    const auto sec_off=std::uint64_t(dos.e_lfanew)+offsetof(IMAGE_NT_HEADERS64,OptionalHeader)+nt.FileHeader.SizeOfOptionalHeader;
    std::vector<IMAGE_SECTION_HEADER> sections(nt.FileHeader.NumberOfSections);
    if(!span_ok(sec_off,sections.size()*sizeof(sections[0]),size)||!read(im.base+sec_off,sections.data(),sections.size()*sizeof(sections[0])))return false;
    IMAGE_SECTION_HEADER text{};bool found=false;
    for(const auto& s:sections)if(std::memcmp(s.Name,".text\0",6)==0&&(s.Characteristics&IMAGE_SCN_MEM_EXECUTE)){if(found)return false;text=s;found=true;}
    const auto& pd=nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    constexpr std::uint32_t max_text=512u*1024*1024,max_pdata=64u*1024*1024;
    auto text_size=text.Misc.VirtualSize;
    if(!found||!text_size||text_size>max_text||!span_ok(text.VirtualAddress,text_size,size)||!pd.VirtualAddress||pd.Size<sizeof(UnwindEntry)||pd.Size%sizeof(UnwindEntry)||pd.Size>max_pdata||!span_ok(pd.VirtualAddress,pd.Size,size))return false;
    char name[512]{};WideCharToMultiByte(CP_UTF8,0,im.name,-1,name,sizeof(name),nullptr,nullptr);
    char msg[768]{};std::snprintf(msg,sizeof(msg),"Native discovery: module=%s timestamp=%08lX size=%lu text=%lu unwind=%lu",name,static_cast<unsigned long>(nt.FileHeader.TimeDateStamp),static_cast<unsigned long>(size),static_cast<unsigned long>(text_size),static_cast<unsigned long>(pd.Size/sizeof(UnwindEntry)));log(msg);
    std::vector<std::uint8_t> bytes(text_size);
    std::vector<UnwindEntry> entries(pd.Size/sizeof(UnwindEntry));
    if(!read(im.base+text.VirtualAddress,bytes.data(),bytes.size())||!read(im.base+pd.VirtualAddress,entries.data(),pd.Size)){log("Native discovery: image copy failed; no candidates published");return false;}
    std::vector<native::FunctionRange> ranges;ranges.reserve(entries.size());
    for(auto e:entries)ranges.push_back({e.begin,e.end});
    const auto discovered=native::discover(bytes,text.VirtualAddress,ranges);
    count.store(discovered.unique.size());ambiguous.store(discovered.ambiguous.size());
    std::snprintf(msg,sizeof(msg),"Native discovery: examined=%zu unique=%zu ambiguous=%zu; no engine calls",discovered.examined,discovered.unique.size(),discovered.ambiguous.size());log(msg);
    struct Anchor{const char* name;native::Hash hash;};
    constexpr Anchor anchors[]={{"GET_GAME_TIMER",0x582c0998b0981713ULL},{"GET_FRAME_COUNT",0x30eff3e882056a7ULL},{"PLAYER_PED_ID",0x6471f11ff69d8a77ULL}};
    unsigned matched=0;
    for(auto a:anchors){auto r=discovered.find(a.hash);if(r){++matched;std::snprintf(msg,sizeof(msg),"Native candidate: %s hash=%016llX RVA=%08X (not called)",a.name,static_cast<unsigned long long>(a.hash),static_cast<unsigned>(*r));}else std::snprintf(msg,sizeof(msg),"Native candidate: %s missing or ambiguous",a.name);log(msg);}
    status.store(matched==3?"candidate anchors matched; calls disabled":"discovery incomplete; calls disabled");
    return true;
}
}
GamePort& game_bridge() noexcept{return bridge;}
void initialise_game_bridge(const char* mode,Log log) noexcept {
    if(!mode||std::strcmp(mode,"off")==0)return;
    if(std::strcmp(mode,"discover")!=0){status.store("unsupported mode; calls disabled");log("Native API 0.3.1: use discover or off; old RVA modes retired");return;}
    status.store("scanning candidate image");log("Native API 0.3.1: read-only discovery on window worker; no simulation detour");
    try {if(!scan(locate(),log)){status.store("discovery failed; calls disabled");log("Native discovery failed: unsupported or unreadable image");}}
    catch(...){status.store("discovery failed; calls disabled");log("Native discovery failed: allocation or C++ exception");}
}
}
