void feedTest(ImGuiIO& io,int frame){
    io.ConfigInputTrickleEventQueue=false;
    const bool down=frame%2==0;
    auto key=[&](ImGuiKey k){io.AddKeyEvent(k,down);};
    auto click=[&](float x,float y){io.AddMousePosEvent(x,y);io.AddMouseButtonEvent(0,down);};
    switch(frame/2){
        case 1: click(465,380);break;
        case 2: click(88,383);break;
        case 3: key(ImGuiKey_3);break;
        case 4: click(103,208);break;
        case 5: click(514,227);break;
        case 6: key(ImGuiKey_F1);break;
        case 7: key(ImGuiKey_F3);break;
        case 8: case 10: key(ImGuiKey_Insert);break;
        case 14: click(100,248);break;
        case 15: case 18: click(820,224);break;
        case 16: key(ImGuiKey_F2);break;
        case 17: key(ImGuiKey_Escape);break;
        case 19: case 20: case 21: key(ImGuiKey_K);break;
        case 22: click(100,288);break;
        case 23: click(780,233);break;
        case 24: click(105,208);break;
        case 25: click(300,441);break;
        case 26: key(ImGuiKey_F3);break;
        case 27: case 33: key(ImGuiKey_Insert);break;
        case 42: click(1113,111);break;
        default: break;
    }
}
bool compactTested=false;
bool validate(int f){
    if(f==3)return s.amp>75;
    if(f==5)return mode==0;
    if(f==7)return mode==2;
    if(f==9)return tab==1;
    if(f==11)return !prefs.watermark;
    if(f==13)return prefs.watermark;
    if(f==15)return !prefs.spectators;
    if(f==19)return !menu.requested()&&menu.visible()&&!menu.interactive();
    if(f==21)return menu.requested()&&menu.moving();
    if(f==27)return menu.interactive();
    if(f==29)return tab==2;
    if(f==31)return captureIndex==0;
    if(f==33)return collision&&keyset[0]==ImGuiKey_F1;
    if(f==35)return captureIndex<0&&!collision;
    if(f==39)return keyset[0]==ImGuiKey_K&&prefs.watermark;
    if(f==41)return !prefs.watermark;
    if(f==43)return prefs.watermark;
    if(f==45)return tab==3;
    if(f==47)return lowCost();
    if(f==49)return tab==1;
    if(f==53)return prefs.left&&prefs.spectators&&lastHud.min.x==margin;
    if(f==65)return !menu.needsFrame()&&lastHud.max.y>top;
    if(f==81)return menu.interactive();
    if(f==85)return pendingCompact;
    if(f==99)return compactTested&&menu.requested();
    return true;
}
int benchmark(){
    using Clock=std::chrono::steady_clock;
    auto& io=ui::GetIO();
    io.DisplaySize={float(W),float(H)};
    if(api==2)ImGui_ImplOpenGL2_NewFrame();
    else if(api==3)ImGui_ImplOpenGL3_NewFrame();
    else ImGui_ImplDX11_NewFrame();
    io.DeltaTime=1.f/60;
    // Exercise the guard with controlled input, independently of wall-time measurements.
    craft::FrameBudget guard;
    for(int j=0;j<90;j++)guard.push(.025f);
    if(!guard.low)return 81;
    for(int j=0;j<360;j++)guard.push(.015f);
    if(guard.low)return 82;
    FILE* out=fopen("build/cpu.csv","w");
    if(!out)return 83;
    std::fprintf(out,"mode,p50_us,p95_us,p99_us,vertices,indices,commands\n");
    for(int trial=0;trial<4;trial++){
        demoDefaults();
        if(trial==0)prefs={};
        if(trial==2)quality=2;
        menu=craft::Reveal(trial!=3);
        std::array<double,1200> values{};
        for(int i=-100;i<int(values.size());++i){
            auto begin=Clock::now();
            ui::NewFrame();render();ui::Render();
            auto end=Clock::now();
            if(i>=0)values[i]=std::chrono::duration<double,std::micro>(end-begin).count();
        }
        auto* data=ui::GetDrawData();
        int commands=0;
        for(auto* list:data->CmdLists)commands+=list->CmdBuffer.Size;
        std::sort(values.begin(),values.end());
        const char* labels[]={"menu_without_hud","full","economy","hud_only_economy"};
        std::fprintf(out,"%s,%.3f,%.3f,%.3f,%d,%d,%d\n",labels[trial],
          values[599],values[1139],values[1187],data->TotalVtxCount,data->TotalIdxCount,commands);
    }
    std::fclose(out);
    return 0;
}
