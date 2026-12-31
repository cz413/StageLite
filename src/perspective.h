#pragma once
#include "base.h"
#include <dcomp.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

// macOS Stage Manager thumbnails are parallelograms: both vertical edges
// keep the same height and the top/bottom edges are sheared. The side nearest
// the screen edge sits higher; the side toward the screen centre sits lower.
// The shear is applied inside the card box so nothing is clipped.
struct Projection {
    float w=1,h=1,shear=0;
    static constexpr float rad=.01745329251994329577f;
    static float depth(float angle){return .26f*std::sin(angle*rad);}
    static float widthPerHeight(float angle){
        return std::cos(angle*rad)/(1+depth(angle));
    }
    Projection()=default;
    Projection(float width,float height,Sides side,float angle,bool outerNear=true):w(width),h(height){
        bool nearLeft=(side==Left)==outerNear;
        shear=(nearLeft?1.f:-1.f)*.33f*float(std::sin(angle*rad));
    }
    gp::PointF at(float u,float v)const{
        float s1=1.f-std::abs(shear);
        return {w*u,h*(.5f+(v-.5f)*s1+shear*(u-.5f))};
    }
    gp::PointF uv(float x,float y)const{
        float u=x/w;
        float s1=1.f-std::abs(shear);
        return {u,.5f+(y/h-.5f-shear*(u-.5f))/s1};
    }
    D3DMATRIX matrix(float inputW,float inputH)const{
        float s1=1.f-std::abs(shear);
        D3DMATRIX m{};
        m._11=w/inputW;m._12=shear*h/inputW;
        m._22=h*s1/inputH;m._33=1.f;
        m._42=h*(.5f-.5f*s1)-shear*h*.5f;m._44=1.f;
        return m;
    }
    void path(gp::GraphicsPath& p,float radius)const{
        float r=min(radius,.28f*min(w,h));
        float rx=r/w,ry=r/h;
        // Sample only the corners. Edges are exactly straight after projection.
        // Twelve segments per corner keep the rounded edge smooth when sheared.
        gp::PointF pts[52];int n=0;
        for(int c=0;c<4;c++){
            float u=(c==0||c==3)?rx:1-rx,v=c<2?ry:1-ry;
            for(int j=0;j<=12;j++){
                float a=(180+c*90+j*7.5f)*rad;
                pts[n++]=at(u+rx*std::cos(a),v+ry*std::sin(a));
            }
        }
        p.AddPolygon(pts,n);
    }
};
struct PageShape {
    RECT box{};
    Projection project;
    float radius=0;
};
// Insets and perspective are applied in local coordinates before anchoring the
// card to the monitor. Deeper pages peek out at the vanishing side.
inline PageShape pageShape(int cw,int ch,int availableW,int dpi,int count,int layer,
                           double aspect,Sides side,int depth,float open,bool outerNear=true,
                           int winW=0,int winH=0,double scale=0){
    auto px=[&](int n){return scaled(n,dpi);};
    float angle=tiltAngle(depth)+layer*2.5f;   // hover only scales; the tilt stays
    float ratio=float(aspect)*Projection::widthPerHeight(angle);
    int step=min(px(14),availableW/10);
    // Hover pops the card out: noticeably larger and flatter, like macOS.
    // Keep the enlarged card inside the lane so its border is never clipped.
    float hover=1.f+.24f*open;
    int offset=step*(outerNear?layer:count-layer-1);
    int margin=px(3)-(count-1)*px(4)+layer*px(10);
    int maxW=min(int(lround((availableW-(count-1)*step)*hover)),cw-px(14)-offset);
    int maxH=min(int(lround((ch-px(32)-(count-1)*px(7))*hover)),ch-2*std::abs(margin));
    int w,h;
    if(winW>0&&winH>0&&scale>0){
        // Scale the card from the real window instead of a fixed width: a
        // maximised window fills the lane, a half-size window gets about half
        // that width. Cards never shrink below a minimum size; below that the
        // whole card is scaled up proportionally. The box height compensates
        // for the shear so the sheared card keeps the window's proportions.
        float shear=std::abs(float(std::sin(angle*Projection::rad)))*.33f;
        float s1=1.f-shear;
        double rawW=winW*scale,rawH=winH*scale;
        double minW=px(150),minH=px(90);
        double grow=max(1.0,max(minW/rawW,minH/rawH));
        rawW*=grow*hover;rawH*=grow*hover;
        w=max(8,int(lround(rawW)));
        h=max(8,int(lround(rawH/s1)));
        if(w>maxW){h=int(lround(h*double(maxW)/w));w=maxW;}
        if(h>maxH){w=int(lround(w*double(maxH)/h));h=maxH;}
    }else{
        h=max(8,min(maxH,int(lround(maxW/ratio))));
        w=max(8,min(maxW,int(lround(h*ratio))));
    }
    int x=px(14)+(maxW-w)/2+offset;
    int y=(ch-h)/2-px(3)+(count-1)*px(4)-layer*px(10);
    if(side==Right)x=cw-w-x;
    return {rect(x,y,w,h),Projection(float(w),float(h),side,angle,outerNear),
        min(8.f*dpi/96.f,min(w,h)*.25f)};   // Windows 11 window radius (8 px)
}

