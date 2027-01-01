#pragma once
#include "backend.hpp"

namespace tc {
// A forced API remains isolated for driver diagnostics. Otherwise keep a
// reduced hardware path and, on Windows, a CPU path if the GPU disappeared.
inline std::vector<Graphics> recoveryPath(Graphics current,bool fallback) {
    std::vector<Graphics> path{current};
    if(current.api==Api::Warp) return path;
    if(!current.lite || current.rt) {
        current.lite=true;
        current.rt=false;
#ifdef __APPLE__
        current.fullRT=false;
#endif
        path.push_back(current);
    }
    if(!fallback) return path;
#ifdef __APPLE__
    current.api=current.api==Api::Metal?Api::OpenGL:Api::Metal;
    path.push_back(current);
#else
    // The old hardware index and LUID may no longer be valid.
    Graphics safe;
    safe.lite=true;
    safe.rt=false;
    if(current.api!=Api::DX11) {
        safe.api=Api::DX11;
        path.push_back(safe);
    }
    safe.api=Api::Warp;
    path.push_back(safe);
#endif
    return path;
}

class LiveRecovery {
    Graphics current;
    int injectAfter;
    bool fallback,started=false,confirming=false;
    std::vector<Graphics> attempts;
    size_t next=0;
    int stable=0;
public:
    LiveRecovery(Graphics cfg,int simulateLoss,bool allowFallback):
        current(cfg),injectAfter(simulateLoss?simulateLoss:-1),fallback(allowFallback) {}
    void verifySmokeRun() const {
        if(injectAfter>=0 || confirming)
            throw std::runtime_error("Graphics recovery did not reach a new presented frame.");
    }

    // The caller has already simulated and composed this frame. Only repeat
    // graphics work, even when the loss interrupted a map change or F12.
    DrawResult draw(auto& c,auto& renderer,NativeWindow window,const std::filesystem::path& assets,
                    auto compose,auto present) {
        for(;;) {
            try {
                if(injectAfter==0) {
                    injectAfter=-1;
                    throw DeviceLost("Simulated device loss");
                }
                const auto result=present();
                if(result==DrawResult::Presented) {
                    started=true;
                    if(injectAfter>0) --injectAfter;
                    if(confirming) {
                        gpuLog("Graphics recovered: "+renderer.gpuName());
                        confirming=false;
                    }
                    // A driver that repeatedly fails after just one good
                    // frame must still exhaust the same finite retry budget.
                    if(next && ++stable>=120) next=0;
                }
                return result;
            } catch(const DeviceLost& e) {
                if(!started) throw; // Leave startup fallback to the launcher.
                gpuLog(std::string("Graphics device lost: ")+e.what());
            } catch(const std::runtime_error& e) {
                // Some backends allocate the new swapchain on first draw.
                if(!confirming) throw;
                gpuLog(std::string("Replacement renderer failed: ")+e.what());
            }
            c.qualityInterrupted();
            stable=0;
            if(!next) attempts=recoveryPath(current,fallback);
            for(;;) {
                if(next==attempts.size()) throw std::runtime_error("Graphics recovery attempts exhausted.");
                current=attempts[next++];
                try {
                    gpuLog("Recreating graphics, attempt "+std::to_string(next)+
                           (current.lite?" (Lite, raster)":""));
                    renderer.recreate(window,assets,c.hud.makeAtlas(),current);
                    c.software=current.api==Api::Warp;
                    c.reloadScene();
                    break;
                } catch(const std::runtime_error& e) {
                    gpuLog(std::string("Graphics recreation failed: ")+e.what());
                }
            }
            confirming=true;
            compose();
        }
    }
};
} // namespace tc
