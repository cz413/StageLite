#pragma once
#include "base.h"
#include "discovery.h"
#include <wrl/client.h>

// Login start. When the manager runs elevated it is a logon scheduled task
// with the highest available privileges; otherwise it stays a visible per-user
// shortcut. Only the shortcut created by this program is eligible for
// replacement/removal.
struct Startup {
    enum class State { Off, On, Moved, Unavailable };
    wstring file,exe;
    static constexpr auto description=L"轻台 · StageLite · 登录时启动";
    static constexpr auto args=L"--startup";
    static constexpr auto taskName=L"StageLite (Admin)";
    static wstring executable(){
        wstring path(32768,0);
        DWORD n=GetModuleFileName(nullptr,path.data(),DWORD(path.size()));
        if(!n||n>=path.size())return {};
        path.resize(n);return path;
    }
    static bool admin(){
#ifdef STAGELITE_QA
        return false;
#else
        return integrity(GetCurrentProcess())>=SECURITY_MANDATORY_HIGH_RID;
#endif
    }
    static bool run(const wstring& line,DWORD ms=15000){
        STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
        wstring command=line;
        if(!CreateProcessW(nullptr,command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                           nullptr,nullptr,&si,&pi))return false;
        DWORD wait=WaitForSingleObject(pi.hProcess,ms);
        DWORD code=1;
        if(wait==WAIT_OBJECT_0)GetExitCodeProcess(pi.hProcess,&code);
        CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        return wait==WAIT_OBJECT_0&&code==0;
    }
    static bool taskExists(){
        return run(L"schtasks.exe /Query /TN \""+wstring(taskName)+L"\"",5000);
    }
    void init(){
        exe=executable();
#ifndef STAGELITE_QA
        wchar_t dir[MAX_PATH]{};
        if(SUCCEEDED(SHGetFolderPath(nullptr,CSIDL_STARTUP,nullptr,SHGFP_TYPE_CURRENT,dir))&&*dir)
            file=wstring(dir)+L"\\轻台 StageLite.lnk";
#endif
    }
    struct Shortcut{
        Microsoft::WRL::ComPtr<IShellLinkW> link;
        Microsoft::WRL::ComPtr<IPersistFile> persist;
        bool init(){
            return SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(link.GetAddressOf())))&&SUCCEEDED(link.As(&persist));
        }
    };
    State shortcut()const{
        if(file.empty()||exe.empty())return State::Unavailable;
        DWORD attr=GetFileAttributes(file.c_str());
        if(attr==INVALID_FILE_ATTRIBUTES)
            return GetLastError()==ERROR_FILE_NOT_FOUND?State::Off:State::Unavailable;
        if(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return State::Unavailable;
        Shortcut s;
        if(!s.init()||FAILED(s.persist->Load(file.c_str(),STGM_READ)))return State::Unavailable;
        wchar_t desc[128]{},params[256]{},path[2048]{};
        if(FAILED(s.link->GetArguments(params,256))||wcscmp(params,args)||
           FAILED(s.link->GetDescription(desc,128))||wcscmp(desc,description)||
           FAILED(s.link->GetPath(path,2048,nullptr,SLGP_RAWPATH))||!*path)return State::Unavailable;
        return !_wcsicmp(path,exe.c_str())?State::On:State::Moved;
    }
    State state()const{
        if(file.empty()||exe.empty())return State::Unavailable;
        if(admin()){
            if(taskExists())return State::On;
            // An old shortcut is shown as needing an update so the panel can
            // migrate it to the elevated logon task.
            State old=shortcut();
            return old==State::On?State::Moved:old;
        }
        return shortcut();
    }
    bool set(bool enable)const{
        if(admin()){
            State existing=state();
            if(!enable){
                bool ok=true;
                if(taskExists())
                    ok=run(L"schtasks.exe /Delete /TN \""+wstring(taskName)+L"\" /F");
                if(GetFileAttributes(file.c_str())!=INVALID_FILE_ATTRIBUTES)DeleteFile(file.c_str());
                return ok;
            }
            if(existing==State::On){
                if(GetFileAttributes(file.c_str())!=INVALID_FILE_ATTRIBUTES)DeleteFile(file.c_str());
                return true;
            }
            wstring quoted=L"\\\""+exe+L"\\\"";
            wstring line=L"schtasks.exe /Create /TN \""+wstring(taskName)+L"\" /TR "+quoted+
                         L" /SC ONLOGON /RL HIGHEST /F";
            if(!run(line))return false;
            if(GetFileAttributes(file.c_str())!=INVALID_FILE_ATTRIBUTES)DeleteFile(file.c_str());
            return state()==State::On;
        }
        State existing=shortcut();
        if(existing==State::Unavailable)return false;
        if(!enable)return existing==State::Off||DeleteFile(file.c_str());
        if(existing==State::On)return true;
        Shortcut s;auto dir=exe.substr(0,exe.find_last_of(L"\\/"));
        if(!s.init()||FAILED(s.link->SetPath(exe.c_str()))||FAILED(s.link->SetArguments(args))||
           FAILED(s.link->SetWorkingDirectory(dir.c_str()))||FAILED(s.link->SetDescription(description)))return false;
        // Write beside the destination, so a failed save keeps a working link.
        auto temp=file+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        HANDLE out=CreateFile(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out==INVALID_HANDLE_VALUE)return false;
        CloseHandle(out);
        bool ok=SUCCEEDED(s.persist->Save(temp.c_str(),FALSE))&&shortcut()==existing&&
            MoveFileEx(temp.c_str(),file.c_str(),existing==State::Off?0:MOVEFILE_REPLACE_EXISTING);
        if(!ok)DeleteFile(temp.c_str());
        return ok&&state()==State::On;
    }
};
