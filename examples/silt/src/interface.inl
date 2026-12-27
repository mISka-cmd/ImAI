struct Settings{
 int amp=68,waves=36,rate=24,spread=58,width=62,light=75;
 bool grid=true,glow=true,motion=true,play=true;
} s;
float clockSec=0;

craft::FrameBudget stats{60.f};

craft::Options prefs;
bool showScene=true,showSample=true;
int tab=0,quality=0,captureIndex=-1;
int captureAt=0;
bool collision=false;
int conflictAction=0;

ImGuiKey keyset[]={ImGuiKey_F1,ImGuiKey_F2,ImGuiKey_F3,ImGuiKey_F4};
const char* actions[]={"Watermark","Shortcuts","Viewers","Particles"};
bool* states[]={&prefs.watermark,&prefs.keys,&prefs.spectators,&showScene};
const char* names[]={"Rowan","Kai","Mint"};
craft::Area lastHud{};
int testSpectators=3;
bool lowCost(){return quality==2||(quality==0&&stats.low);}
void demoDefaults(){
    prefs={};prefs.accent=gold;
    prefs.watermark=prefs.keys=prefs.spectators=prefs.showFps=true;
}
void shortcuts(){
    auto& io=ui::GetIO();
    if(!checkMode&&GetForegroundWindow()!=hwnd){captureIndex=-1;collision=false;return;}
    if(io.WantTextInput||ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId))return;
    if(captureIndex>=0){
        if(ui::IsKeyPressed(ImGuiKey_Escape,false)){captureIndex=-1;collision=false;return;}
        if(ui::GetFrameCount()<=captureAt)return;
        if(ui::IsKeyPressed(ImGuiKey_Delete,false)){
            keyset[captureIndex]=ImGuiKey_None;captureIndex=-1;collision=false;return;
        }
        if(io.KeyMods!=0)return;
        for(int code=ImGuiKey_0;code<=ImGuiKey_F12;++code){
            ImGuiKey k=ImGuiKey(code);
            if(!ui::IsKeyPressed(k,false))continue;
            collision=false;
            for(int i=0;i<4;i++)if(i!=captureIndex&&keyset[i]==k){collision=true;conflictAction=i;}
            if (k==ImGuiKey_P||k==ImGuiKey_1||k==ImGuiKey_2||k==ImGuiKey_3){
                collision=true;conflictAction=-1;
            }
            if(!collision){keyset[captureIndex]=k;captureIndex=-1;}
            return;
        }
        return;
    }
    if(io.KeyMods!=0)return;
    if (closing||compact||pendingCompact) return;
    if (ui::IsKeyPressed(ImGuiKey_Insert,false)){
        menu.toggle();
        captureIndex=-1;
    }
    if (ui::IsKeyPressed(ImGuiKey_Escape,false) && menu.requested()) menu.request(false);
    if(ui::IsKeyPressed(ImGuiKey_P,false))s.play=!s.play;
    if(ui::IsKeyPressed(ImGuiKey_1,false))mode=0;
    if(ui::IsKeyPressed(ImGuiKey_2,false))mode=1;
    if(ui::IsKeyPressed(ImGuiKey_3,false))mode=2;
    for(int i=0;i<4;i++)
        if(keyset[i]!=ImGuiKey_None&&ui::IsKeyPressed(keyset[i],false))*states[i]=!*states[i];
}
const char* chord(int i){return keyset[i]==ImGuiKey_None?"-":ui::GetKeyName(keyset[i]);}

