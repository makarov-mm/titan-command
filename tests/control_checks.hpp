#pragma once
#include "client.hpp"
#include "cover_slot.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
// The top left corner of the first slice identifies both the face and its finish.
inline bool hasFinish(const Client& c,Rect bounds,coverArt::Finish finish) {
    using namespace coverArt;
    const float u=left+finish%2*keyW+.5f,v=top+titleH+finish/2*keyH+.5f;
    return std::any_of(c.frame.overlay.begin(),c.frame.overlay.end(),[&](const auto& vertex) {
        return std::abs(vertex.position.x-bounds.x)<.1f && std::abs(vertex.position.y-bounds.y)<.1f &&
               std::abs(vertex.uv.x*Atlas::width-u)<.05f && std::abs(vertex.uv.y*Atlas::height-v)<.05f;
    });
}
}
