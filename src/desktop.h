#pragma once
#include "discovery.h"

#ifdef STAGELITE_QA
inline DWORD fixturePid=0;
#endif

inline Icon iconFor(HWND w,const wstring& path){
    HICON icon=nullptr;
    DWORD_PTR result=0;
    if(w&&SendMessageTimeout(w,WM_GETICON,ICON_BIG,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,35,&result))
        icon=(HICON)result;
    if(!icon&&w)icon=(HICON)GetClassLongPtr(w,GCLP_HICON);
    HICON copy=icon?CopyIcon(icon):nullptr;
    if(!copy && !path.empty() && path.find(L":\\")!=wstring::npos){
        SHFILEINFO info{};
        if(SHGetFileInfo(path.c_str(),0,&info,sizeof info,SHGFI_ICON|SHGFI_LARGEICON))
            copy=info.hIcon;
    }
    if(!copy)copy=CopyIcon(LoadIcon(nullptr,IDI_APPLICATION));
    return Icon(copy,[](HICON h){if(h)DestroyIcon(h);});
}
struct Desktop {
    Screen screen;
    Model model;
    const Options* opts=nullptr;   // for the user's opt-out app list
    bool suspended=false;
    bool inMove=false;
    bool ignored(const wstring& app)const{return opts&&opts->ignores(app);}
    bool permitted(HWND w)const{
#ifdef STAGELITE_QA
        return fixturePid!=0&&pidOf(w)==fixturePid;
#else
        return pidOf(w)!=GetCurrentProcessId();
#endif
    }
    bool local(HWND w)const{
        return MonitorFromWindow(w,MONITOR_DEFAULTTONULL)==screen.monitor;
    }
    WindowCheck inspect(HWND w,HWND front=nullptr,bool details=false)const{
        WindowCheck c;
        if(!w||!IsWindow(w)||!permitted(w)||!IsWindowVisible(w))return c;
        c.pid=pidOf(w);c.kind=classOf(w);
        c.style=DWORD(GetWindowLongPtr(w,GWL_STYLE));
        c.ex=DWORD(GetWindowLongPtr(w,GWL_EXSTYLE));
        c.owner=GetWindow(w,GW_OWNER);
        if(isShellClass(c.kind)||shellDesktop(w)){
            c.status=WindowStatus::System;return c;
        }
        if((c.ex&WS_EX_NOACTIVATE)||(c.style&WS_CHILD)){
            c.status=WindowStatus::Inactive;return c;
        }
        if(cloaked(w)){c.status=WindowStatus::Hidden;return c;}
        c.area=IsIconic(w)?screen.toScreen(placement(w).rcNormalPosition):bounds(w);
        bool large=width(c.area)>=screen.px(220)&&height(c.area)>=screen.px(120);
        if(!local(w))c.status=WindowStatus::Secondary;
        else if(width(c.area)<screen.px(128)||height(c.area)<screen.px(70))
            c.status=WindowStatus::Small;
        else if(coversDisplay(w,screen))c.status=WindowStatus::Fullscreen;
        else c.status=classify(c,c.owner&&IsWindowVisible(c.owner),c.owner&&pidOf(c.owner)==c.pid,
                               GetWindowTextLength(w)>0,front==w,large);
        // Only inspect other processes for actual candidates or an on-demand report.
        if(c.status==WindowStatus::Ready||details){
            auto access=identify(w,c);
            if(access!=WindowStatus::Ready)c.status=access;
            if(ignored(c.app)){c.status=WindowStatus::Excluded;c.previewOnly=false;}
            if((c.allowed(true)||c.previewOnly)&&(!IsWindowEnabled(w)||IsHungAppWindow(w))){
                c.status=WindowStatus::Busy;c.previewOnly=false;
            }
        }
        return c;
    }
    bool discover(HWND w,bool together,HWND front=nullptr,bool consent=false){
        auto c=inspect(w,front,consent);
        if((!c.allowed(consent)&&(!c.previewOnly||consent))||!c.pid||c.app.empty())return false;
        Item i;
        i.hwnd=w;i.pid=c.pid;i.title=titleOf(w);
        if(i.title.empty())i.title=c.name;
        i.original=placement(w);i.last=c.area;i.app=std::move(c.app);
        i.optedIn=consent;i.previewOnly=c.previewOnly;
        i.icon=iconFor(i.previewOnly?nullptr:w,i.app);
        if(!i.valid()||!IsWindowVisible(w)||!local(w))return false;
        i.maximized=IsZoomed(w)||(IsIconic(w)&&(i.original.flags&WPF_RESTORETOMAXIMIZED));
        model.add(std::move(i),together);return true;
    }
    static bool retain(const Item& i){
        auto w=i.hwnd;
        auto ex=GetWindowLongPtr(w,GWL_EXSTYLE);
        if((ex&(WS_EX_NOACTIVATE|WS_EX_TOPMOST))||(GetWindowLongPtr(w,GWL_STYLE)&WS_CHILD))return false;
        if((ex&WS_EX_TOOLWINDOW)&&!i.optedIn)return false;
        HWND owner=GetWindow(w,GW_OWNER);
        return !owner||(ex&WS_EX_APPWINDOW)||(!IsWindowVisible(owner)&&pidOf(owner)==i.pid);
    }
    // Restoring a background window must not steal focus from the foreground app.
    void restore(Item& i,bool geometry){
        HWND w=i.hwnd;
        if(i.previewOnly||!i.valid()||!IsWindowVisible(w))return;
        bool iconic=IsIconic(w)!=FALSE;
        if(geometry&&i.changed && local(w)){
            auto p=i.original;
            p.flags=WPF_ASYNCWINDOWPLACEMENT;
            bool maximized=p.showCmd==SW_SHOWMAXIMIZED ||
                ((i.original.flags&WPF_RESTORETOMAXIMIZED)!=0);
            if(iconic&&!i.parked){
                p.showCmd=SW_SHOWMINNOACTIVE;
                if(maximized)p.flags|=WPF_RESTORETOMAXIMIZED;
            }else p.showCmd=maximized?SW_SHOWMAXIMIZED:SW_SHOWNOACTIVATE;
            SetWindowPlacement(w,&p);
        }else if(i.parked){
            ShowWindowAsync(w,i.maximized?SW_SHOWMAXIMIZED:SW_SHOWNOACTIVATE);
        }
        i.parked=false;
        if(geometry){i.changed=false;i.fitted=false;i.autoMax=false;}
    }
    void release(){
        HWND prior=GetForegroundWindow();
        auto v=model.ordered();
        for(auto& i:model.items)if(!i.available||i.dismissed)restore(i,true);
        for(auto it=v.rbegin();it!=v.rend();++it)restore(**it,true);
        if(prior&&IsWindowVisible(prior)&&!IsIconic(prior)&&model.get(prior)&&!model.get(prior)->previewOnly)
            SetForegroundWindow(prior);
        model={};suspended=false;inMove=false;
    }
    void scan(bool together,HWND front=nullptr){
        auto& v=model.items;
        v.erase(std::remove_if(v.begin(),v.end(),[&](Item& i){
            if(!i.valid()||!IsWindowVisible(i.hwnd))return true;
            if(!local(i.hwnd)){
                if(i.parked)restore(i,false);
                return true;
            }
            i.available=!cloaked(i.hwnd);
            if(!i.available)return false;
            // Fullscreen apps and the user's opt-out list stay out of the
            // stage entirely: no card, no parking and no refitting.
            if(coversDisplay(i.hwnd,screen)){
                if(i.parked)restore(i,false);
                return true;
            }
            if(ignored(i.app)){
                if(i.parked||i.changed)restore(i,true);
                return true;
            }
            if(!retain(i)){
                if(i.parked)restore(i,false);
                return true;
            }
            if(!IsIconic(i.hwnd)){
                if(!i.previewOnly||front==i.hwnd)i.dismissed=false;
                i.parked=false;
                i.last=bounds(i.hwnd);
                i.maximized=IsZoomed(i.hwnd);
            }
            wstring title=titleOf(i.hwnd);if(!title.empty())i.title=title;
            return false;
        }),v.end());
        vector<HWND> windows;
        EnumWindows([](HWND w,LPARAM data)->BOOL{
            if(IsWindowVisible(w))((vector<HWND>*)data)->push_back(w);
            return TRUE;
        },(LPARAM)&windows);
        // Some hosted windows are reported by a foreground event before
        // EnumWindows exposes the top-level handle.
        if(front&&GetAncestor(front,GA_ROOT)==front&&std::find(windows.begin(),windows.end(),front)==windows.end())
            windows.insert(windows.begin(),front);
        for(auto it=windows.rbegin();it!=windows.rend();++it){
            if(!model.get(*it))discover(*it,together,front);
        }
        auto current=model.get(model.focus);
        if(!current||!current->available){
            auto list=model.group(model.active);
            model.select(list.empty()?nullptr:list.front());
        }
    }
    Item* foreground(HWND w){
        Item* i=model.get(w);
        if(!i)i=model.get(root(w));
        return i&&i->available&&!i->dismissed&&!IsIconic(i->hwnd)?i:nullptr;
    }
    Item* visibleFirst(){
        for(auto i:model.ordered())if(!IsIconic(i->hwnd))return i;
        return nullptr;
    }
    void park(Item& i){
        HWND w=i.hwnd;
        if(i.previewOnly||i.parked||!i.available||!i.valid()||IsIconic(w)||!IsWindowEnabled(w)||!IsWindowVisible(w))return;
        if((GetWindowLongPtr(w,GWL_EXSTYLE)&WS_EX_TOPMOST)||coversDisplay(w,screen))return;
        if(IsHungAppWindow(w))return;
        i.maximized=IsZoomed(w);i.last=bounds(w);
        // Keep taskbar and Alt+Tab entries, even if our process is terminated.
        i.parked=ShowWindowAsync(w,SW_SHOWMINNOACTIVE)!=FALSE;
    }
    void position(Item& i,RECT target){
        if(i.previewOnly||!i.valid()||!IsWindowEnabled(i.hwnd)||IsHungAppWindow(i.hwnd))return;
        if(coversDisplay(i.hwnd,screen))return;   // never resize a fullscreen window
        auto p=placement(i.hwnd);
        p.flags=0;p.showCmd=SW_SHOWNOACTIVATE;
        p.rcNormalPosition=screen.toWork(target);
        if(SetWindowPlacement(i.hwnd,&p)){
            i.changed=true;i.parked=false;i.last=target;i.maximized=false;
        }
    }
    RECT fittedTarget(Item& i,const Options& options,int depth){
        // Geometry reveal() will choose for this window, without moving it.
        if(!(options.fit&&!i.fitted))return i.last;
        bool sizable=(GetWindowLongPtr(i.hwnd,GWL_STYLE)&WS_THICKFRAME)!=0;
        bool autoMax=(i.autoMax||i.maximized)&&sizable;
        auto area=screen.area(options.recent,options.sides);
        return centered(i.last,area,autoMax,sizable,screen.px(depth*18));
    }
    void reveal(Item& i,Options& options,int depth,bool explicitPick,POINT* drop=nullptr){
        HWND w=i.hwnd;
        if(i.previewOnly||!i.valid()||!IsWindowVisible(w))return;
        bool minimized=IsIconic(w);
        if(minimized&&!i.parked&&!explicitPick)return;
        if(coversDisplay(w,screen)){
            // Borderless fullscreen (e.g. a game): only bring it back, never
            // fit, move or shrink it, otherwise it loses fullscreen. If an
            // earlier refit left its stored normal rect short of the monitor,
            // put the placement back to the full monitor so it really fills
            // the screen instead of leaving a strip uncovered.
            if(minimized||i.parked){
                auto p=placement(w);
                auto r=screen.toScreen(p.rcNormalPosition);
                auto f=screen.full;
                if(r.left<=f.left&&r.top<=f.top&&r.right>=f.right&&r.bottom>=f.bottom)
                    ShowWindowAsync(w,i.maximized?SW_SHOWMAXIMIZED:SW_SHOWNOACTIVATE);
                else{
                    p.rcNormalPosition=f;p.flags=0;p.showCmd=SW_SHOWNOACTIVATE;
                    if(!SetWindowPlacement(w,&p))ShowWindowAsync(w,SW_SHOWNOACTIVATE);
                }
            }
            i.parked=false;return;
        }
        bool fresh=!i.fitted && options.fit;
        // A window that was maximized when it went off-stage must be refitted
        // into the stage area on return; otherwise it covers the card lanes
        // and makes the whole sidebar hide for a moment.
        bool refitMax=i.maximized&&options.fit;
        if((fresh||drop||refitMax)&&IsWindowEnabled(w)){
            bool sizable=(GetWindowLongPtr(w,GWL_STYLE)&WS_THICKFRAME)!=0;
            auto area=screen.area(options.recent,options.sides);
            i.autoMax=(i.autoMax||i.maximized)&&sizable&&!drop;
            RECT target=centered(i.last,area,i.autoMax,sizable,screen.px(depth*18));
            if(drop) {
                if(sizable && width(target)>width(area)*.8)
                    target.right=target.left+int(width(area)*.65);
                target=nearDrop(target,area,*drop);
            }
            if(!EqualRect(&i.last,&target)||i.maximized||minimized)position(i,target);
            i.fitted=true;
        }else if(minimized||i.parked){
            ShowWindowAsync(w,i.maximized?SW_SHOWMAXIMIZED:SW_SHOWNOACTIVATE);
        }
        i.parked=false;
    }
    void arrange(Options& options,bool explicitPick=false,POINT* drop=nullptr,HWND skip=nullptr){
        if(suspended||inMove)return;
        auto members=model.group(model.active);
        for(auto& i:model.items)if(!i.dismissed&&i.group!=model.active)park(i);
        int n=0;
        for(auto it=members.rbegin();it!=members.rend();++it){
            auto& i=**it;
            int depth=n++%4;
            if(i.hwnd==skip)continue;   // revealed when the grow animation ends
            reveal(i,options,depth,explicitPick,(i.hwnd==model.focus)?drop:nullptr);
        }
        if(explicitPick&&model.focus&&model.focus!=skip){
            auto w=model.focus;
            if(IsWindowEnabled(w))SetForegroundWindow(w);
            else if(auto popup=GetLastActivePopup(w))SetForegroundWindow(popup);
        }
    }
    Sides overlap() {
        Sides covered=0;
        auto consider=[&](HWND h){
            if(!h||pidOf(h)==GetCurrentProcessId()||IsIconic(h)||shellDesktop(h))return;
            if(IsZoomed(h)){covered=Both;return;}
            auto r=bounds(h);
            // A window being restored with ShowWindowAsync can briefly report
            // its old minimized (-32000) rect before it lands. It does not
            // actually cover a lane, so require a real intersection: checking
            // only r.left/r.right made the whole strip vanish for a moment.
            bool vertically=r.bottom>screen.work.top&&r.top<screen.work.bottom;
            bool l=r.left<screen.work.left+screen.lane()-screen.px(14)&&r.right>screen.work.left;
            bool rr=r.right>screen.work.right-screen.lane()+screen.px(14)&&r.left<screen.work.right;
            if(vertically&&l)covered|=Left;
            if(vertically&&rr)covered|=Right;
        };
        for(auto i:model.group(model.active))consider(i->hwnd);
        // The foreground window may be an opt-out app that has no card. Still
        // let the strip get out of its way when it covers a lane.
        if(!covered)consider(GetForegroundWindow());
        return covered;
    }
    void tile(const Options& opts){
        auto v=model.group(model.active);int n=int(v.size());if(n<2)return;
        auto r=screen.area(opts.recent,opts.sides);int gap=screen.px(10);
        int cols=(int)std::ceil(std::sqrt(double(n))),rows=(n+cols-1)/cols;
        int h=(height(r)-(rows-1)*gap)/rows;
        for(int k=0;k<n;k++){
            int columns=min(cols,n-k/cols*cols);
            int w=(width(r)-(columns-1)*gap)/columns;
            auto box=rect(r.left+(k%cols)*(w+gap),r.top+(k/cols)*(h+gap),w,h);
            if(!(GetWindowLongPtr(v[k]->hwnd,GWL_STYLE)&WS_THICKFRAME))box=centered(v[k]->last,box,false,false);
            position(*v[k],box);v[k]->fitted=true;v[k]->autoMax=false;
        }
    }
};