bool motion(){return s.motion&&!reducedMotion;}
void setTab(int next){
    if(tab==next)return;
    tab=next;
    collision=false;
    captureIndex=-1;
}
void requestExit(){
    captureIndex=-1;pendingCompact=false;closing=true;menu.request(false);
}
static float clockParticle=0;
void particles(){
    if(!showScene)return;
    if(motion())clockParticle+=std::min(ui::GetIO().DeltaTime,.05f);
    for(int j=0;j<(lowCost()?10:49);j++){
        float v=fmodf(.3135f*j+clockParticle*.023f,1.f);
        V a(float((j*471)%W)+12*sinf(clockParticle*.55f+j),H*(1-v));
        float k=sinf(v*3.141593f);
        if(!lowCost())dl->AddCircleFilled(a,4,alpha(gold,int(k*24)),12);
        dl->AddCircleFilled(a,1.3f,alpha(white,int(k*208)),8);
    }
}
float ease(const char* key,float target,float tau=.045f){
    auto* mem=ui::GetStateStorage();
    auto id=ui::GetID(key);
    float v=mem->GetFloat(id,target);
    v=motion()&&!lowCost()?v+(target-v)*(1-expf(-ui::GetIO().DeltaTime/tau)):target;
    if(fabsf(target-v)<.002f)v=target;
    mem->SetFloat(id,v);return v;
}

void toggle(const char* label,float x,float y,float w,bool& b){
 ui::PushID(label);
 if(hit("##toggle",x,y-15,w,30))b=!b;
 float hover=ease("hover",ui::IsItemHovered()?1:0),v=ease("position",b?1:0);
 txt(x,y,label,mix(white,gold,hover));
 box(x+w-30,y-8,30,16,mix(0xff505052,gold,v),8);
 dl->AddCircleFilled({x+w-22+14*v,y},5.7f,mix(white,0xff191712,v),24);
 ui::PopID();
}
void slider(const char* label,float x,float y,int& v){
 ui::PushID(label);
 ui::SetCursorScreenPos({x+132,y-10});ui::SetNextItemWidth(116);
 ui::SliderInt("##slider",&v,0,100,"",ImGuiSliderFlags_NoInput|ImGuiSliderFlags_AlwaysClamp);
 float h=ease("hover",(ui::IsItemHovered()||ui::IsItemActive())?1:0);
 txt(x,y,label,mix(white,gold,h));
 float p=x+139+102*v/100.f;
 box(x+139,y-1.5f,102,3,alpha(white,50));
 if(v)box(x+139,y-1.5f,p-x-139,3,gold);
 if(s.glow&&!lowCost()&&h>.01f)dl->AddCircleFilled({p,y},10,alpha(gold,int(44*h)));
 dl->AddCircleFilled({p,y},4.4f+h,white,20);
 box(x+255,y-10,40,20,alpha(white,15),4);
 txt(x+275,y,std::to_string(v),white,small,.5f);
 ui::PopID();
}
void plot(float x,float y){
 float w=638,h=146;
 box(x,y,w,h,IM_COL32(6,7,9,142),9);
 dl->PushClipRect({x+1,y+1},{x+w-1,y+h-1},true);
 if(s.grid){
  for(int j=1;j<16;j++)dl->AddLine({x+w*j/16,y},{x+w*j/16,y+h},alpha(white,13));
  for(int j=1;j<6;j++)rule(x,y+h*j/6,w,alpha(white,13));
 }
 if(s.play)clockSec+=std::min(ui::GetIO().DeltaTime,.04f)*(.18f+s.rate*.045f);
 // All curves share their spatial basis. Cache it and apply phase offsets per line.
 const int steps=lowCost()?112:std::min(320,148+s.waves*3/2), lines=lowCost()?14:24;
 struct Basis {float px,env,sinA,cosA,sinB,cosB;};
 static Basis spatial[321];
 static int cachedSteps=0,cachedWaves=-1;
 if(cachedSteps!=steps || cachedWaves!=s.waves){
  for(int i=0;i<=steps;i++){
   const float u=float(i)/steps, a=u*(8+s.waves*.32f),b=u*9;
   spatial[i]={u*w,sinf(u*3.141593f),sinf(a),cosf(a),sinf(b),cosf(b)};
  }
  cachedSteps=steps;cachedWaves=s.waves;
 }
 for(int j=0;j<=lines;j++){
  const float t=float(j)/lines;
  const float a=t*(1+s.spread*.07f)-clockSec,b=clockSec*.61f+t*3;
  const float coA=cosf(a)*.68f, siA=sinf(a)*.68f, coB=cosf(b)*.33f, siB=sinf(b)*.33f;
  V pts[321];
  for(int i=0;i<=steps;i++){
   const auto& q=spatial[i];
   float signal=q.sinA*coA+q.cosA*siA+q.cosB*coB-q.sinB*siB;
   float off=q.env*(signal*s.amp*.63f+(t-.5f)*s.width*.64f);
   pts[i]={x+q.px,y+h*.5f+off};
  }
  C col=mix(0xff718ec1,0xffd5efff,t);
  if(s.glow&&(!lowCost()||j==lines))dl->AddPolyline(pts,steps+1,alpha(col,int(s.light*.13f)),0,5);
  dl->AddPolyline(pts,steps+1,alpha(col,int(26+s.light*(t*1.6f+.5f))),0,j==lines?1.7f:1);
 }
 dl->PopClipRect();
 dl->AddRect({x,y},{x+w,y+h},line,9);
}

