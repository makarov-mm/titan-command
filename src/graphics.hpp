#pragma once
#include "backend.hpp"
namespace tc {
void startLog(const std::filesystem::path&,const std::filesystem::path&,bool interactive);
std::string apiName(Api);
void applyPreset(Graphics&,int preset);
bool dxgiDeviceLost(long hr);
bool compatibilityGpu(std::string name,unsigned vendor,size_t localMiB);
std::vector<Api> sequence(Api,bool weak);
std::vector<Graphics> candidates(Graphics request);
void startAttempt(Graphics cfg);
bool hasFrame();
void clearPending();
}
