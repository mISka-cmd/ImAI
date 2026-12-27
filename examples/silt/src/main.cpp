#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <GL/gl.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_opengl2.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <cmath>
#include <algorithm>
#include <string>
#include <cstdio>
#include <vector>
#include <array>
#include <chrono>
#include <cstring>
#include "craft_hud.hpp"
#include "frame_budget.hpp"
#include "reveal.hpp"
namespace ui=ImGui;
using V=ImVec2;
using C=ImU32;
using std::string;
HWND hwnd;
ID3D11Device* device;
ID3D11DeviceContext* ctx;
IDXGISwapChain* chain;
ID3D11RenderTargetView* target;
ImFont *regular,*bold,*small,*logo,*icons;
ImDrawList* dl;
float scale=1;
int api=0,mode=1;
HDC dc;
HGLRC gl;
std::string apiLabel="Direct3D 11";
constexpr int W=1256,H=624;
constexpr float shellW=880.f, shellH=472.f, margin=32.f, top=76.f;
float X=margin,Y=top;
bool checkMode=false, compact=false, pendingCompact=false, restorePending=false;
bool closing=false, reducedMotion=false;
craft::Reveal menu;
const C white=IM_COL32(247,245,240,255),muted=IM_COL32(190,187,178,255),gold=IM_COL32(255,195,124,255),line=IM_COL32(255,255,255,29);
C alpha(C c,int a){return (c&0xffffff)|(C(std::clamp(a,0,255))<<24);}
void box(float x,float y,float w,float h,C c,float r=3){dl->AddRectFilled({x,y},{x+w,y+h},c,r);}
void rule(float x,float y,float w,C c=line){dl->AddLine({x,y},{x+w,y},c);}
void txt(float x,float y,const string& t,C c=white,ImFont* f=nullptr,float align=0){
 if(!f)f=regular;
 V sz=f->CalcTextSizeA(f->FontSize,1e5f,0,t.c_str());
 dl->AddText(f,f->FontSize,{roundf(x-align*sz.x),roundf(y-sz.y/2)},c,t.c_str());
}
void icon(float x,float y,const char* s,C c=muted){txt(x,y,s,c,icons,.5f);}
bool hit(const char* id,float x,float y,float w,float h){
 ui::SetCursorScreenPos({x,y});return ui::Button(id,{w,h});
}
void hint(const char* s){if(ui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))ui::SetTooltip("%s",s);}

