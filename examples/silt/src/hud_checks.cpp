// Run from the build directory. This uses a real ImGui context without a renderer.
#include "craft_hud.hpp"
#include "frame_budget.hpp"
#include "reveal.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>

struct Geometry {
    int vertices;
    float height;
};

Geometry run(craft::Options opt, const craft::Snapshot& data, float width, float height, float scale) {
    auto& io = ImGui::GetIO();
    io.FontGlobalScale = scale;
    ImGui::NewFrame();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const int first = dl->VtxBuffer.Size;
    craft::Area space{{19, 13}, {19 + width, 13 + height}};
    craft::Area box = craft::drawHud(*dl, space, opt, data);
    assert(box.min.x >= space.min.x - .01f);
    assert(box.max.x <= space.max.x + .01f);
    assert(box.min.y >= space.min.y - .01f);
    assert(box.max.y <= space.max.y + .01f);
    int vertices = dl->VtxBuffer.Size - first;
    if (!opt.enabled()) assert(vertices == 0);
    if (vertices) {
        assert(box.max.y > box.min.y);
        assert(std::fabs((opt.left ? box.min.x-space.min.x : box.max.x-space.max.x)) < .01f);
        for (int i=first; i<dl->VtxBuffer.Size; ++i) {
            ImVec2 p = dl->VtxBuffer[i].pos;
            assert(std::isfinite(p.x) && std::isfinite(p.y));
            // Include one pixel of antialias fringe and font overhang.
            assert(p.x >= box.min.x-2 && p.x <= box.max.x+2);
            assert(p.y >= box.min.y-2 && p.y <= box.max.y+2);
        }
    }
    assert(!ImGui::IsAnyItemActive());
    assert(!ImGui::IsAnyItemFocused());
    ImGui::Render();
    return {vertices,box.max.y-box.min.y};
}

void checkMotion() {
    for (int hz : {30, 60, 144, 240}) {
        craft::Reveal panel;
        const float dt=1.f/hz;
        assert(!panel.needsFrame() && !panel.interactive());
        panel.toggle();
        int frames=0;
        while(panel.moving()){
            const float p=panel.opacity();
            panel.advance(dt);
            assert(panel.opacity()>=p && panel.opacity()<=1.f);
            assert(++frames<hz);
        }
        assert(panel.interactive()&&panel.opacity()==1);
        assert(std::fabs(frames*dt-.21f)<dt+.0001f);
        panel.toggle();
        assert(!panel.interactive()&&panel.needsFrame());
        frames=0;
        while(panel.moving()){
            float p=panel.opacity();
            panel.advance(dt);
            assert(panel.opacity()<=p && panel.opacity()>=0);
            assert(++frames<hz);
        }
        assert(!panel.visible()&&!panel.needsFrame());
        assert(std::fabs(frames*dt-.16f)<dt+.0001f);
        panel.toggle();
        panel.advance(.084f);
        const float mid=panel.opacity();
        assert(mid>.35f && mid<.36f);
        panel.toggle();
        assert(panel.opacity()==mid);
        panel.advance(.025f);
        const float back=panel.opacity();
        assert(back<mid && back>0);
        panel.toggle();
        assert(panel.opacity()==back);
        panel.advance(dt);
        assert(panel.opacity()>back);
        panel.advance(0,true);
        assert(panel.interactive());
        panel.toggle();
        panel.advance(dt,true);
        assert(!panel.visible());
        panel.toggle();
        panel.advance(3.f);
        assert(panel.interactive());
        std::printf("PASS: %d Hz, entry, dismissal, both reversals, reduced motion and resume\n",hz);
    }
}

int main() {
    checkMotion();
    craft::FrameBudget guard(60);
    auto window = [&](float dt) {
        int frames=0;
        while (!guard.push(dt)) { ++frames; assert(frames<360); }
    };
    window(.025f);
    assert(!guard.low && guard.fps==40);
    window(.025f);
    assert(guard.low && std::fabs(guard.p95-25.f)<.01f);
    window(.016f);
    window(.016f);
    window(.016f);
    assert(guard.low);
    window(.016f);
    assert(!guard.low);
    guard.setTarget(120);
    window(.016f);
    window(.016f);
    assert(guard.low);
    guard.push(1.f);
    assert(guard.low && guard.fps==-1);
    guard.reset();
    assert(!guard.low && guard.fps==-1);
    std::puts("PASS: frame budget, hysteresis, target, pause, recovery");
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1600, 1000};
    io.Fonts->AddFontDefault();
    unsigned char* atlas = nullptr;
    int w,h;
    io.Fonts->GetTexDataAsRGBA32(&atlas,&w,&h);
    assert(w && h && atlas);
    const char* names[] = {"same", "same", "100% ## literal", "A long name that needs truncation","abc","xyz","q"};
    craft::Binding binds[] = {{"One","P",false},{"Two","Shift + Space",true},{"Three","Q",false}};
    craft::Snapshot data{"Very long app name that will overflow",1000,binds,3,names,7,false};
    int checks = 0;
    for (int m=0;m<8;++m) for (bool left : {false,true})
    for (float scale : {1.f,1.5f,2.f})
    for (float width : {48.f,102.f,160.f,320.f,800.f})
    for (float height : {21.f,78.f,156.f,360.f,830.f}) {
        craft::Options opt;
        opt.watermark = m & 1;
        opt.keys = m & 2;
        opt.spectators = m & 4;
        opt.showFps = true;
        opt.left = left;
        auto geo = run(opt,data,width,height,scale);
        if(m && width>=320 && height>=360) assert(geo.vertices>0);
        ++checks;
    }
    craft::Options keys; keys.keys=true;
    auto all=run(keys,data,360,600,1.f);
    keys.onlyActive=true;
    auto active=run(keys,data,360,600,1.f);
    assert(all.height>active.height && active.vertices>0);
    craft::Options watchers; watchers.spectators=true;
    data.names=nullptr; data.spectatorCount=-1;
    auto missing=run(watchers,data,360,600,1.f);
    data.spectatorCount=0;
    auto empty=run(watchers,data,360,600,1.f);
    assert(missing.vertices>0 && empty.vertices>0);
    std::printf("PASS: %d layout combinations, active filtering, missing and empty lists\n", checks);
    ImGui::DestroyContext();
}
