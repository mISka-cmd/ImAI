// A separate, small Windows layer. Only the application's own ImGui output is copied.
// The controls are unchanged while compact, so reuse the bitmap until returning.
HWND miniWindow=nullptr;
int miniWidth=0,miniHeight=0;
LRESULT CALLBACK miniProc(HWND win,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCHITTEST){
        POINT p{(short)LOWORD(lp),(short)HIWORD(lp)};
        ScreenToClient(win,&p);
        return p.y<returnTop*scale?HTCAPTION:HTCLIENT;
    }
    if(msg==WM_LBUTTONUP||(msg==WM_KEYDOWN&&(wp==VK_ESCAPE||wp==VK_INSERT||wp==VK_RETURN))){
        restorePending=true;return 0;
    }
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    return DefWindowProcW(win,msg,wp,lp);
}
bool readCompactPixels(int fullH,std::vector<C>& pixels){
    miniWidth=int(std::ceil((4.f+16.8f*ui::GetFontSize())*scale));
    miniHeight=int(std::ceil((returnTop+38)*scale));
    if(miniHeight>fullH||miniWidth>int(W*scale))return false;
    pixels.resize(size_t(miniWidth)*miniHeight);
    if(api){
        std::vector<C> src(pixels.size());
        glReadPixels(0,fullH-miniHeight,miniWidth,miniHeight,GL_RGBA,GL_UNSIGNED_BYTE,src.data());
        if(glGetError()!=GL_NO_ERROR)return false;
        for(int i=0;i<miniHeight;i++)for(int j=0;j<miniWidth;j++){
            C b=src[(miniHeight-1-i)*miniWidth+j];
            pixels[i*miniWidth+j]=(b&0xff00ff00)|((b&255)<<16)|((b>>16)&255);
        }
    }else{
        ID3D11Texture2D *buffer=nullptr,*cpu=nullptr;
        if(FAILED(chain->GetBuffer(0,IID_PPV_ARGS(&buffer))))return false;
        D3D11_TEXTURE2D_DESC d{};buffer->GetDesc(&d);
        d.Width=miniWidth;d.Height=miniHeight;
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if(FAILED(device->CreateTexture2D(&d,nullptr,&cpu))){buffer->Release();return false;}
        D3D11_BOX region{0,0,0,UINT(miniWidth),UINT(miniHeight),1};
        ctx->CopySubresourceRegion(cpu,0,0,0,0,buffer,0,&region);buffer->Release();
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if(FAILED(ctx->Map(cpu,0,D3D11_MAP_READ,0,&mapped))){cpu->Release();return false;}
        for(int y=0;y<miniHeight;y++)
            std::memcpy(&pixels[y*miniWidth],(char*)mapped.pData+mapped.RowPitch*y,4*miniWidth);
        ctx->Unmap(cpu,0);cpu->Release();
    }
    // A compact frame must have real transparent corners and opaque foreground.
    bool high=false,clear=false,soft=false;
    for(C pixel:pixels){
        int a=pixel>>24;
        high|=a>225;clear|=a==0;soft|=a>0&&a<225;
        if((pixel&255)>C(a+2)||((pixel>>8)&255)>C(a+2)||((pixel>>16)&255)>C(a+2))return false;
    }
    return high&&clear&&soft;
}
bool presentCompact(int fullH,bool test){
    std::vector<C> pixels;
    if(!readCompactPixels(fullH,pixels))return false;
    HINSTANCE inst=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=miniProc;
    wc.lpszClassName=L"SiltCompact";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    MONITORINFO info{};info.cbSize=sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&info);
    const auto& r=info.rcWork;
    POINT dest{prefs.left?r.left+18:r.right-18-miniWidth,r.top+18};
    miniWindow=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_APPWINDOW,
        wc.lpszClassName,L"SILT | HUD",WS_POPUP|WS_SYSMENU,
        dest.x,dest.y,miniWidth,miniHeight,nullptr,nullptr,inst,nullptr);
    if(!miniWindow)return false;
    HDC mem=CreateCompatibleDC(nullptr);
    BITMAPINFO dib{};auto& b=dib.bmiHeader;b.biSize=sizeof(b);
    b.biWidth=miniWidth;b.biHeight=-miniHeight;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
    void* bits=nullptr;
    auto bmp=CreateDIBSection(mem,&dib,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!mem||!bmp||!bits){
        if(bmp)DeleteObject(bmp);
        if(mem)DeleteDC(mem);
        return false;
    }
    auto original=SelectObject(mem,bmp);
    std::memcpy(bits,pixels.data(),4*pixels.size());
    SIZE bounds{miniWidth,miniHeight};
    POINT source{0,0};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    BOOL ok=UpdateLayeredWindow(miniWindow,nullptr,&dest,&bounds,mem,&source,0,&blend,ULW_ALPHA);
    SelectObject(mem,original);DeleteObject(bmp);DeleteDC(mem);
    if(ok&&!test){
        ShowWindow(miniWindow,SW_SHOWNORMAL);
        ShowWindow(hwnd,SW_HIDE);
    }
    return ok;
}
void restoreMain(bool test){
    if(miniWindow){DestroyWindow(miniWindow);miniWindow=nullptr;}
    compact=pendingCompact=restorePending=false;
    menu.request(true);stats.reset();
    if(!test){
        ShowWindow(hwnd,SW_SHOW);
        SetForegroundWindow(hwnd);
    }
}