using Pixels=std::vector<C>;
struct Texture {
 ImTextureID id{};
 ID3D11ShaderResourceView* srv=nullptr;
 GLuint name=0;
 bool upload(const Pixels& pixels){
  if(api){
   glGenTextures(1,&name);glBindTexture(GL_TEXTURE_2D,name);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
   glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,W,H,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
   id=ImTextureID(name);return glGetError()==GL_NO_ERROR;
  }
  D3D11_TEXTURE2D_DESC d{};d.Width=W;d.Height=H;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
  d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  D3D11_SUBRESOURCE_DATA data{pixels.data(),4*W,0};
  ID3D11Texture2D* tex=nullptr;
  if(FAILED(device->CreateTexture2D(&d,&data,&tex)))return false;
  auto hr=device->CreateShaderResourceView(tex,nullptr,&srv);tex->Release();
  id=(ImTextureID)(uintptr_t)srv;return SUCCEEDED(hr);
 }
 void release(){if(srv)srv->Release();if(name)glDeleteTextures(1,&name);}
} scene,surface[3];
int byteAt(C c,int k){return (c>>k)&255;}
C mix(C a,C b,float u){
 u=std::clamp(u,0.f,1.f);
 auto ch=[&](int k){return int(byteAt(a,k)*(1-u)+byteAt(b,k)*u+.5f);};
 return IM_COL32(ch(0),ch(8),ch(16),255);
}
int pos(int x,int y){return std::clamp(y,0,H-1)*W+std::clamp(x,0,W-1);}
C sample(const Pixels& p,float x,float y){
 int a=int(floorf(x)),b=int(floorf(y));
 C u=mix(p[pos(a,b)],p[pos(a+1,b)],x-a);
 C v=mix(p[pos(a,b+1)],p[pos(a+1,b+1)],x-a);
 return mix(u,v,y-b);
}
void blur(Pixels& src,bool horiz,int radius){
 Pixels dst(W*H);
 for(int j=0;j<(horiz?H:W);j++){
  int sum[3]={};int len=2*radius+1;
  auto add=[&](int k,int sign){C c=src[horiz?pos(k,j):pos(j,k)];for(int t=0;t<3;t++)sum[t]+=sign*byteAt(c,t*8);};
  for(int k=-radius;k<=radius;k++)add(k,1);
  for(int i=0;i<(horiz?W:H);i++){
   dst[horiz?pos(i,j):pos(j,i)]=IM_COL32(sum[0]/len,sum[1]/len,sum[2]/len,255);
   add(i-radius,-1);add(i+radius+1,1);
  }
 }
 src.swap(dst);
}
// Synthetic scene. Precompute both a soft background and a bent lens once.
bool makeSurfaces(){
 Pixels bg(W*H);
 unsigned seed=741;
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){
  float u=x/float(W),v=y/float(H);
  float q=.48f+.27f*sinf(u*6.6f+v*1.3f)+.19f*cosf(v*4+u*3);
  C c=mix(0xff171310,0xff675245,q);
  for(int i=0;i<6;i++){
   float z=v-.16f*i-.12f-.24f*sinf(4*u+i*.96f)-.15f*cosf(5.1f*u+1.6f);
   if(z<-.0015f)continue;
   C previous=c;
   float t=expf(-z*(4+i*.9f));
   float silk=.83f+.1f*sinf(z*60+u*4)+.04f*cosf(z*550+u*12)+.025f*sinf(z*980);
   c=mix(0xff17120f,(i%3==0)?0xff94d6ff:(i%3==1?0xff4169af:0xffaba69b),t*silk);
   if(z<.002f)c=mix(c,white,.23f);
   c=mix(previous,c,(z+.0015f)*333);
  }
  seed=seed*1664525u+1013904223u;
  c=mix(c,(seed>>16)&1?white:0xff000000,((seed>>22)&255)/9200.f);
  bg[pos(x,y)]=c;
 }
 if(!scene.upload(bg))return false;
 Pixels soft=bg;for(int pass=0;pass<3;pass++){blur(soft,true,9);blur(soft,false,9);}
 for(int m=0;m<3;m++){
  Pixels out(W*H);
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
   float px=x+.5f-472,py=y+.5f-312;
   float ax=std::max(fabsf(px)-422,0.f),ay=std::max(fabsf(py)-218,0.f);
   float norm=sqrtf(ax*ax+ay*ay),d=18-norm;
   // Reuse the otherwise empty right-hand part of the glass atlas for the HUD.
   if(d<=0){
      if(m==1 && x>=925)out[y*W+x]=mix(soft[y*W+x],IM_COL32(13,13,16,255),.735f);
      continue;
   }
   float nx=copysignf(ax,px)/std::max(norm,.001f),ny=copysignf(ay,py)/std::max(norm,.001f);
   float t=d/18,shift=56*t*(1-t)*(1-t);
   float sx=x-nx*shift,sy=y-ny*shift;
   C c=IM_COL32(21,22,23,255);
   if(m==1){
    c=mix(sample(soft,sx,sy),sample(bg,sx,sy),.035f+.38f*(1-t));
    c=mix(c,IM_COL32(12,13,16,255),.58f+.16f*t);
    c=mix(c,white,(.05f+.14f*std::max(0.f,-nx*.38f-ny*.75f))*expf(-d*.34f));
   }
   if(m==2)c=mix(IM_COL32(19,19,21,255),IM_COL32(55,49,43,255),.72f-y*.001f+x*.00016f);
   out[pos(x,y)]=alpha(c,int(std::min(1.f,d)*255));
  }
  if(!surface[m].upload(out))return false;
 }
 return true;
}


