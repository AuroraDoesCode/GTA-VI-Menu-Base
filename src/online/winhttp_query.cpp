#include "online/server_query.hpp"
#include "online/platform.hpp"
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <chrono>
#include <stdexcept>

namespace iv::online {
namespace {
struct HttpHandle {
    HINTERNET value{};
    explicit HttpHandle(HINTERNET h):value(h){}
    ~HttpHandle(){if(value)WinHttpCloseHandle(value);}
    HttpHandle(const HttpHandle&)=delete;
    HttpHandle& operator=(const HttpHandle&)=delete;
    operator HINTERNET() const {return value;}
};
[[noreturn]] void fail(const char* text) {
    const auto code=GetLastError();
    throw std::runtime_error(std::string(text)+" (WinHTTP "+std::to_string(code)+")");
}
struct HttpResponse {std::string body;unsigned responseMs{};};
HttpResponse get(const wchar_t* host,INTERNET_PORT port,const wchar_t* path,bool secure,
                 const wchar_t* userAgent,std::size_t maxBytes) {
    const auto start=std::chrono::steady_clock::now();
    const auto checkDeadline=[&](){
        if(std::chrono::steady_clock::now()-start>std::chrono::seconds(12))throw std::runtime_error("HTTP request exceeded time budget");
    };
    HttpHandle session(WinHttpOpen(userAgent,secure?WINHTTP_ACCESS_TYPE_DEFAULT_PROXY:WINHTTP_ACCESS_TYPE_NO_PROXY,
                                    WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
    if(!session.value)fail("HTTP setup failed");
    if(!WinHttpSetTimeouts(session,2500,2500,2500,2500))fail("HTTP timeout setup failed");
    HttpHandle connect(WinHttpConnect(session,host,port,0));
    if(!connect.value)fail("Connection failed");
    // Secure directory requests use ordinary Windows TLS certificate validation.
    HttpHandle request(WinHttpOpenRequest(connect,L"GET",path,nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,secure?WINHTTP_FLAG_SECURE:0));
    if(!request.value)fail("Request setup failed");
    DWORD redirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if(!WinHttpSetOption(request,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof(redirect)))fail("Redirect policy failed");
    if(!WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||
       !WinHttpReceiveResponse(request,nullptr))fail("Query failed");
    checkDeadline();
    DWORD status{},bytes=sizeof(status);
    if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&bytes,WINHTTP_NO_HEADER_INDEX))fail("Response status unavailable");
    if(status!=200)throw std::runtime_error("Server returned HTTP "+std::to_string(status));
    HttpResponse response;char buffer[8192];
    for(;;) {
        checkDeadline();
        DWORD read{};
        if(!WinHttpReadData(request,buffer,sizeof(buffer),&read))fail("Read failed");
        checkDeadline();
        if(!read)break;
        if(response.body.size()+read>maxBytes)throw std::runtime_error("Server response too large");
        response.body.append(buffer,read);
    }
    response.responseMs=static_cast<unsigned>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count());
    return response;
}
}
QueryResult query(const Endpoint& e) {
    QueryResult out;
    try {
        const auto valid=endpoint(e.host,static_cast<int>(e.port));
        if(!valid)throw std::runtime_error("Invalid endpoint");
        const std::wstring host(valid->host.begin(),valid->host.end());
        const auto response=get(host.c_str(),static_cast<INTERNET_PORT>(valid->port),L"/query",false,L"HappinessMP/1",1024*1024);
        out.responseMs=response.responseMs;
        out.info=parseQuery(response.body,out.error);
    }catch(const std::exception& ex){out.error=ex.what();}
    return out;
}
DirectoryResult fetchDirectory() {
    DirectoryResult out;
    try {
        const auto response=get(L"api.happinessmp.net",INTERNET_DEFAULT_HTTPS_PORT,L"/v1/servers",true,L"AuroraIV/0.3.8",directoryMaxBytes);
        out.snapshot=parseDirectory(response.body,out.error);
    }catch(const std::exception& ex){out.error=ex.what();}
    return out;
}
AppConnectResult requestAppConnection(const Endpoint& ep) {
    const auto uri=appConnectUri(ep);
    if(uri.empty())return AppConnectResult::InvalidAddress;
    const std::wstring wide(uri.begin(),uri.end());
    const auto status=reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",wide.c_str(),nullptr,nullptr,SW_SHOWNORMAL));
    if(status>32)return AppConnectResult::Requested;
    if(status==SE_ERR_NOASSOC)return AppConnectResult::NoAssociation;
    return AppConnectResult::Failed;
}
bool openOfficialUrl(std::string_view url) {
    // Enforce the intended origins even if future callers supply a different URL.
    if(!url.starts_with("https://happinessmp.net/")&&!url.starts_with("https://api.happinessmp.net/"))return false;
    const std::wstring wide(url.begin(),url.end());
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",wide.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
}
bool replaceServerFile(const std::filesystem::path& temp,const std::filesystem::path& destination) {
    return MoveFileExW(temp.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
}

}