bool choice(float x,float y,float width,const char* label,bool on){
    ui::PushID(label);
    const bool clicked=hit("##choice",x,y-16,width,32);
    float v=ease("checked",on?1.f:0.f),hot=ease("hot",ui::IsItemHovered()?1.f:0.f);
    box(x,y-16,width,32,alpha(mix(white,gold,v),int(12+24*v+13*hot)),7);
    txt(x+width/2,y,label,mix(white,gold,v),on?bold:regular,.5f);
    ui::PopID();return clicked;
}
void wavePage(float l,float y){
    plot(l,y+78);
    txt(l,y+258,"Shape",gold,bold);rule(l,y+278,295);
    txt(l+343,y+258,"Display",gold,bold);rule(l+343,y+278,295);
    slider("Amplitude",l,y+304,s.amp);
    slider("Frequency",l,y+341,s.waves);
    slider("Phase offset",l,y+378,s.spread);
    slider("Speed",l,y+415,s.rate);
    slider("Spread",l+343,y+304,s.width);
    slider("Brightness",l+343,y+341,s.light);
    toggle("Grid",l+343,y+378,295,s.grid);
    toggle("Glow",l+343,y+415,295,s.glow);
}
void section(float x,float y,const char* name,float w=295){
    txt(x,y,name,gold,bold);
    rule(x,y+20,w);
}
void hudPage(float l,float y){
    const float r=l+343;
    section(l,y+97,"Widgets");section(r,y+97,"Content");
    toggle("Watermark",l,y+151,295,prefs.watermark);
    toggle("Shortcut list",l,y+199,295,prefs.keys);
    toggle("Viewers",l,y+247,295,prefs.spectators);
    toggle("Frame rate",r,y+151,295,prefs.showFps);
    toggle("Active only",r,y+199,295,prefs.onlyActive);
    toggle("Sample viewers",r,y+247,295,showSample);
    section(l,y+303,"Position");
    section(r,y+303,"Compact mode");
    if(choice(l,y+365,142,"Left",prefs.left))prefs.left=true;
    if(choice(l+153,y+365,142,"Right",!prefs.left))prefs.left=false;
    if(choice(r,y+365,295,"Switch to mini HUD",true))pendingCompact=true;
    txt(r,y+411,"A transparent snapshot of SILT widgets.",muted,small);
    txt(l,y+411,"Press Insert to hide the menu.",muted,small);
}
void bindingPage(float l,float y){
    section(l,y+96,"Action",638);
    txt(l+638,y+96,"Key",muted,small,1);
    for(int i=0;i<4;i++){
        float cy=y+148+i*54;
        ui::PushID(i);
        dl->AddCircleFilled({l+4,cy},3.5f,*states[i]?gold:alpha(white,68));
        txt(l+18,cy,actions[i],white,bold);
        bool waiting=captureIndex==i;
        bool pressed=hit("##bind",l+523,cy-16,115,32);
        box(l+523,cy-16,115,32,waiting?alpha(gold,38):alpha(white,ui::IsItemHovered()?29:14),7);
        txt(l+580,cy,waiting?"Press a key…":chord(i),waiting?gold:white,regular,.5f);
        ui::PopID();
        rule(l,cy+27,638);
        if(pressed){captureIndex=waiting?-1:i;captureAt=ui::GetFrameCount();collision=false;}
    }
    if(collision)txt(l,y+367,conflictAction<0?"SILT reserves this key. Choose another.":string("Already assigned to ")+actions[conflictAction],gold,bold);
    else txt(l,y+367,"Select a field, then press a letter, a digit or F1–F12.",white);
    txt(l,y+397,"Esc cancels. Delete clears the shortcut. SILT reserves 1–3 and P.",muted,small);
    txt(l,y+420,"Shortcuts work in the active SILT window until you quit.",muted,small);
}
void qualityPage(float l,float y){
    section(l,y+97,"Detail",638);
    const char* labels[]={"Auto","Full","Economy"};
    for(int i=0;i<3;i++)if(choice(l+i*216,y+157,206,labels[i],quality==i))quality=i;
    txt(l,y+205,lowCost()?"Reduced wave and particle detail":"Full wave detail",gold,bold);
    txt(l,y+232,"Auto targets 60 FPS while keeping text and control sizes consistent.",muted);
    section(l,y+283,"Motion");section(l+343,y+283,"Frame timing");
    toggle("Menu animations",l,y+341,295,s.motion);
    toggle("Background particles",l,y+390,295,showScene);
    char t[80]="Measuring…";
    if(stats.fps>0)std::snprintf(t,sizeof t,"%d FPS     ·     p95 %.2f ms",stats.fps,stats.p95);
    txt(l+343,y+341,t,white,bold);txt(l+343,y+390,apiLabel,muted);
    if(reducedMotion)txt(l,y+437,"System animations are off.",muted,small);
}