#include "interface.inl"
#include "compact.inl"
#include "checks.inl"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(ImGui_ImplWin32_WndProcHandler(h,m,w,l))return 1;
 if(m==WM_NCHITTEST){
  POINT p{(short)LOWORD(l),(short)HIWORD(l)};ScreenToClient(h,&p);
  float x=p.x/scale,y=p.y/scale;
  if(y<56||(x>X+10&&x<X+450&&y<Y+61))return HTCAPTION;
 }
 if(m==WM_KILLFOCUS){captureIndex=-1;collision=false;stats.reset();}
 if(m==WM_CLOSE){if(IsIconic(h)||compact)PostQuitMessage(0);else requestExit();return 0;}
 if(m==WM_SYSCOMMAND&&(w&0xfff0)==SC_MAXIMIZE)return 0;
 return DefWindowProcW(h,m,w,l);
}
void readGL(int w,int h){
 std::vector<C> pixels(w*h);
 glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
 FILE* f=fopen("build/frame.bmp","wb");if(!f)return;
 for(auto& c:pixels)c=(c&0xff00ff00)|((c&255)<<16)|((c>>16)&255);
 BITMAPFILEHEADER bh{};BITMAPINFOHEADER bi{};bh.bfType=0x4d42;bh.bfOffBits=sizeof(bh)+sizeof(bi);bh.bfSize=bh.bfOffBits+4*w*h;
 bi.biSize=sizeof(bi);bi.biWidth=w;bi.biHeight=h;bi.biPlanes=1;bi.biBitCount=32;
 fwrite(&bh,sizeof(bh),1,f);fwrite(&bi,sizeof(bi),1,f);fwrite(pixels.data(),4,w*h,f);fclose(f);
}
void capture(){
 ID3D11Texture2D *buffer=nullptr,*cpu=nullptr;
 chain->GetBuffer(0,IID_PPV_ARGS(&buffer));D3D11_TEXTURE2D_DESC d{};buffer->GetDesc(&d);
 d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 if(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&cpu))){
 ctx->CopyResource(cpu,buffer);D3D11_MAPPED_SUBRESOURCE map{};
 if(SUCCEEDED(ctx->Map(cpu,0,D3D11_MAP_READ,0,&map))){
 FILE* f=fopen("build/frame.bmp","wb");if(f){
 BITMAPFILEHEADER bh{};BITMAPINFOHEADER bi{};bh.bfType=0x4d42;bh.bfOffBits=sizeof(bh)+sizeof(bi);bh.bfSize=bh.bfOffBits+4*d.Width*d.Height;
 bi.biSize=sizeof(bi);bi.biWidth=d.Width;bi.biHeight=-int(d.Height);bi.biPlanes=1;bi.biBitCount=32;
 fwrite(&bh,sizeof(bh),1,f);fwrite(&bi,sizeof(bi),1,f);
 for(UINT i=0;i<d.Height;i++)fwrite((char*)map.pData+map.RowPitch*i,4,d.Width,f);
 fclose(f);}
 ctx->Unmap(cpu,0);}
 cpu->Release();}
 buffer->Release();
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR args,int){
 bool test=strstr(args,"--check");
 api=strstr(args,"--gl2")?2:strstr(args,"--gl3")?3:0;
 checkMode=test;
 demoDefaults();
 if(strstr(args,"--clean")){prefs={};prefs.accent=gold;}
 if(strstr(args,"--hud"))tab=1;
 if(strstr(args,"--bindings"))tab=2;
 if(strstr(args,"--matte"))mode=0;
 if(strstr(args,"--satin"))mode=2;
 if(strstr(args,"--perf"))tab=3;
 if(!test){
     BOOL active=TRUE;
     if(SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&active,0))reducedMotion=!active;
 }
 if(strstr(args,"--still")){s.motion=false;s.play=false;}
 if(strstr(args,"--compact"))compact=true;
 const bool bare=strstr(args,"--bare")||compact;
 menu=craft::Reveal(test&&!bare&&!strstr(args,"--half")&&!strstr(args,"--wake"));
 menu.request(!bare);
 if(strstr(args,"--left"))prefs.left=true;
 if(test&&strstr(args,"--preview"))prefs.showFps=false;
 if(test&&strstr(args,"--missing"))showSample=false;
 if(test&&strstr(args,"--empty"))testSpectators=0;
 if(test&&strstr(args,"--long")){
    names[0]="Long viewer name ## with a literal suffix and extra characters";
    names[1]="100% online";
    names[2]="Hedgehog";
 }
 ImGui_ImplWin32_EnableDpiAwareness();
 RECT r{};SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
 scale=std::min({(r.right-r.left-16)/float(W),(r.bottom-r.top-16)/float(H),ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY))});
 if(test)scale=strstr(args,"--small")?.75f:(strstr(args,"--big")?1.5f:1.f);
 int w=lroundf(W*scale),h=lroundf(H*scale);
 WNDCLASSW wc{};wc.style=CS_OWNDC;wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"SILTViewer";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);
 hwnd=CreateWindowW(wc.lpszClassName,L"SILT",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,(r.right+r.left-w)/2,(r.bottom+r.top-h)/2,w,h,nullptr,nullptr,inst,nullptr);
 if(api){
 dc=GetDC(hwnd);
 PIXELFORMATDESCRIPTOR fmt{};fmt.nSize=sizeof(fmt);fmt.nVersion=1;
 fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;fmt.iPixelType=PFD_TYPE_RGBA;fmt.cColorBits=32;fmt.cAlphaBits=8;
 int pf=ChoosePixelFormat(dc,&fmt);
 if(!pf||!SetPixelFormat(dc,pf,&fmt)||!(gl=wglCreateContext(dc))||!wglMakeCurrent(dc,gl))return 4;
 string version=(const char*)glGetString(GL_VERSION);
 if(api==2){
    PROC p=wglGetProcAddress("glBlendFuncSeparate");
    if(p)std::memcpy(&blendSeparate,&p,sizeof(p));
 }
 FILE* log=test?fopen("build/gl-version.txt","w"):nullptr;if(log){fprintf(log,"%s / %s",version.c_str(),glGetString(GL_RENDERER));fclose(log);}
 apiLabel="OpenGL "+version.substr(0,3)+(api==2?" / GL2":" / GL3");
 if((api==3&&atof(version.c_str())<3.0)||(api==2&&atof(version.c_str())<2.0)){
 if(!test)MessageBoxW(hwnd,L"Requested OpenGL version is unavailable.",L"SILT",MB_OK);
 return 5;}
 }else{
 DXGI_SWAP_CHAIN_DESC sd{};sd.BufferCount=2;sd.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.OutputWindow=hwnd;sd.Windowed=TRUE;
 for(auto driver:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP})
 if(SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr,driver,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&sd,&chain,&device,nullptr,&ctx)))break;
 if(!chain){if(!test)MessageBoxW(nullptr,L"Direct3D 11 unavailable",L"SILT",MB_OK);return 1;}
 ID3D11Texture2D* buf=nullptr;chain->GetBuffer(0,IID_PPV_ARGS(&buf));device->CreateRenderTargetView(buf,nullptr,&target);buf->Release();
 if(!target)return 2;
 }
 ui::CreateContext();auto& io=ui::GetIO();io.IniFilename=nullptr;io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
 auto font=[&](const char* file,float px,const ImWchar* glyphs){
  char path[MAX_PATH];GetWindowsDirectoryA(path,MAX_PATH);string fn=string(path)+"\\Fonts\\"+file+".ttf";
  ImFontConfig cfg;cfg.OversampleH=2;cfg.OversampleV=2;
  return io.Fonts->AddFontFromFileTTF(fn.c_str(),px,&cfg,glyphs);
 };
 static const ImWchar textRanges[]={0x20,0xff,0x2010,0x2026,0};
 regular=font("segoeui",17,textRanges);bold=font("seguisb",17,textRanges);small=font("segoeui",15,textRanges);logo=font("seguibl",26,textRanges);
 static const ImWchar glyphs[]={0xE70D,0xE70D,0xE713,0xE713,0xE765,0xE765,0xE768,0xE769,0xE8A7,0xE8A7,0xE8BB,0xE8BB,0xE921,0xE921,0xE9D9,0xE9D9,0};
 icons=font("segmdl2",16,glyphs);
 if(!regular||!bold||!small||!icons||!logo)return 3;
 auto& st=ui::GetStyle();st.WindowPadding={12,10};st.FramePadding={4,2};st.PopupRounding=4;st.GrabMinSize=10;st.DisabledAlpha=1.f;
 for(int k:{ImGuiCol_Button,ImGuiCol_ButtonHovered,ImGuiCol_ButtonActive,ImGuiCol_FrameBg,ImGuiCol_FrameBgActive,ImGuiCol_FrameBgHovered,ImGuiCol_SliderGrab,ImGuiCol_SliderGrabActive})st.Colors[k]={0,0,0,0};
 st.Colors[ImGuiCol_NavCursor]=ui::ColorConvertU32ToFloat4(gold);
 ImGui_ImplWin32_Init(hwnd);
 if(api==2)ImGui_ImplOpenGL2_Init();
 else if(api==3){if(!ImGui_ImplOpenGL3_Init("#version 130"))return 6;}
 else ImGui_ImplDX11_Init(device,ctx);
 if(!makeSurfaces())return 7;
 const bool bench=test&&strstr(args,"--bench");
 const int status=bench?benchmark():0;
 if(!test&&!compact)ShowWindow(hwnd,SW_SHOW);
 bool done=bench;int count=0;
 while(!done){
 MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)done=true;TranslateMessage(&msg);DispatchMessageW(&msg);}
 if(done)break;
 if(compact&&restorePending)restoreMain(test);
 if(compact&&miniWindow){
     if(!test){WaitMessage();continue;}
     return 30;
 }
 if(IsIconic(hwnd)){WaitMessage();continue;}
 if(api==2)ImGui_ImplOpenGL2_NewFrame();
 else if(api==3)ImGui_ImplOpenGL3_NewFrame();
 else ImGui_ImplDX11_NewFrame();
 ImGui_ImplWin32_NewFrame();
 io.DisplaySize={W,H};
 for(auto& e:ui::GetCurrentContext()->InputEventsQueue)if(e.Type==ImGuiInputEventType_MousePos&&e.MousePos.PosX>-1e8f){e.MousePos.PosX/=scale;e.MousePos.PosY/=scale;}
 if(test){
    io.DeltaTime=(count==0&&strstr(args,"--wake"))?2.5f:1.f/60;
    if(strstr(args,"--flow"))feedTest(io,count);
 }
 if(!test&&GetForegroundWindow()==hwnd)stats.push(io.DeltaTime);
 ui::NewFrame();render();ui::Render();
 auto* data=ui::GetDrawData();data->DisplaySize={float(w),float(h)};
 if(scale!=1){
     for(auto* list:data->CmdLists)for(auto& v:list->VtxBuffer){v.pos.x*=scale;v.pos.y*=scale;}
     data->ScaleClipRects({scale,scale});
 }
 if(api){
     glViewport(0,0,w,h);glClearColor(0,0,0,compact?0.f:1.f);glClear(GL_COLOR_BUFFER_BIT);
     if(api==2)ImGui_ImplOpenGL2_RenderDrawData(data);else ImGui_ImplOpenGL3_RenderDrawData(data);
 }else{
     ctx->OMSetRenderTargets(1,&target,nullptr);
     float bg[4]={0,0,0,compact?0.f:1.f};ctx->ClearRenderTargetView(target,bg);
     ImGui_ImplDX11_RenderDrawData(data);
 }
 if(compact){
    const bool success=presentCompact(h,test);
    if(!success){
        if(test)return 31;
        restoreMain(false);
        MessageBoxW(hwnd,L"Mini HUD is unavailable. Try Direct3D 11.",L"SILT",MB_OK);
        continue;
    }
    if(!test)continue;
    if(api)readGL(w,h);else capture();
    SendMessageW(miniWindow,WM_KEYDOWN,VK_ESCAPE,0);
    if(!restorePending)return 32;
    restoreMain(true);compactTested=true;
    if(!menu.requested()||miniWindow||compact)return 33;
    if(!strstr(args,"--flow"))break;
 }
 if(closing&&!menu.needsFrame())break;
 if(pendingCompact&&!menu.needsFrame()){compact=true;continue;}
 if(test){
    if(count==0&&strstr(args,"--wake")&&(!menu.visible()||menu.interactive()||menu.opacity()>.04f))return 34;
    if(strstr(args,"--flow")){
        if(!validate(count))return 40+count;
    }
    count++;
    if(count==(strstr(args,"--flow")?100:(strstr(args,"--half")?6:3))){
        if(api){readGL(w,h);if(glGetError()!=GL_NO_ERROR)return 25;}
        else capture();
        break;
    }
 }
 if(api){SwapBuffers(dc);if(!test)Sleep(10);}
 else if(chain->Present(1,0)==DXGI_STATUS_OCCLUDED)Sleep(80);
 if(!test&&GetForegroundWindow()!=hwnd)Sleep(48);
 }
 if(miniWindow)DestroyWindow(miniWindow);
 scene.release();for(auto& tex:surface)tex.release();
 if(api==2)ImGui_ImplOpenGL2_Shutdown();
 else if(api==3)ImGui_ImplOpenGL3_Shutdown();
 else ImGui_ImplDX11_Shutdown();
 ImGui_ImplWin32_Shutdown();ui::DestroyContext();
 if(api){wglMakeCurrent(nullptr,nullptr);wglDeleteContext(gl);ReleaseDC(hwnd,dc);}
 else{target->Release();chain->Release();ctx->Release();device->Release();}
 DestroyWindow(hwnd);return status;
}
