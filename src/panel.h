#pragma once
#include "perspective.h"
#include "startup.h"

constexpr UINT MSG_PANEL=WM_APP+18;
constexpr int POSITION_FIRST=30,ANGLE_FIRST=40,DIRECTION_FIRST=50,SPEED_BASE=30000;
constexpr int TAB_ROW=60,OPT_GLASS=61,OPT_PINCH=62,OPT_STARTUP=63,OPT_ADMIN=64,OPT_UPDATE=65,OPT_IGNORE=66;
constexpr const wchar_t* directionLabels[]={L"外侧更近",L"内侧更近"};
constexpr Sides sideChoices[]={Left,Both,Right};
constexpr const wchar_t* sideLabels[]={L"左侧",L"双侧",L"右侧"};
constexpr const wchar_t* angleLabels[]={L"16°",L"24°",L"32°"};
inline int choiceIndex(Sides s){return s==Left?0:s==Both?1:2;}
inline constexpr wchar_t panelType[]=L"StageLite.Controls";
inline bool darkMode(){
    DWORD light=1,size=4;
    RegGetValue(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return light==0;
}
struct Paint {
    gp::Graphics& g;
    DWORD ink,muted,accent,paper,box,line,track,hot,chip;
    bool night,liquid;
    Paint(gp::Graphics& gc,bool dark,bool glass=false):g(gc),night(dark),liquid(glass){
        ink=dark?0xfff5f5f7:0xff191a20;muted=dark?0xffb3b5bd:0xff656972;
        accent=dark?0xff1689ff:0xff007aff;paper=dark?0xff232327:0xfff3f4f7;
        box=dark?0xff323236:0xffffffff;line=dark?0xff45454c:0xffe7e8ed;
        track=dark?0xff65656b:0xffcdcdd3;hot=dark?0xff42434a:0xffeaf2fe;
        chip=dark?0xff4a4a50:0xffededf1;
        if(glass){
            muted=dark?0xffccd6ed:0xff475873;accent=dark?0xff338eff:0xff0868eb;
            line=dark?0x38cde1ff:0x24577397;chip=dark?0x66647797:0x2443699d;
            hot=dark?0x397690bd:0x65e4f2ff;track=dark?0xff596784:0xffaebdda;
        }
        g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gp::TextRenderingHintAntiAliasGridFit);
    }
    void r(float x,float y,float w,float h,float radius,DWORD fill){rounded(g,x,y,w,h,radius,fill);}
    void frost(float x,float y,float w,float h,float radius,DWORD a,DWORD b){
        gp::GraphicsPath path;roundPath(path,x,y,w,h,radius);
        gp::LinearGradientBrush fill(gp::PointF(x,y),gp::PointF(x+w*.36f,y+h),
                                     gp::Color(a),gp::Color(b));
        fill.SetWrapMode(gp::WrapModeTileFlipXY);g.FillPath(&fill,&path);
        gp::LinearGradientBrush tint(gp::PointF(x,y),gp::PointF(x+w*.52f,y+h),
                                     gp::Color(0xfaffffff),gp::Color(0xaaffffff));
        gp::Color c[]={gp::Color(night?0x99ffffff:0xffffffff),gp::Color(0x28ffffff),gp::Color(0xbcf3ffff)};
        float steps[]={0,.5f,1};tint.SetInterpolationColors(c,steps,3);
        tint.SetWrapMode(gp::WrapModeTileFlipXY);
        gp::Pen border(&tint,1.1f);g.DrawPath(&border,&path);
    }
    void backdrop(int w,int h,bool native){
        if(!liquid){g.Clear(gp::Color(paper));return;}
        g.Clear(gp::Color(native?(night?0x9b0f1a32:0xa5dfebff):(night?0xff111c33:0xffe1edff)));
        gp::LinearGradientBrush light(gp::PointF(0,0),gp::PointF(float(w),float(h)*.9f),
            gp::Color(night?0x62337693:0x9575d7ff),gp::Color(night?0x5630419c:0x998a95fc));
        gp::Color c[]={gp::Color(night?0x6b26638d:0x7071d8ff),gp::Color(night?0x28284768:0x4dffffff),
                       gp::Color(night?0x80513a8c:0x66a798ff),gp::Color(night?0x44318188:0x6086f6eb)};
        float pos[]={0,.36f,.77f,1};light.SetInterpolationColors(c,pos,4);
        light.SetWrapMode(gp::WrapModeTileFlipXY);g.FillRectangle(&light,0,0,w,h);
    }
    void section(int y,int h){
        if(!liquid){r(18,y,324,h,13,box);return;}
        r(18,y+2,324,h,16,night?0x17050c24:0x0d28497d);
        frost(18,float(y),324,float(h),16,night?0x70334661:0xc2ffffff,night?0x572c3754:0x75f3f9ff);
    }
    void tabs(bool general,int hover){
        if(liquid)frost(18,69,324,34,17,night?0x5e7d90b4:0x6aafc6ef,night?0x50323857:0x50ffffff);
        else r(18,69,324,34,12,night?0xff36363c:0xffe3e6ed);
        float x=general?180:21;
        if(hover==TAB_ROW)r(general?21:180,72,159,28,12,0x1bffffff);
        r(x,73,159,28,liquid?14:10,0x15002348);
        if(liquid)frost(x,72,159,28,14,night?0x977a92ac:0xf0ffffff,night?0x884d6186:0x9effffff);
        else r(x,72,159,28,10,night?0xff606169:0xffffffff);
        label(L"窗口与动画",21,69,159,34,13,general?muted:ink,!general,1);
        label(L"通用与外观",180,69,159,34,13,general?ink:muted,general,1);
    }
    void dot(float x,float y,float rad,DWORD color){
        gp::SolidBrush brush{gp::Color(color)};g.FillEllipse(&brush,x-rad,y-rad,rad*2,rad*2);
    }
    void label(const wchar_t *s,float x,float y,float w,float h,float size,DWORD color,
               bool bold=false,int align=0){
        gp::Font f(L"Microsoft YaHei UI",size,bold?gp::FontStyleBold:gp::FontStyleRegular,gp::UnitPixel);
        gp::StringFormat fmt;
        fmt.SetAlignment((gp::StringAlignment)align);fmt.SetLineAlignment(gp::StringAlignmentCenter);
        fmt.SetFormatFlags(gp::StringFormatFlagsNoWrap);fmt.SetTrimming(gp::StringTrimmingEllipsisCharacter);
        gp::SolidBrush b{gp::Color(color)};g.DrawString(s,-1,&f,gp::RectF(x,y,w,h),&fmt,&b);
    }
    void toggle(float x,float y,bool value,float scale=1){
        auto saved=g.Save();g.TranslateTransform(x,y);g.ScaleTransform(scale,scale);
        if(liquid)frost(0,0,36,21,11,value?0xff35a8ff:track,value?0xff1858fa:(night?0xff405169:0xff8296b6));
        else r(0,0,36,21,11,value?accent:track);
        float cx=value?25.5f:10.5f;
        dot(cx,11.35f,9.1f,0x20000000);dot(cx,10.5f,8.7f,0xffffffff);
        g.Restore(saved);
    }
    void wave(float y,float a,float b,float end,DWORD from,DWORD to){
        gp::GraphicsPath p;p.StartFigure();p.AddBezier(-2.f,y,125.f,a,196.f,b,326.f,end);
        p.AddLine(326,121,-2,121);p.CloseFigure();
        gp::LinearGradientBrush fill(gp::Point(0,0),gp::Point(310,110),gp::Color(from),gp::Color(to));
        fill.SetWrapMode(gp::WrapModeTileFlipXY);
        g.FillPath(&fill,&p);
    }
    void sky(){
        gp::LinearGradientBrush fill(gp::Point(0,0),gp::Point(38,120),gp::Color(0xff7cbaff),gp::Color(0xffffd1c5));
        fill.SetWrapMode(gp::WrapModeTileFlipXY);g.FillRectangle(&fill,0,0,324,117);
        wave(67,71,-14,7,0xff80c4ff,0xff4265de);
        wave(74,27,94,15,0xffe8a9c9,0xffffdb9d);
        wave(86,10,165,42,0xffff821a,0xffff5086);
        wave(28,140,42,106,0xff9a3ec8,0xff3f4dda);
        wave(66,145,58,115,0xff2145b5,0xff693ad8);
    }
    void mini(float x,float y,float w,float h,DWORD color,bool detailed,bool icon=false){
        auto state=g.Save();g.TranslateTransform(x,y);g.ScaleTransform(w/136,h/86);
        for(int j=1;j<=5;++j)r(-j,2-j,136+2*j,86+2*j,7+j,0x0b102046);
        r(0,0,136,86,7,0xfaffffff);
        r(0,0,37,86,7,0xffe8ecf6);r(17,0,20,86,0.1f,0xffe8ecf6);
        for(int j=0;j<3;j++)dot(7+j*5.5f,7,1.85f,j==0?0xffff6259:j==1?0xffffba31:0xff26c244);
        r(5,19,27,7,2,0xffc8d7f5);
        for(int j=0;j<4;j++)r(8,31+j*9,18+(j&1)*4,3,1.5f,0xffc3cbd8);
        r(45,9,34,4,2,0xffaebbcf);
        if(detailed){
            r(45,20,82,32,4,color);
            r(52,27,26,4,2,0xe0ffffff);r(52,36,43,2,1,0xb0ffffff);
            dot(113,34,9,0x33ffffff);dot(113,34,5,0x70ffffff);
            for(int j=0;j<3;j++){
                r(45+j*29,59,24,17,3,j==0?0xffd9e5ff:j==1?0xffd4f2ed:0xffffe7c9);
                r(45+j*29,79,15,2,1,0xffd4d9e3);
            }
        }else{
            r(45,20,82,42,4,color);r(45,67,56,4,2,0xffd4d9e3);
        }
        g.Restore(state);
        if(icon){r(x-2,y+h-6,10,10,2.5f,0xffffffff);r(x-.8f,y+h-4.8f,7.6f,7.6f,1.8f,color);}
    }
    void shelf(float y,Sides side,int depth,DWORD color,bool outerNear,bool behind=false){
        float h=25,w=1.65f*h*Projection::widthPerHeight((float)tiltAngle(depth));
        float x=26.f-w*.5f+(behind?(outerNear?4.f:-4.f):0.f);
        if(side==Right)x=324-x-w;
        auto state=g.Save();g.TranslateTransform(x,y-(behind?4.f:0.f));
        Projection p(w,h,side,float(tiltAngle(depth)),outerNear);
        gp::GraphicsPath shape;p.path(shape,2.5f);
        g.TranslateTransform(0,1.3f);
        for(float d:{5.f,3.f,1.f}){
            gp::Pen shadow(gp::Color(0x200f1c46),d);g.DrawPath(&shadow,&shape);
        }
        g.TranslateTransform(0,-1.3f);
        gp::SolidBrush front(gp::Color(behind?0xffd4dcef:0xfff8fbff));g.FillPath(&front,&shape);
        auto quad=[&](float l,float t,float r,float b,DWORD col){
            gp::PointF corners[]={p.at(l,t),p.at(r,t),p.at(r,b),p.at(l,b)};
            gp::SolidBrush br{gp::Color(col)};g.FillPolygon(&br,corners,4);
        };
        quad(.04f,.08f,.28f,.93f,0xffd4def0);
        quad(.34f,.18f,.94f,.63f,color);
        quad(.34f,.72f,.81f,.78f,0xffbcc5da);quad(.34f,.83f,.68f,.87f,0xffc8d0e2);
        if(!behind){
            float iconX=side==Left?-2:w-8;
            r(iconX,15,10,10,2.6f,0xffffffff);r(iconX+1,16,8,8,2,color);
        }
        g.Restore(state);
    }
    void segment(int y,int selected,const wchar_t* const labels[]){
        r(144,y+7,185,30,8,chip);
        r(146+selected*60,y+10,61,24,6,0x12000000);
        r(146+selected*60,y+9,61,25,6,box==0xffffffff?0xffffffff:0xff73747b);
        for(int k=0;k<3;k++)label(labels[k],146+60*k,y,61,44,13,ink,selected==k,1);
    }
    void illustration(bool on,const Options& o,bool general=false){
        auto state=g.Save();
        g.TranslateTransform(18,115);g.ScaleTransform(1,.78f);
        gp::GraphicsPath crop;roundPath(crop,0,0,324,117,13);g.SetClip(&crop);
        sky();
        if(general){
            for(int n=5;n>0;n--)r(75-n,23-n,174+2*n,80+2*n,40+n,0x10111f58);
            if(liquid){
                // Magnify just the artwork behind the preview lens. No desktop capture.
                auto lens=g.Save();gp::GraphicsPath cropLens;roundPath(cropLens,75,18,174,80,40);
                g.SetClip(&cropLens,gp::CombineModeIntersect);
                g.TranslateTransform(-32,-23);g.ScaleTransform(1.22f,1.55f);sky();g.Restore(lens);
                frost(75,18,174,80,40,0x82465b94,0x9b182965);
                gp::Pen shine(gp::Color(0xc8ffffff),1.7f);g.DrawArc(&shine,78,21,75,73,194,74);
                g.DrawArc(&shine,171,21,75,73,16,66);
            }else r(75,18,174,80,40,0xfff4f6ff);
            auto badge=g.Save();g.TranslateTransform(91,31);g.ScaleTransform(1,1.28f);
            mark(g,0,0,42);
            DWORD text=liquid?0xffffffff:0xff1b2745;
            label(L"StageLite",53,-2,94,25,17,text,true);
            label((wstring(L"版本 ")+versionText).c_str(),54,21,90,20,12,text);
            g.Restore(badge);
        }else if(on){
            for(auto side:{Left,Right})if(o.sides&side){
                if(o.recent){
                    bool left=side==Left;
                    shelf(10,side,o.depth,left?0xff3b88f7:0xff7a61eb,o.outerNear);
                    if(o.together)shelf(46,side,o.depth,0xff7489cb,o.outerNear,true);
                    shelf(46,side,o.depth,left?0xff24bc98:0xffff6840,o.outerNear);
                    shelf(82,side,o.depth,left?0xfff79638:0xff138fb7,o.outerNear);
                }else r(side==Left?0:321,42,3,33,1.5f,0xeafafaff);
            }
            float shift=o.recent?(o.sides==Left?18.f:o.sides==Right?-18.f:0.f):0.f;
            mini(o.fit?94.f+shift:66.f,14,137,88,0xff548ffc,true);
        }else{
            mini(31,12,126,80,0xff3cbca4,true);
            mini(174,26,130,82,0xffff9152,true);mini(86,19,128,81,0xff548ffc,true);
        }
        g.Restore(state);
    }
};
struct Panel{
    static constexpr int W=360,H=694;
    static constexpr int order[]={0,TAB_ROW,8,9,11,1,2,3,4,5,10,6,7};
    static constexpr int more[]={0,TAB_ROW,OPT_GLASS,OPT_PINCH,OPT_STARTUP,OPT_ADMIN,OPT_UPDATE,OPT_IGNORE,6,7};
    static constexpr int speedStart=128,speedEnd=270;
    HWND owner{},window{};
    Options* opt=nullptr;
    bool enabled=true,dark=false,hotkey=true,keyboard=false;
    bool general=false,admin=false,checking=false,acrylic=false,highContrast=false;
    Startup startup;
    Startup::State login=Startup::State::Off;
    int dpi=96,hover=-1,focus=0,pressed=-1,windows=0,sets=0;
    int dragSpeed=0;
    static int rateAt(int x){
        int raw=speedMin+MulDiv(clamp(x,speedStart,speedEnd)-speedStart,speedMax-speedMin,speedEnd-speedStart);
        return snapSpeed(raw);
    }
    static int rateX(int rate){return speedStart+MulDiv(rate-speedMin,speedEnd-speedStart,speedMax-speedMin);}
    void track(int x){
        int value=rateAt(x);
        if(value!=dragSpeed){dragSpeed=value;refresh();}
    }
    void refresh(){if(window&&IsWindowVisible(window))InvalidateRect(window,nullptr,FALSE);}
    void material(){
        HIGHCONTRAST hc{};hc.cbSize=sizeof hc;
        highContrast=SystemParametersInfo(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON);
        auto type=opt->glass&&!highContrast?DWMSBT_TRANSIENTWINDOW:DWMSBT_NONE;
        auto hr=DwmSetWindowAttribute(window,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof type);
        acrylic=type==DWMSBT_TRANSIENTWINDOW&&SUCCEEDED(hr);
        MARGINS m=acrylic?MARGINS{-1,-1,-1,-1}:MARGINS{1,1,1,1};
        if(FAILED(DwmExtendFrameIntoClientArea(window,&m)))acrylic=false;
        refresh();
    }
    static int rowY(int id){return 218+(id-OPT_GLASS)*70+(id>=OPT_ADMIN?14:0);}
    void drawGeneral(Paint& p){
        p.section(218,210);p.section(442,140);
        auto startupHint=login==Startup::State::Moved?(admin?L"开机启动将改用管理员方式，点按更新":L"启动路径已变更，点按更新"):
            login==Startup::State::Unavailable?L"启动文件夹不可用，请检查权限":
            (admin?L"登录 Windows 时以管理员权限启动":L"登录 Windows 时以普通权限启动");
        auto sheet=[&](int id,const wchar_t* title,const wchar_t* detail,const wchar_t* action=nullptr,bool inactive=false){
            int y=rowY(id);
            if(id!=OPT_GLASS&&id!=OPT_ADMIN)p.r(32,y,296,.8f,.4f,p.line);
            if(hover==id&&!inactive)p.r(22,y+4,316,62,12,p.hot);
            p.label(title,31,y+9,195,26,14,p.ink,true);
            p.label(detail,31,y+33,action?205:253,25,11.7f,p.muted);
            if(action){
                p.r(243,y+19,86,32,16,dark?0x50a6c5ff:0x241977e7);
                p.label(action,243,y+19,86,32,12.5f,inactive?p.muted:(dark?0xffcee4ff:p.accent),true,1);
            }else p.toggle(292,y+24,id==OPT_GLASS?opt->glass:id==OPT_PINCH?opt->pinch:login==Startup::State::On);
        };
        sheet(OPT_GLASS,L"液态玻璃",highContrast?L"高对比度模式下使用实色背景":L"为设置面板和预览边缘添加透光效果");
        sheet(OPT_PINCH,L"双指捏合移出侧栏",L"在预览上向内捏合，应用继续运行");
        sheet(OPT_STARTUP,L"开机自启动",startupHint);
        sheet(OPT_ADMIN,L"兼容管理员应用",admin?L"本次运行已获得管理员权限":L"管理以更高权限运行的窗口",admin?L"已启用":L"本次启用",admin);
        sheet(OPT_UPDATE,L"软件更新",L"从 GitHub 检查最新正式版",checking?L"检查中…":L"检查更新",checking);
        p.label(L"移出后可从任务栏找回。",12,588,200,34,12,p.muted,false,0);
        if(hover==OPT_IGNORE)p.r(224,586,116,34,9,p.hot);
        p.label(L"不参与的应用…",224,586,116,34,12.5f,dark?0xffcee4ff:p.accent,true,1);
    }
    void draw(HDC dest,RECT rc){
        Surface temp(width(rc),height(rc));if(!temp.pixels)return;
        {
            gp::Bitmap bitmap(temp.w,temp.h,temp.w*4,PixelFormat32bppPARGB,(BYTE*)temp.pixels);
            gp::Graphics g(&bitmap);g.ScaleTransform(dpi/96.f,dpi/96.f);
            Paint p(g,dark,opt->glass&&!highContrast);p.backdrop(W,H,acrylic);
            mark(g,19,16,39);
            p.label(L"台前调度",69,10,184,28,18,p.ink,true);
            wstring detail=enabled?L"主屏   ·   "+std::to_wstring(windows)+L" 个窗口   ·   "+std::to_wstring(sets)+L" 组":L"已暂停，窗口已还原";
            p.label(detail.c_str(),69,37,211,20,12,p.muted);
            p.toggle(298,23,enabled,1.18f);
            p.tabs(general,hover);
            p.illustration(enabled,*opt,general);
            if(general)drawGeneral(p);
            else{
            p.section(218,132);
            p.r(32,262,296,.8f,.4f,p.line);
            p.r(32,306,296,.8f,.4f,p.line);
            if(hover==8||hover==9)p.r(22,221+(hover-8)*44,316,38,9,p.hot);
            p.label(L"侧栏位置",31,218,106,44,14,p.ink);
            p.segment(218,choiceIndex(opt->sides),sideLabels);
            p.label(L"立体角度",31,262,106,44,14,p.ink);
            p.segment(262,opt->depth-1,angleLabels);
            if(hover==11)p.r(22,309,316,38,9,p.hot);
            p.label(L"景深方向",31,306,106,44,14,p.ink);
            p.r(144,313,185,30,8,p.chip);
            p.r(opt->outerNear?146:237,316,90,24,6,0x12000000);
            p.r(opt->outerNear?146:237,315,90,25,6,dark?0xff73747b:0xffffffff);
            for(int i=0;i<2;i++)p.label(directionLabels[i],146+i*91,306,90,44,13,p.ink,opt->outerNear==(i==0),1);
            auto settings=g.Save();g.TranslateTransform(0,44);
            p.section(318,264);
            const wchar_t* labels[]={L"",L"显示最近使用的窗口",L"自动居中并留出侧边空间",L"同一应用的窗口",L"点按桌面收起窗口",L"切换动画"};
            for(int i=1;i<=5;i++){
                int y=318+(i-1)*44;
                if(i>1)p.r(32,y,296,.8f,.4f,p.line);
                if(hover==i)p.r(22,y+3,316,38,9,p.hot);
                p.label(labels[i],31,y,181,44,14,p.ink);
                if(i==3){
                    p.r(211,y+8,118,28,8,p.chip);
                    p.r(opt->together?213:270,y+10,57,24,6,dark?0xff73747b:0xffffffff);
                    p.label(L"一起",212,y,59,44,12.8f,p.ink,opt->together,1);
                    p.label(L"逐个",270,y,58,44,12.8f,p.ink,!opt->together,1);
                }else p.toggle(292,y+11.5f,*opt->option(i));
            }
            p.r(32,538,296,.8f,.4f,p.line);
            if(hover==10&&opt->motion)p.r(22,541,316,38,9,p.hot);
            auto value=dragSpeed?dragSpeed:opt->speed;
            int cx=rateX(value);
            p.label(L"动画速率",31,538,96,44,14,opt->motion?p.ink:p.muted);
            p.r(speedStart,558,speedEnd-speedStart,4,2,p.chip);
            if(cx>speedStart)p.r(speedStart,558,cx-speedStart,4,2,opt->motion?p.accent:p.track);
            for(int v:{50,100,150,200})
                p.dot(rateX(v),560,1.25f,v<value&&opt->motion?0x99ffffff:p.track);
            p.dot(cx,561,9.5f,0x16041435);p.dot(cx,560.5f,8.9f,0x22000000);
            p.dot(cx,560,8.1f,opt->motion?0xffffffff:0xffdfdfe4);
            if(dragSpeed)p.dot(cx,560,3,p.accent);
            p.label(speedLabel(value).c_str(),282,538,49,44,13,opt->motion?p.accent:p.muted,true,2);
            g.Restore(settings);
            }
            auto footer=g.Save();g.TranslateTransform(0,44);
            if(hover==6)p.r(12,598,108,36,9,p.hot);
            p.label(L"退出并还原",20,598,108,36,13,p.muted,false,0);
            p.label(hotkey?L"开关   Ctrl + Alt + 空格":L"快捷键被占用",116,598,150,36,12,p.muted,false,2);
            p.r(278,600,64,32,8,hover==7?0xff0069e4:p.accent);
            p.label(L"完成",278,598,64,36,14,0xffffffff,true,1);
            g.Restore(footer);
            if(keyboard){
                gp::Pen pen(gp::Color(p.accent),1.5f);gp::GraphicsPath path;
                if((focus>=1&&focus<=7)||focus==10)g.TranslateTransform(0,44);
                if(focus==0)roundPath(path,294,19,51,33,15);
                else if(focus==TAB_ROW)roundPath(path,18,69,324,34,16);
                else if(focus>=OPT_GLASS&&focus<=OPT_UPDATE)roundPath(path,21,rowY(focus)+3,318,64,12);
                else if(focus==OPT_IGNORE)roundPath(path,221,583,122,40,11);
                else if(focus==10)roundPath(path,21,540,318,40,10);
                else if(focus==11)roundPath(path,21,308,318,40,10);
                else if(focus>=8)roundPath(path,21,220+44*(focus-8),318,40,10);
                else if(focus<=5)roundPath(path,21,320+44*(focus-1),318,40,10);
                else if(focus==6)roundPath(path,12,598,108,36,9);
                else roundPath(path,275,597,70,38,10);
                g.DrawPath(&pen,&path);
            }
        }
        BitBlt(dest,0,0,temp.w,temp.h,temp.dc,0,0,SRCCOPY);
    }
    int hit(int x,int y){
        if(x<12||x>346)return -1;
        if(x>=283&&y>=10&&y<=60)return 0;
        if(y>=69&&y<103&&x>=18&&x<342)return TAB_ROW;
        if(y>=641&&y<=680)return x<120?6:x>273?7:-1;
        if(general){
            for(int id=OPT_GLASS;id<=OPT_UPDATE;id++)
                if(y>=rowY(id)&&y<rowY(id)+70){
                    if((id==OPT_ADMIN&&admin)||(id==OPT_UPDATE&&checking))return -1;
                    return id;
                }
            if(y>=584&&y<622&&x>=222&&x<=342)return OPT_IGNORE;
            return -1;
        }
        if(y>=218&&y<306)return (y-218)/44+8;
        if(y>=306&&y<350)return 11;
        if(y>=350)y-=44;
        if(y>=318&&y<538)return (y-318)/44+1;
        if(y>=538&&y<582&&x>=speedStart-12&&opt->motion)return 10;
        return -1;
    }
    int setting(int row,int x=-1,int dir=1)const{
        if(row==11)return DIRECTION_FIRST+(x>=144?int(x>=237):int(opt->outerNear));
        int old=row==8?choiceIndex(opt->sides):opt->depth-1;
        int next=x>=144?clamp((x-146)/60,0,2):(old+dir+3)%3;
        return (row==8?POSITION_FIRST:ANGLE_FIRST)+next;
    }
    void act(int what,int x=-1,int dir=1){
        if(what==TAB_ROW){
            general=x<0?!general:x>=180;focus=TAB_ROW;hover=-1;
            if(general)login=startup.state();
            refresh();
        }
        else if(what==10&&opt->motion)PostMessage(owner,MSG_PANEL,SPEED_BASE+100,0);
        else if(what==8||what==9||what==11)PostMessage(owner,MSG_PANEL,setting(what,x,dir),0);
        else if(what==7)ShowWindow(window,SW_HIDE);
        else if(what>=0)PostMessage(owner,MSG_PANEL,what,0);
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE)SetWindowLongPtr(w,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCT*)lp)->lpCreateParams);
        auto self=(Panel*)GetWindowLongPtr(w,GWLP_USERDATA);
        if(!self)return DefWindowProc(w,msg,wp,lp);
        int x=MulDiv(GET_X_LPARAM(lp),96,self->dpi),y=MulDiv(GET_Y_LPARAM(lp),96,self->dpi);
        int part=self->hit(x,y);
        switch(msg){
        case WM_NCCALCSIZE:return 0;
        case WM_CLOSE:ShowWindow(w,SW_HIDE);return 0;
        case WM_ACTIVATE:
            if(LOWORD(wp)==WA_INACTIVE)ShowWindow(w,SW_HIDE);
            return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);RECT rc{};GetClientRect(w,&rc);
            self->draw(dc,rc);EndPaint(w,&ps);
            return 0;
        }
        case WM_MOUSEMOVE:{
            TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,w,0};TrackMouseEvent(&t);
            if(self->pressed==10&&self->dragSpeed)self->track(x);
            if(self->hover!=part||self->keyboard){
                self->hover=part;self->keyboard=false;self->refresh();
            }
            SetCursor(LoadCursor(nullptr,part>=0?IDC_HAND:IDC_ARROW));return 0;
        }
        case WM_MOUSELEAVE:self->hover=-1;self->refresh();return 0;
        case WM_LBUTTONDOWN:
            if(part<0&&y<65){SendMessage(w,WM_NCLBUTTONDOWN,HTCAPTION,0);return 0;}
            if(part==10&&x<284)self->track(x);
            self->pressed=part;SetCapture(w);return 0;
        case WM_LBUTTONUP:{
            int last=self->pressed;bool dragged=self->dragSpeed!=0;
            self->pressed=-1;self->dragSpeed=0;
            ReleaseCapture();
            if(last==10&&dragged){
                self->focus=10;PostMessage(self->owner,MSG_PANEL,SPEED_BASE+rateAt(x),0);
            }else if(last==part && part>=0){
                self->focus=part;
                if(part!=3||x<210||(x>=270)==self->opt->together)self->act(part,x);
            }
            return 0;
        }
        case WM_CAPTURECHANGED:case WM_CANCELMODE:
            if(self->pressed!=-1){self->pressed=-1;self->dragSpeed=0;self->refresh();}
            return 0;
        case WM_KEYDOWN:
            if(wp==VK_ESCAPE)self->act(7);
            else if(wp==VK_TAB&&(GetKeyState(VK_CONTROL)&0x8000)){
                self->keyboard=true;self->act(TAB_ROW);
            }
            else if(wp==VK_TAB||wp==VK_DOWN||wp==VK_UP){
                auto list=self->general?more:order;
                int count=int(self->general?std::size(more):std::size(order));
                int ix=int(std::find(list,list+count,self->focus)-list);
                int dir=wp==VK_UP||(wp==VK_TAB&&(GetKeyState(VK_SHIFT)&0x8000))?-1:1;
                do{ix=(ix+dir+count)%count;}while((list[ix]==10&&!self->opt->motion)||
                    (list[ix]==OPT_ADMIN&&self->admin)||(list[ix]==OPT_UPDATE&&self->checking));
                self->focus=list[ix];
                self->keyboard=true;self->refresh();
            }else if((wp==VK_LEFT||wp==VK_RIGHT||wp==VK_HOME||wp==VK_END)&&self->focus==10&&self->opt->motion){
                int value=wp==VK_HOME?speedMin:wp==VK_END?speedMax:
                          snapSpeed(self->opt->speed+(wp==VK_LEFT?-speedStep:speedStep));
                self->keyboard=true;PostMessage(self->owner,MSG_PANEL,SPEED_BASE+value,0);
            }else if((wp==VK_LEFT||wp==VK_RIGHT)&&self->focus==TAB_ROW){
                self->keyboard=true;self->act(TAB_ROW,wp==VK_LEFT?30:250);
            }else if((wp==VK_LEFT||wp==VK_RIGHT)&&self->focus>=8&&self->focus<=11){
                self->keyboard=true;self->act(self->focus,-1,wp==VK_LEFT?-1:1);
            }else if(wp==VK_SPACE||wp==VK_RETURN)self->act(self->keyboard?self->focus:7);
            return 0;
        }
        return DefWindowProc(w,msg,wp,lp);
    }
    void init(HWND parent,Options* settings){
        owner=parent;opt=settings;
        startup.init();
        registerType(panelType,proc);
        window=CreateWindowEx(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,panelType,brand,WS_POPUP|WS_THICKFRAME,
            0,0,W,H,owner,nullptr,module,this);
        MARGINS margins{1,1,1,1};DwmExtendFrameIntoClientArea(window,&margins);
        int round=2;DwmSetWindowAttribute(window,DWMWA_WINDOW_CORNER_PREFERENCE,&round,sizeof round);
    }
    void open(const Screen& frame,bool centered=false){
        dark=darkMode();int darkFlag=dark;
        DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&darkFlag,sizeof darkFlag);
        material();if(general)login=startup.state();
        dpi=min(frame.dpi,(height(frame.work)-18)*96/H);
        int w=scaled(W,dpi),h=scaled(H,dpi);
        int x=frame.work.right-w-frame.px(12),y=frame.work.bottom-h-frame.px(12);
        if(!centered&&(opt->sides&Right)&&frame.work.right-frame.work.left>2*frame.lane()+w+frame.px(32))
            x-=frame.lane();
        if(centered){
            x=frame.work.left+(width(frame.work)-w)/2;y=frame.work.top+(height(frame.work)-h)/2;
        }
        keyboard=false;hover=-1;focus=0;
        SetWindowPos(window,HWND_TOPMOST,x,y,w,h,SWP_SHOWWINDOW);
        SetForegroundWindow(window);refresh();
    }
};