void backdrop(bool mirror){
    dl->AddImage(scene.id,{0,0},{W,H},mirror?V(1,0):V(0,0),mirror?V(0,1):V(1,1));
    particles();
}
void surfaceLayer(bool mirror){
    static int from=mode, to=mode;
    static float t=1;
    if(mode!=to){
        if(mode==from){std::swap(from,to);t=1-t;}
        else{from=to;to=mode;t=0;}
    }
    t=motion()&&!lowCost()?std::min(1.f,t+ui::GetIO().DeltaTime*5.8f):1.f;
    float amount=t*t*(3-2*t);
    if(!lowCost())for(int i=16;i>0;i--)
        dl->AddRect({X-i,Y+7-i},{X+shellW+i,Y+shellH+7+i},alpha(IM_COL32_BLACK,25-i),18+i,0,1.7f);
    auto surfacePass=[&](int index,float opacity){
        float x0=margin/W, x1=(margin+shellW)/W;
        if(mirror)std::swap(x0,x1);
        dl->AddImage(surface[index].id,{X,Y},{X+shellW,Y+shellH},{x0,top/H},{x1,(top+shellH)/H},
                     alpha(IM_COL32_WHITE,int(opacity*255)));
    };
    if(t<1)surfacePass(from,1);
    surfacePass(to,amount);
    dl->AddRectFilled({X,Y},{X+181,Y+shellH},IM_COL32(0,0,0,43),18,ImDrawFlags_RoundCornersLeft);
    dl->AddLine({X+181,Y+1},{X+181,Y+shellH-1},line);
    dl->AddRect({X,Y},{X+shellW,Y+shellH},alpha(white,mode==1?91:44),18);
    if(mode==1&&!lowCost()){
        float mx=motion()&&ui::IsMousePosValid()?ui::GetIO().MousePos.x:X+265;
        float center=ease("highlight",std::clamp(mx-X,112.f,shellW-112.f),.1f)+X;
        for(int i=-90;i<90;i+=2){
            float k=1-i*i/8100.f;
            rule(center+i,Y,2,alpha(white,int(126*k*k)));
            for(int j=1;j<=4;j++)rule(center+i,Y+j,2,alpha(white,int((6-j)*3*k*k)));
        }
    }
}
void rail(){
    for(int j=0;j<4;j++)dl->AddLine({X+27+5*j,Y+41+j%2*4},{X+33+5*j,Y+25+j%2*4},gold,2.7f);
    txt(X+62,Y+34,"S I L T",white,logo);
    const char* labels[]={"Waves","Overlay","Shortcuts","Quality"};
    const char* shapes[]={"\uE9D9","\uE8A7","\uE765","\uE713"};
    for(int i=0;i<4;i++){
        ui::PushID(i);
        float y=Y+92+i*40;
        if(hit("##page",X+13,y-17,155,34))setTab(i);
        float v=ease("chosen",i==tab?1.f:0.f),h=ease("over",ui::IsItemHovered()?1.f:0.f);
        box(X+13,y-17,155,34,alpha(gold,int(v*35+h*14)),7);
        icon(X+34,y,shapes[i],mix(muted,gold,v));
        txt(X+52,y,labels[i],mix(white,gold,v),i==tab?bold:regular);
        ui::PopID();
    }
    rule(X+22,Y+246,137);
    txt(X+22,Y+275,"MATERIAL",muted,small);
    const char* materials[]={"Matte","Glass","Satin"};
    for(int i=0;i<3;i++){
        float y=Y+307+i*35;
        ui::PushID(20+i);
        if(hit("##surface",X+13,y-16,155,32))mode=i;
        float v=ease("mat",mode==i?1.f:0.f),h=ease("over",ui::IsItemHovered()?1.f:0.f);
        if(h>.005f)box(X+13,y-16,155,32,alpha(gold,int(h*17)),6);
        C ink=mix(muted,gold,v);
        if(i==0)dl->AddCircleFilled({X+34,y},6,ink);
        if(i==1){dl->AddCircle({X+34,y},6,ink,24,1.4f);dl->AddCircleFilled({X+32,y-2},1.6f,ink);}
        if(i==2)for(int k=-1;k<=1;k++)dl->AddLine({X+28,y+4*k+2},{X+40,y+4*k-2},ink,1.5f);
        txt(X+52,y,materials[i],mix(white,gold,v),mode==i?bold:regular);
        txt(X+152,y,std::to_string(i+1),ink,small,1);
        ui::PopID();
    }
    rule(X+22,Y+410,137);
    txt(X+23,Y+441,apiLabel,muted,small);
}
void drawMenu(bool mirror){
    int first=dl->VtxBuffer.Size;
    float t=menu.opacity();
    X=mirror?W-shellW-margin:margin;
    Y=top+std::round((1.f-t)*12.f);
    bool locked=!menu.interactive()||pendingCompact||closing;
    if(locked)ui::BeginDisabled();
    surfaceLayer(mirror);
    rail();
    const float l=X+211;
    const char* titles[]={"Wave field","Overlay","Keyboard shortcuts","Quality"};
    txt(l,Y+35,titles[tab],white,bold);
    if(tab==0){
        if(hit("##reset",X+480,Y+18,108,34))s=Settings{};
        txt(X+534,Y+35,"Reset",ui::IsItemHovered()?gold:muted,regular,.5f);
        if(hit("##pause",X+597,Y+18,103,34))s.play=!s.play;
        box(X+597,Y+18,103,34,alpha(gold,ui::IsItemHovered()?55:26),7);
        icon(X+617,Y+35,s.play?"\uE769":"\uE768",gold);
        txt(X+659,Y+35,s.play?"Pause":"Play",gold,bold,.5f);
        hint("P");
    }
    if(hit("##compact",X+716,Y+18,106,34))pendingCompact=true;
    box(X+716,Y+18,106,34,alpha(white,ui::IsItemHovered()?28:13),7);
    txt(X+769,Y+35,"Mini HUD",white,bold,.5f);
    hint("Show widgets in a transparent window");
    if(hit("##hide",X+829,Y+18,35,34))menu.request(false);
    icon(X+846,Y+35,"\uE70D",ui::IsItemHovered()?gold:muted);
    hint("Hide menu    Ins");
    ui::PushID(tab);
    if(tab==0)wavePage(l,Y);
    else if(tab==1)hudPage(l,Y);
    else if(tab==2)bindingPage(l,Y);
    else qualityPage(l,Y);
    ui::PopID();
    if(locked)ui::EndDisabled();
    if(t<1.f){
        for(int k=first;k<dl->VtxBuffer.Size;k++){
            C& c=dl->VtxBuffer[k].col;
            c=alpha(c,int((c>>IM_COL32_A_SHIFT)*t+.5f));
        }
    }
}