// Shared DWM visuals are an optional Windows-specific fast path. All mutable
// state lives on the UI thread. No D3D renderer, capture session or texture
// readback is created by the application.
struct PerspectiveDevice {
    using SharedVisual=HRESULT(WINAPI*)(HWND,HWND,DWORD,DWM_THUMBNAIL_PROPERTIES*,
                                       void*,void**,HTHUMBNAIL*);
    ComPtr<IDCompositionDesktopDevice> dcomp;
    SharedVisual shared=nullptr;
    bool checked=false;
    HRESULT status=S_FALSE;
    bool ready(){
        if(checked)return shared&&dcomp;
        checked=true;
        // This internal export has no public ABI guarantee. Restrict the fast
        // path to Windows 10/11 builds with its known signature. Fall back to
        // standard DWM thumbnails if it or DirectComposition is unavailable.
        auto dwm=GetModuleHandle(L"dwmapi.dll");
        if(!dwm)return false;
        using Version=LONG(WINAPI*)(OSVERSIONINFOW*);
        OSVERSIONINFOW version{};version.dwOSVersionInfoSize=sizeof version;
        auto getVersion=(Version)(void*)GetProcAddress(GetModuleHandle(L"ntdll.dll"),"RtlGetVersion");
        if(!getVersion||getVersion(&version)!=0||version.dwMajorVersion!=10||
           version.dwBuildNumber<19041||version.dwBuildNumber>27999)return false;
        auto proc=GetProcAddress(dwm,MAKEINTRESOURCEA(147));
        if(!proc)return false;
        status=DCompositionCreateDevice2(nullptr,IID_PPV_ARGS(dcomp.GetAddressOf()));
        if(FAILED(status))return false;
        shared=(SharedVisual)(void*)proc;
        return true;
    }
    void reset(){dcomp.Reset();shared=nullptr;checked=false;status=S_FALSE;}
};
struct SharedPage {
    ComPtr<IDCompositionTarget> target;
    ComPtr<IDCompositionVisual2> plane,frame,image;
    ComPtr<IDCompositionMatrixTransform3D> transform;
    ComPtr<IDCompositionEffectGroup> fx;
    ComPtr<IDCompositionRectangleClip> clip;
    HTHUMBNAIL thumb{};
    int tw=0,th=0;
    HRESULT status=S_FALSE;
    SharedPage()=default;
    SharedPage(const SharedPage&)=delete;
    SharedPage& operator=(const SharedPage&)=delete;
    ~SharedPage(){clear();}
    void clear(){
        if(target)target->SetRoot(nullptr);
        if(thumb)DwmUnregisterThumbnail(thumb);
        thumb=nullptr;
        image.Reset();frame.Reset();plane.Reset();transform.Reset();fx.Reset();clip.Reset();target.Reset();
    }
    bool fit(PerspectiveDevice& dev,const Projection& projection,float radius){
        if(!transform||!clip)return false;
        const float rx=radius*tw/projection.w,ry=radius*th/projection.h;
        clip->SetTopLeftRadiusX(rx);clip->SetTopRightRadiusX(rx);
        clip->SetBottomLeftRadiusX(rx);clip->SetBottomRightRadiusX(rx);
        clip->SetTopLeftRadiusY(ry);clip->SetTopRightRadiusY(ry);
        clip->SetBottomLeftRadiusY(ry);clip->SetBottomRightRadiusY(ry);
        status=transform->SetMatrix(projection.matrix(float(tw),float(th)));
        if(SUCCEEDED(status))status=dev.dcomp->Commit();
        return SUCCEEDED(status);
    }
    void opacity(PerspectiveDevice& dev,float a){
        if(fx&&SUCCEEDED(fx->SetOpacity(clamp(a,0.f,1.f))))dev.dcomp->Commit();
    }
    bool init(PerspectiveDevice& dev,HWND view,HWND src,int sourceW,int sourceH,const PageShape& shape){
        if(!dev.ready()||sourceW<1||sourceH<1)return false;
        // Use a thumbnail-sized intermediate rather than a full app-sized texture.
        float scale=min(1.f,1.6f*shape.project.h/sourceH);
        tw=max(1,int(lround(sourceW*scale)));th=max(1,int(lround(sourceH*scale)));
        DWM_THUMBNAIL_PROPERTIES props{};
        constexpr DWORD enable3D=0x04000000;
        props.dwFlags=DWM_TNP_VISIBLE|DWM_TNP_RECTDESTINATION|DWM_TNP_OPACITY|
                      DWM_TNP_RECTSOURCE|enable3D;
        props.fVisible=TRUE;props.opacity=255;
        props.rcSource=rect(0,0,sourceW,sourceH);props.rcDestination=rect(0,0,tw,th);
        auto d=dev.dcomp.Get();
        auto ok=[&](HRESULT hr){status=hr;return SUCCEEDED(hr);};
        if(!ok(d->CreateTargetForHwnd(view,TRUE,target.GetAddressOf()))||
           !ok(d->CreateVisual(plane.GetAddressOf()))||
           !ok(d->CreateVisual(frame.GetAddressOf()))||
           !ok(d->CreateMatrixTransform3D(transform.GetAddressOf()))||
           !ok(d->CreateEffectGroup(fx.GetAddressOf()))||
           !ok(d->CreateRectangleClip(clip.GetAddressOf()))||
           !ok(dev.shared(view,src,2,&props,d,(void**)image.GetAddressOf(),&thumb))||!thumb||!image||
           !ok(clip->SetLeft(0.f))||!ok(clip->SetTop(0.f))||
           !ok(clip->SetRight(float(tw)))||!ok(clip->SetBottom(float(th)))||
           !ok(frame->AddVisual(image.Get(),TRUE,nullptr))||!ok(frame->SetClip(clip.Get()))||
           !ok(plane->AddVisual(frame.Get(),TRUE,nullptr))||
           !ok(plane->SetBitmapInterpolationMode(DCOMPOSITION_BITMAP_INTERPOLATION_MODE_LINEAR))||
           !ok(fx->SetTransform3D(transform.Get()))||!ok(fx->SetOpacity(1.f))||
           !ok(plane->SetEffect(fx.Get()))||!ok(target->SetRoot(plane.Get()))||
           !fit(dev,shape.project,shape.radius)){
            clear();return false;
        }
        return true;
    }
};