float returnTop=0;
void drawIndicators(bool mini, bool left){
    craft::Binding items[4]{};
    int n=0;
    for(int i=0;i<4;i++)if(keyset[i]!=ImGuiKey_None)
        items[n++]={actions[i],chord(i),*states[i]};
    craft::Snapshot data;
    data.title="S I L T";
    data.fps=stats.fps;
    data.bindings=items;
    data.bindingCount=n;
    data.names=showSample?names:nullptr;
    data.spectatorCount=showSample?testSpectators:-1;
    data.sample=showSample;
    craft::Options local=prefs;
    local.left=mini||left;
    if(mini)local.showFps=false; // the compact snapshot is not the host scene's frame rate
    craft::Style style;
    style.background=mode==0?IM_COL32(19,19,21,255):
                     mode==2?IM_COL32(35,32,31,255):IM_COL32(15,14,16,232);
    style.secondary=muted;
    style.heading=bold;
    if(mode==1&&!mini&&!lowCost()){
        style.background=0;
        style.edge=alpha(white,68);
        style.backdrop=[](ImDrawList& list,V a,V b,float radius){
            const bool flip=a.x<W/2;
            const V uv0(flip?1-a.x/W:a.x/W,a.y/H);
            const V uv1(flip?1-b.x/W:b.x/W,b.y/H);
            list.AddImageRounded(surface[1].id,a,b,uv0,uv1,IM_COL32_WHITE,radius);
        };
    }
    const float h=ui::GetFontSize();
    const float wid=16.8f*h;
    craft::Area space=mini?craft::Area{{2,2},{2+wid,H-50}}:
                           craft::Area{{margin,top},{W-margin,top+shellH}};
    lastHud=craft::drawHud(*dl,space,local,data,style);
    if(mini){
        returnTop=lastHud.max.y+(local.enabled()?10:0);
        box(2,returnTop,wid,36,IM_COL32(18,18,19,249),9);
        txt(16,returnTop+18,"Open SILT",gold,bold);
        txt(wid-13,returnTop+18,"Esc",muted,small,1);
    }
}
using SeparateBlend = void (APIENTRY*)(GLenum,GLenum,GLenum,GLenum);
SeparateBlend blendSeparate=nullptr;
void preserveAlpha(const ImDrawList*, const ImDrawCmd*){
    if(blendSeparate)blendSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
}
void render(){
    shortcuts();
    if(pendingCompact||closing)menu.request(false);
    if(!menu.requested()){captureIndex=-1;collision=false;}
    // The first Win32 delta may include texture creation or time spent in the compact window.
    const bool starting = menu.requested() && !menu.visible();
    const float dt = ui::GetIO().DeltaTime;
    menu.advance(starting ? std::min(dt, 1.f/60.f) : dt, !motion());
    const bool mirror=prefs.left;
    ui::SetNextWindowPos({0,0});ui::SetNextWindowSize({W,H});
    ui::Begin("SILT",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
                          ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground);
    dl=ui::GetWindowDrawList();
    if(compact){
        if(api==2)dl->AddCallback(preserveAlpha,nullptr);
        drawIndicators(true,mirror);
        ui::End();
        return;
    }
    backdrop(mirror);
    if(menu.visible())drawMenu(mirror);
    drawIndicators(false,mirror);
    const float y=H-36;
    if(!closing&&!pendingCompact){
        if(hit("##open",32,y-17,177,34))menu.toggle();
        box(32,y-17,177,34,IM_COL32(12,13,16,225),9);
        txt(46,y,"Ins",gold,bold);
        txt(83,y,menu.requested()?"Hide menu":"Show menu",white);
        if(hit("##min",W-120,y-17,38,34))ShowWindow(hwnd,SW_MINIMIZE);
        box(W-120,y-17,38,34,IM_COL32(12,13,16,225),9);
        icon(W-101,y,"\uE921",ui::IsItemHovered()?gold:white);
        if(hit("##exit",W-70,y-17,38,34))requestExit();
        box(W-70,y-17,38,34,IM_COL32(12,13,16,225),9);
        icon(W-51,y,"\uE8BB",ui::IsItemHovered()?gold:white);
    }
    ui::End();
}
