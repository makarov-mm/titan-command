#include "hud.hpp"
#include "cover.hpp"
#include "water.hpp"
#include "core/random.hpp"

#ifdef __APPLE__
#include <CoreText/CoreText.h>
#include <memory>
#include <type_traits>
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <stdexcept>

namespace tc {
namespace {
constexpr float lineHeight = 40.f;
constexpr int cellWidth = 56, cellHeight = 52, columns = Atlas::width / cellWidth;
constexpr int sheetHeight = 9 * cellHeight;
constexpr Vec2 solid{.5f / Atlas::width, .5f / Atlas::height};
constexpr int chartW=361,chartH=201,chartCols=3,chartTop=608;
constexpr int firstSheet=6, extraTop=1024;
constexpr int previewWidth=chartCols*chartW;
static_assert(columns * 9 >= 2 * Hud::maxGlyphs);
static_assert(sheetHeight + sheetHeight/4 <= chartTop);
static_assert(chartTop+chartH*((firstSheet+chartCols-1)/chartCols)<=extraTop);
static_assert(previewWidth + Atlas::width/2 <= Atlas::width);

// The coastline is stored in world XZ order. Projecting the four texture
// corners rotates the entire radar surface without rebuilding the atlas.
constexpr int radarW=321, radarH=241, radarTop=704;
static_assert(radarTop >= sheetHeight + sheetHeight/2 && radarTop+radarH<=Atlas::height);
// Additional landscapes share two rows of full-resolution chart/radar pairs.
constexpr int pairW=chartW+radarW,pairH=std::max(chartH,radarH);
constexpr int pairsPerRow=Atlas::width/pairW;
static_assert(extraTop+(arenaCount-firstSheet+pairsPerRow-1)/pairsPerRow*pairH<=Atlas::portraitsY);

// A brushed, dark enamel sheet in the free strip beside the radar atlas.
// One texel of padding keeps filtered samples off the neighboring imagery.
constexpr int metalX=3764,metalY=480,metalW=332,metalH=424;
static_assert(coverArt::left>=previewWidth+Atlas::width/2 && coverArt::left>=previewWidth+radarW*firstSheet);
static_assert(coverArt::left+coverArt::width<=metalX && coverArt::top>=sheetHeight);
static_assert(coverArt::top+coverArt::height<=extraTop);
static_assert(metalX+metalW<=Atlas::width && metalY>=sheetHeight && metalY+metalH<=1024);
void makeEnamel(Atlas& atlas) {
    for(int y=0;y<metalH;++y) for(int x=0;x<metalW;++x) {
        const float grain=coverArt::brush(x,y);
        const float wash=std::sin((x+y*.6f)*.019f)*3.f;
        const float stain=std::max(0.f,std::sin(x*.057f+y*.036f)+std::cos(y*.081f-x*.009f)-1.51f);
        const float v=43+wash+grain*.69f;
        atlas.pixels[(metalY+y)*Atlas::width+metalX+x]=coverArt::pigment(v-4+19*stain,v+1+3*stain,v+4-8*stain);
    }
    coverArt::score(atlas,metalX,metalY,metalW,metalH,297);
}

// Sample only the texels used by the preview charts. Match the
// one-metre bilinear field without allocating it for unplayed maps.
float chartDepth(Arena arena,Vec3 p) {
    const auto& coast=coasts[int(arena)];
    const float u=p.x+kLimit,v=p.z+kLimit;
    const float x=std::floor(u),z=std::floor(v);
    auto row=[&](float y) {
        const float left=detail::shoreDistance(coast,x-kLimit,y-kLimit);
        if(u==x) return left;
        return lerp(left,detail::shoreDistance(coast,x+1-kLimit,y-kLimit),u-x);
    };
    return v==z?row(z):lerp(row(z),row(z+1),v-z);
}

Ink radarColor(Arena arena,Vec3 point,float depth) {
    // Bake the same traversable surfaces as the simulation into the atlas
    // once. Keep the land palette muted under the live tactical symbols.
    if(depth<-.65f) {
        switch(landSurface(arena,point)) {
            case Surface::Mud:return rgb(0x3b342d);
            case Surface::Road:return rgb(0x334651);
            default:return rgb(0x172b33);
        }
    }
    if(depth<4.f) return rgb(0x54b1c2);
    const float t=smoothstep(4.f,44.f,depth);
    const auto green=uint32_t(lerp(119.f,62.f,t));
    const auto blue=uint32_t(lerp(156.f,103.f,t));
    return rgb(0x140000u | (green<<8) | blue);
}

// The setup screen has no fog or moving units. Use the extra contrast to
// show the actual ridges and road network on each landscape. Starts, ore,
// drills and intact blocks are added from the selected file at draw time.
Ink reliefColor(Arena arena,Vec3 p) {
    constexpr Ink soil[]={rgb(0x697980),rgb(0xb16c49),rgb(0xb1c4cb),rgb(0x477450),
                          rgb(0x79865b),rgb(0xc69e65),rgb(0x79675a),rgb(0xac733c),
                          rgb(0x668174),rgb(0x788088),rgb(0xbd9e54),rgb(0x70a666),
                          rgb(0x779459),rgb(0xc8aa72),rgb(0x466948),rgb(0xaccad9),rgb(0x798263)};
    static_assert(std::size(soil)==arenaCount);
    const float depth=chartDepth(arena,p);
    if(depth>=-.65f) return radarColor(arena,p,depth);
    const auto surface=landSurface(arena,p);
    if(surface==Surface::Road) return rgb(0x384448);
    const auto normal=groundNormal(arena,p);
    const float light=std::clamp(.94f-.93f*normal.x-.65f*normal.z+.018f*groundHeight(arena,p),.55f,1.42f);
    const float intensity=surface==Surface::Mud?.78f*light:light;
    auto channel=[&](int bit) {
        return uint32_t(std::min(255.f,float((soil[int(arena)]>>bit)&255)*intensity))<<bit;
    };
    return 0xff000000u|channel(0)|channel(8)|channel(16);
}

// Bake the physical ledges into both map scales. A light crest along the
// northwestern lip distinguishes a ridge from the flat roof of a city lot.
void stampRidges(Atlas& atlas,Arena arena,Rect uv) {
    const int width=int(uv.w)+1,height=int(uv.h)+1,stride=width+2;
    std::vector<unsigned char> rock((height+2)*stride);
    auto world=[](int i,float span) {return kLimit*(2.f*i/span-1.f);};
    auto stamp=[&](const titan::Cover& block) {
        const auto axis=[](float v,float scale) {
            return int(std::round((v/kLimit+1.f)*.5f*scale));
        };
        const int x0=axis(block.center.x-block.half.x,uv.w);
        const int z0=axis(block.center.z-block.half.z,uv.h);
        const int x1=axis(block.center.x+block.half.x,uv.w);
        const int z1=axis(block.center.z+block.half.z,uv.h);
        for(int z=std::max(0,z0);z<std::min(height,z1+1);++z) {
            if(std::abs(world(z,uv.h)-block.center.z)>block.half.z) continue;
            for(int x=std::max(0,x0);x<std::min(width,x1+1);++x)
                if(std::abs(world(x,uv.w)-block.center.x)<=block.half.x)
                    rock[(z+1)*stride+x+1]=1;
        }
    };
    for(const auto& block:cliffsFor(arena)) stamp(block);
    for(const auto& lot:coverFor(arena))
        if(lot.kind==titan::CoverKind::NorthApproach) stamp(titan::crossing::reserve(lot));
    for(int z=0;z<height;++z) {
        auto* row=atlas.pixels.data()+(int(uv.y)+z)*Atlas::width+int(uv.x);
        for(int x=0;x<width;++x) {
            const int i=(z+1)*stride+x+1;
            if(!rock[i]) continue;
            const bool lip=!rock[i-stride] || !rock[i-1];
            row[x]=lip?rgb(0x9b9a91):!rock[i+stride] || !rock[i+1]?rgb(0x1b2022):rgb(0x494544);
        }
    }
}

void makeRadarMaps(Atlas& atlas) {
    for(int i=0;i<arenaCount;++i) {
        const auto chart=Hud::terrainUV(Arena(i)),radar=Hud::radarUV(Arena(i));
        for(int y=0;y<chartH;++y) {
            const float z=kLimit*(2.f*y/(chartH-1)-1.f);
            auto* dst=atlas.pixels.data()+(int(chart.y)+y)*Atlas::width+int(chart.x);
            for(int x=0;x<chartW;++x)
                dst[x]=reliefColor(Arena(i),{kLimit*(2.f*x/(chartW-1)-1.f),0,z});
        }
        for(int y=0;y<radarH;++y) {
            const float z=kLimit*(2.f*y/(radarH-1)-1.f);
            auto* dst=atlas.pixels.data()+(int(radar.y)+y)*Atlas::width+int(radar.x);
            for(int x=0;x<radarW;++x) {
                const float east=kLimit*(2.f*x/(radarW-1)-1.f);
                const Vec3 point{east,0,z};
                dst[x]=radarColor(Arena(i),point,chartDepth(Arena(i),point));
            }
        }
        stampRidges(atlas,Arena(i),Hud::terrainUV(Arena(i)));
        stampRidges(atlas,Arena(i),Hud::radarUV(Arena(i)));
    }
}

// ASCII, Latin-1, Russian, Ukrainian and the punctuation used by the interface.
constexpr std::wstring_view extras = L"ЁёЄєІіЇїҐґŒœŸẞŠšŽžʼ‘’“”„–—‑…•−←→↑↓↔✓★№™€";
constexpr int glyphCount = 95 + 96 + 64 + int(extras.size());
static_assert(glyphCount <= Hud::maxGlyphs);
constexpr wchar_t letterAt(int i) {
    if (i < 95) return wchar_t(i + 32);
    if (i < 191) return wchar_t(i - 95 + 160);
    if (i < 255) return wchar_t(i - 191 + 0x410);
    return extras[i-255];
}

int glyphIndex(char32_t c) {
    if (c >= 32 && c <= 126) return int(c) - 32;
    if (c == 0xa0 || c == 0x202f || c == '\t') return 0;
    if (c >= 160 && c <= 255) return int(c) - 160 + 95;
    if (c >= 0x410 && c < 0x450) return int(c) - 0x410 + 191;
    if (c <= 0xffff) {
        const auto i = extras.find(wchar_t(c));
        if (i != extras.npos) return 255 + int(i);
    }
    return '?' - 32;
}

// Consume one UTF-8 scalar. A malformed lead byte cannot swallow the next
// valid character or address a glyph outside the atlas.
char32_t nextLetter(std::string_view& text) {
    const auto first = static_cast<unsigned char>(text.front());
    text.remove_prefix(1);
    if (first < 128) return first;
    if (first < 0xc2 || first > 0xf4) return 0xfffd;
    const int count = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
    char32_t cp = first & (0x3fu >> count);
    for (int i = 0; i < count; ++i) {
        if (text.empty() || (text.front() & 0xc0) != 0x80) return 0xfffd;
        cp = (cp << 6) | (text.front() & 63);
        text.remove_prefix(1);
    }
    if ((count == 2 && cp < 0x800) || (count == 3 && cp < 0x10000) ||
        (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff) return 0xfffd;
    return cp;
}

#ifdef __APPLE__
template<class T> auto ownedCF(T value) {
    if(!value) throw std::runtime_error("Cannot allocate HUD font resources");
    return std::unique_ptr<std::remove_pointer_t<T>,decltype(&CFRelease)>(value,&CFRelease);
}
// Core Text resolves fallback fonts per scalar, including Cyrillic and symbols.
std::vector<uint32_t> renderLetters(Hud& hud) {
    std::vector<uint32_t> pixels(Atlas::width*sheetHeight);
    auto space=ownedCF(CGColorSpaceCreateDeviceRGB());
    auto context=ownedCF(CGBitmapContextCreate(pixels.data(),Atlas::width,sheetHeight,8,Atlas::width*4,
                                              space.get(),kCGImageAlphaPremultipliedLast));
    auto ctx=context.get();
    CGContextSetRGBFillColor(ctx,1,1,1,1);
    CGContextSetShouldSmoothFonts(ctx,false);
    for(int face=0;face<2;++face) {
        auto base=ownedCF(CTFontCreateWithName(face?CFSTR("HelveticaNeue-Bold"):CFSTR("HelveticaNeue-Medium"),38,nullptr));
        for(int i=0;i<glyphCount;++i) {
            const UniChar ch=UniChar(letterAt(i));
            auto str=ownedCF(CFStringCreateWithCharacters(nullptr,&ch,1));
            auto fallback=ownedCF(CTFontCreateForString(base.get(),str.get(),CFRangeMake(0,1)));
            auto font=fallback.get();
            CGGlyph glyph{};
            CTFontGetGlyphsForCharacters(font,&ch,&glyph,1);
            const float advance=CTFontGetAdvancesForGlyphs(font,kCTFontOrientationHorizontal,&glyph,nullptr,1);
            const int cell=face*glyphCount+i;
            const int x=cell%columns*cellWidth,y=cell/columns*cellHeight;
            const CGPoint origin=CGPointMake(x+4,sheetHeight-y-39);
            CGContextSaveGState(ctx);
            CGContextClipToRect(ctx,CGRectMake(x,sheetHeight-y-cellHeight,cellWidth,cellHeight));
            CTFontDrawGlyphs(font,&glyph,&origin,1,ctx);
            CGContextRestoreGState(ctx);
            const int w=std::min(cellWidth,(int(std::ceil(advance))+11)&~3);
            hud.glyphs[face][i]={float(x),float(y),float(w),float(cellHeight),advance};
        }
    }
    return pixels;
}
#else
struct FontSheet {
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP image{};
    HFONT fonts[2]{};
    ~FontSheet() {
        if (dc) DeleteDC(dc);
        if (image) DeleteObject(image);
        for (auto font : fonts) if (font) DeleteObject(font);
    }
};

#endif

void quad(std::vector<OverlayVertex>& out, OverlayVertex a, OverlayVertex b,
          OverlayVertex c, OverlayVertex d) {
    out.insert(out.end(), {a, b, c, a, c, d});
}
} // namespace

RadarProjection::RadarProjection(const Camera& camera,Rect bounds):extent(camera.mapLimit) {
    const auto right=camera.right(),down=camera.down();
    const float width=2*extent*(std::abs(right.x)+std::abs(right.z));
    const float height=2*extent*(std::abs(down.x)+std::abs(down.z));
    const float scale=.98f*std::min(bounds.w/width,bounds.h/height);
    center={bounds.x+.5f*bounds.w,bounds.y+.5f*bounds.h};
    east=Vec2{right.x,down.x}*scale;
    south=Vec2{right.z,down.z}*scale;
}

Vec3 RadarProjection::unproject(Vec2 p) const {
    const float area=cross(east,south);
    p-=center;
    return {cross(p,south)/area,0,cross(east,p)/area};
}

bool RadarProjection::contains(Vec2 p) const {
    const Vec3 point=unproject(p);
    return std::max(std::abs(point.x),std::abs(point.z))<=extent+.01f;
}

std::vector<Vec2> RadarProjection::footprint(const Camera& camera) const {
    // Clip the tactical camera's ground trapezoid against world bounds first.
    // A screen-space rectangle would include the empty corners of the radar.
    std::vector<Vec3> polygon,next;
    polygon.reserve(8);
    next.reserve(8);
    const float right=camera.width-camera.sidebar;
    for(Vec2 screen:{Vec2{0,0},{right,0},{right,camera.height},{0,camera.height}})
        polygon.push_back(camera.atHeight(screen,0));
    for(int axis:{0,2}) for(float sign:{-1.f,1.f}) {
        if(polygon.empty()) return {};
        next.clear();
        auto a=polygon.back();
        float da=extent-sign*a[axis];
        for(Vec3 b:polygon) {
            const float db=extent-sign*b[axis];
            if((da<0)!=(db<0)) next.push_back(lerp(a,b,da/(da-db)));
            if(db>=0) next.push_back(b);
            a=b;
            da=db;
        }
        polygon.swap(next);
    }
    std::vector<Vec2> result;
    result.reserve(polygon.size());
    for(Vec3 p:polygon) result.push_back(project(p));
    return result;
}

Rect Hud::radarUV(Arena arena) {
    if(int(arena)>=firstSheet) {
        const auto chart=terrainUV(arena);
        return {chart.x+chartW,chart.y,radarW-1.f,radarH-1.f};
    }
    return {previewWidth+int(arena)*radarW+.5f,radarTop+.5f,radarW-1.f,radarH-1.f};
}

Rect Hud::terrainUV(Arena arena) {
    if(int(arena)>=firstSheet) {
        const int index=int(arena)-firstSheet;
        return {index%pairsPerRow*pairW+.5f,extraTop+index/pairsPerRow*pairH+.5f,chartW-1.f,chartH-1.f};
    }
    return {int(arena)%chartCols*chartW+.5f,chartTop+int(arena)/chartCols*chartH+.5f,chartW-1.f,chartH-1.f};
}

void Hud::radarImage(const RadarProjection& radar,Arena arena,bool relief) {
    const Rect uv=relief?terrainUV(arena):radarUV(arena);
    const auto corner=[&](float x,float z) {
        const Vec2 texel{(uv.x+x*uv.w)/Atlas::width,(uv.y+z*uv.h)/Atlas::height};
        const Vec3 position{(2*x-1)*kLimit,0,(2*z-1)*kLimit};
        return OverlayVertex{radar.project(position),texel,rgb(0xffffff)};
    };
    const float lo=.5f*(1.f-radar.extent/kLimit),hi=1.f-lo;
    quad(*vertices,corner(lo,lo),corner(hi,lo),corner(hi,hi),corner(lo,hi));
}

void Hud::terrainMarks(Vec2 center,Vec2 east,Vec2 south,float extent,const std::vector<titan::TerrainStamp>& stamps,bool houses) {
    using enum TerrainTool;
    for(const auto& stamp:stamps) {
        if(!houses && stamp.tool==House) continue;
        const float r=terrainRadius(stamp.tool);
        const auto vertex=[&](float x,float z) {
            return center+east*std::clamp(stamp.x+x,-extent,extent)+south*std::clamp(stamp.z+z,-extent,extent);
        };
        if(stamp.tool==House || stamp.tool==Road) {
            const auto ink=stamp.tool==House?rgb(0x9a8d83):rgb(0x687278);
            const float d=stamp.tool==House?8.f:r;
            tri(vertex(-r,-d),vertex(r,-d),vertex(r,d),ink);
            tri(vertex(-r,-d),vertex(r,d),vertex(-r,d),ink);
        } else {
            const auto ink=stamp.tool==Water?rgb(0x195779):stamp.tool==Raise?rgb(0xdbc699,110):
                            stamp.tool==Lower?rgb(0x596c51,135):rgb(0x53463e);
            auto prev=vertex(r,0);
            for(int i=1;i<=12;++i) {
                const float angle=i*0.523598776f;
                const auto point=vertex(r*std::cos(angle),r*std::sin(angle));
                tri(vertex(0,0),prev,point,ink);
                prev=point;
            }
        }
    }
}

void Hud::radarFog(const RadarProjection& radar,const Battle& battle) {
    if(battle.sight.empty()) return;
    const auto at=[&](float x,float z) {
        const Vec3 position{(2*x-1)*kLimit,0,(2*z-1)*kLimit};
        return OverlayVertex{radar.project(position),{x-20.f,z},white};
    };
    const float lo=.5f*(1.f-radar.extent/kLimit),hi=1.f-lo;
    quad(*vertices,at(lo,lo),at(hi,lo),at(hi,hi),at(lo,hi));
}

void bakePortraits(Atlas& atlas);
Atlas Hud::makeAtlas() {
    Atlas atlas;
    atlas.pixels.resize(Atlas::width * Atlas::height, 0x00ffffffu);
    makeRadarMaps(atlas);

#ifdef __APPLE__
    const auto sheet=renderLetters(*this);
    const auto* bits=sheet.data();
#else
    FontSheet sheet;
    auto dc = sheet.dc;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = Atlas::width;
    info.bmiHeader.biHeight = -sheetHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits{};
    sheet.image = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dc || !sheet.image || !SelectObject(dc, sheet.image))
        throw std::runtime_error("Could not create the HUD character sheet");
    PatBlt(dc, 0, 0, Atlas::width, sheetHeight, BLACKNESS);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255,255,255));
    SetTextAlign(dc, TA_LEFT | TA_BASELINE);
    for (int face = 0; face < 2; ++face) {
        sheet.fonts[face] = CreateFontW(-38, 0, 0, 0, face ? FW_BOLD : FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH,
            face ? L"Bahnschrift" : L"Segoe UI");
        if (!sheet.fonts[face] || !SelectObject(dc, sheet.fonts[face]))
            throw std::runtime_error("Could not select the HUD font");
        for (int c = 0; c < glyphCount; ++c) {
            const wchar_t letter = letterAt(c);
            const int cell = face * glyphCount + c;
            const int x = cell % columns * cellWidth;
            const int y = cell / columns * cellHeight;
            const RECT clip{x,y,x+cellWidth,y+cellHeight};
            WORD glyph{};
            if (face && GetGlyphIndicesW(dc, &letter, 1, &glyph, GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR &&
                glyph == 0xffff) {
                glyphs[face][c] = glyphs[0][c];
                continue;
            }
            SIZE extent{};
            if (!GetTextExtentPoint32W(dc, &letter, 1, &extent) ||
                !ExtTextOutW(dc, x+4, y+39, ETO_CLIPPED, &clip, &letter, 1, nullptr))
                throw std::runtime_error("Could not rasterize a HUD character");
            // Pad the bearings and descenders without changing the pen advance.
            const int w = std::min(cellWidth, (int(extent.cx)+11) & ~3);
            glyphs[face][c] = {float(x), float(y), float(w), float(cellHeight), float(extent.cx)};
        }
    }
    GdiFlush();
#endif

    // Store two smaller, area-filtered copies below the original. This keeps
    // small labels stable when a single screen pixel covers several texels.
    const auto* source = static_cast<const uint32_t*>(bits);
    for (int scale : {1, 2, 4}) {
        const int left = scale == 2 ? previewWidth : 0;
        const int top = scale == 1 ? 0 : sheetHeight;
        for (int y = 0; y < sheetHeight / scale; ++y) {
            auto* dst = atlas.pixels.data() + (top+y) * Atlas::width + left;
            for (int x = 0; x < Atlas::width / scale; ++x) {
                unsigned coverage = 0;
                for (int j = 0; j < scale; ++j)
                    for (int i = 0; i < scale; ++i)
                        coverage += source[(y*scale+j)*Atlas::width+x*scale+i] & 255u;
                dst[x] |= ((coverage + scale*scale/2) / (scale*scale)) << 24;
            }
        }
    }
    bakePortraits(atlas);
    makeEnamel(atlas);
    coverArt::bake(atlas);
    atlas.pixels.front() = 0xffffffffu;
    return atlas;
}

// Hand-set TITAN mark, shared by the map plate and settings.
void Hud::masthead(Vec2 position,float scale,Ink ink) {
    const auto bar=[&](float x,float y,float w,float h) {
        rect({position.x+x*scale,position.y+y*scale,w*scale,h*scale},ink);
    };
    const auto slash=[&](float from,float to,float width) {
        const Vec2 p=position+Vec2{from,0}*scale,q=position+Vec2{to,79}*scale,offset{width*scale,0};
        tri(p,q,p+offset,ink);
        tri(q,q+offset,p+offset,ink);
    };
    for(float dx:{0.f,65.f}) {bar(dx,0,41,16);bar(dx+11,16,19,63);}
    bar(44,0,18,79);
    slash(117,103,17); slash(125,139,17); bar(117,51,25,13);
    bar(159,0,15,79);bar(189,0,15,79);slash(159,189,15);
}

void Hud::wordmark(Rect r) {
    using namespace coverArt;
    image(r,{left+1.f,top+1.f,width-2.f,titleH-2.f},rgb(0xffffff));
}

void Hud::enamel(Rect r,float scale) {
    if(scale<=0 || r.w<=0 || r.h<=0) return;
    const float pitchX=(metalW-2)*scale, pitchY=(metalH-2)*scale;
    for(float y=r.y;y<r.y+r.h;y+=pitchY) for(float x=r.x;x<r.x+r.w;x+=pitchX) {
        const float w=std::min(pitchX,r.x+r.w-x),h=std::min(pitchY,r.y+r.h-y);
        image({x,y,w,h},{metalX+1.f,metalY+1.f,w/scale,h/scale},rgb(0xffffff));
    }
}
void Hud::panel(Rect r) {
    const float s=uiScale;
    rect({r.x+2*s,r.y+4*s,r.w,r.h},rgb(0x020304,155));
    enamel(r,s);
    outline(r,rgb(0x0b0e10),2*s);
    rect({r.x+2*s,r.y+2*s,r.w-4*s,s},rgb(0x869397));
    rect({r.x+2*s,r.y+3*s,s,r.h-5*s},rgb(0x626e73));
    rect({r.x+2*s,r.y+r.h-4*s,r.w-4*s,2*s},rgb(0x12171a));
}
void Hud::recess(Rect r,Ink color) {
    const float s=uiScale;
    enamel(r,s);
    rect(r,alpha(color,.79f));
    outline(r,rgb(0x0d1114),s);
    rect({r.x+s,r.y+s,r.w-2*s,2*s},rgb(0x040608,165));
    rect({r.x,r.y+r.h-s,r.w,s},rgb(0x738089,173));
}

// Only move complete triangles laid over this control, never adjacent
// labels or the surrounding HUD. Vertices are shared by all graphics APIs.
void Hud::settle() {
    if(travel.w<=0) return;
    for(size_t i=faceStart;i+2<vertices->size();i+=3) {
        auto* v=vertices->data()+i;
        if(travel.contains(v[0].position) && travel.contains(v[1].position) && travel.contains(v[2].position))
            for(int j=0;j<3;++j) v[j].position.y+=uiScale;
    }
    travel={};
}

void Hud::control(Rect r,Ink finish) {
    using namespace coverArt;
    settle();
    if(r.w<=0 || r.h<=0) return;
    if(collectControls) controls.push_back(r);
    const bool disabled=finish==chrome::disabled;
    const bool pressed=!disabled && down(r);
    const bool pale=finish==chrome::primary(false) || finish==chrome::primary(true);
    const bool selected=finish==chrome::selected;
    const bool hot=finish==chrome::button(true) || finish==chrome::primary(true) ||
                   (selected && r.contains(pointer));
    const auto kind=disabled?Locked:pale?(pressed?LightDown:hot?LightHot:Light):
                    pressed?Down:hot?Lit:selected?Latched:Steel;
    const float u=left+float(kind%2*keyW),v=top+titleH+float(kind/2*keyH);
    // Keep milled corners and the depth of the rim independent of aspect ratio.
    const float lip=std::min({11.f*uiScale,r.w*.24f,r.h*.20f});
    const float x[]{r.x,r.x+lip,r.x+r.w-lip,r.x+r.w};
    const float y[]{r.y,r.y+lip,r.y+r.h-lip,r.y+r.h};
    const float a[]{u+.5f,u+12,u+keyW-12,u+keyW-.5f};
    const float b[]{v+.5f,v+12,v+keyH-12,v+keyH-.5f};
    for(int j=0;j<3;++j) for(int i=0;i<3;++i)
        image({x[i],y[j],x[i+1]-x[i],y[j+1]-y[j]},
              {a[i],b[j],a[i+1]-a[i],b[j+1]-b[j]},rgb(0xffffff));
    if(pressed) {
        faceStart=vertices->size();
        travel={r.x-uiScale,r.y-uiScale,r.w+2*uiScale,r.h+2*uiScale};
    }
}

void Hud::tri(Vec2 a, Vec2 b, Vec2 c, Ink ink) {
    vertices->insert(vertices->end(), {{a,solid,ink}, {b,solid,ink}, {c,solid,ink}});
}

// Button icons share the control's coordinate system and pressed travel.
// A second head distinguishes page jumps from single steps.
void Hud::arrow(Rect box,bool right,Ink ink,bool page) {
    const float span=page?28.f:22.f;
    const float scale=std::min({uiScale,box.w/(span+5),box.h/23.f});
    const Vec2 middle{box.x+box.w*.5f,box.y+box.h*.5f};
    const auto point=[&](float x,float y) {
        return middle+Vec2{(right?x:-x)*scale,y*scale};
    };
    const float tip=span*.5f;
    line(point(-tip,0),point(tip-(page?17:10),0),3.4f*scale,ink);
    for(int i=0;i<(page?2:1);++i) {
        const float x=tip-i*7.f;
        const Vec2 a=point(x-10,-8),b=point(x,0),c=point(x-10,8);
        if(page && !i) {
            const auto inner=point(x-5,0);
            tri(a,b,inner,ink);
            tri(inner,b,c,ink);
        } else tri(a,b,c,ink);
    }
}

void Hud::line(Vec2 a, Vec2 b, float width, Ink ink) {
    const Vec2 d = b-a;
    if (width <= 0 || dot(d,d) <= .000001f) return;
    const Vec2 n = normalize(Vec2{-d.y,d.x}) * (.5f*width);
    quad(*vertices, {a-n,solid,ink}, {b-n,solid,ink}, {b+n,solid,ink}, {a+n,solid,ink});
}

void Hud::circle(Vec2 p, float radius, Ink ink) {
    ring(p, radius*.5f, radius, ink);
}

void Hud::ring(Vec2 p, float radius, float width, Ink ink, float progress) {
    if (radius <= 0 || width <= 0 || progress <= 0) return;
    const float outer = radius + width*.5f;
    const float inner = std::max(0.f, radius - width*.5f);
    const float fraction = saturate(progress);
    const int steps = int(std::ceil(fraction * std::clamp(7.f*std::sqrt(outer), 12.f, 192.f)));
    const float angle=2*kPi<float>*fraction/steps;
    const float sn=std::sin(angle),cs=std::cos(angle);
    Vec2 a{0,-1};
    for (int i = 1; i <= steps; ++i) {
        const Vec2 b=i==steps && fraction==1.f?Vec2{0,-1}:Vec2{cs*a.x-sn*a.y,sn*a.x+cs*a.y};
        if (inner > 0) {
            quad(*vertices, {p+a*inner,solid,ink}, {p+a*outer,solid,ink},
                            {p+b*outer,solid,ink}, {p+b*inner,solid,ink});
        } else tri(p, p+a*outer, p+b*outer, ink);
        a = b;
    }
}

void Hud::rect(Rect r, Ink ink) {
    if (r.w <= 0 || r.h <= 0) return;
    quad(*vertices, {{r.x,r.y},solid,ink}, {{r.x+r.w,r.y},solid,ink},
                    {{r.x+r.w,r.y+r.h},solid,ink}, {{r.x,r.y+r.h},solid,ink});
}

void Hud::outline(Rect r, Ink ink, float width) {
    if (width <= 0) return;
    if (2*width >= std::min(r.w,r.h)) return rect(r,ink);
    rect({r.x,r.y,r.w,width},ink);
    rect({r.x,r.y+r.h-width,r.w,width},ink);
    rect({r.x,r.y+width,width,r.h-2*width},ink);
    rect({r.x+r.w-width,r.y+width,width,r.h-2*width},ink);
}

void Hud::image(Rect r, Rect uv, Ink ink) {
    if (r.w <= 0 || r.h <= 0) return;
    const float u = uv.x/Atlas::width, v = uv.y/Atlas::height;
    const float endU = (uv.x+uv.w)/Atlas::width, endV = (uv.y+uv.h)/Atlas::height;
    quad(*vertices, {{r.x,r.y},{u,v},ink}, {{r.x+r.w,r.y},{endU,v},ink},
                    {{r.x+r.w,r.y+r.h},{endU,endV},ink}, {{r.x,r.y+r.h},{u,endV},ink});
}

bool Hud::supports(std::string_view text) {
    while (!text.empty()) {
        const auto c = nextLetter(text);
        if (c != '?' && c != '\n' && c != '\r' && glyphIndex(c) == '?' - 32) return false;
    }
    return true;
}

void Hud::outlinedText(float x,float y,float size,std::string_view value,Ink color,bool bold,float radius) {
    const Ink outline=color&0xff000000u;
    // Decode and lay out the glyphs once. Emit the face last, above all
    // eight copies of the outline, even where neighboring glyphs overlap.
    auto& out=*vertices;
    const size_t start=out.size();
    text(x,y,size,value,color,0,bold);
    const size_t count=out.size()-start;
    constexpr float d=.707107f;
    constexpr Vec2 offsets[]={{1,0},{d,d},{0,1},{-d,d},{-1,0},{-d,-d},{0,-1},{d,-d}};
    for(size_t layer=1;layer<=std::size(offsets);++layer) {
        for(size_t i=0;i<count;++i) {
            auto v=out[start+i];
            if(layer<std::size(offsets)) {
                v.position+=offsets[layer]*radius;
                v.color=outline;
            }
            out.push_back(v);
        }
    }
    for(size_t i=start;i<start+count;++i) {
        out[i].position+=offsets[0]*radius;
        out[i].color=outline;
    }
}

float Hud::measure(float size, std::string_view s, bool bold, float tracking) const {
    float width = 0, widest = 0;
    bool first = true;
    while (!s.empty()) {
        const char32_t c = nextLetter(s);
        if (c == '\r') continue;
        if (c == '\n') {
            widest = std::max(widest, width);
            width = 0;
            first = true;
        } else {
            width += glyphs[bold][glyphIndex(c)].advance * (size/lineHeight) + (first ? 0 : tracking);
            first = false;
        }
    }
    return std::max(widest, width);
}

void Hud::text(float x, float y, float size, std::string_view s, Ink ink, float align, bool bold, float tracking) {
    if (size <= 0) return;
    const float k = size / lineHeight;
    const float mip = size < 11.5f ? .25f : size < 28 ? .5f : 1.f;
    const float u = mip == .5f ? float(previewWidth) : 0.f;
    const float v = mip == 1 ? 0.f : float(sheetHeight);
    while (!s.empty()) {
        const auto end = s.find('\n');
        auto row = s.substr(0,end);
        float pen = align == 0 ? x : x - measure(size,row,bold,tracking) * align;
        while (!row.empty()) {
            const char32_t c = nextLetter(row);
            if (c == '\r') continue;
            const int slot = glyphIndex(c);
            const Glyph& g = glyphs[bold][slot];
            if (slot) image({pen-4*k,y-6*k,g.w*k,g.h*k},
                {u+g.x*mip,v+g.y*mip,g.w*mip,g.h*mip},ink);
            pen += g.advance*k + tracking;
        }
        if (end == s.npos) break;
        s.remove_prefix(end+1);
        y += size;
    }
}

namespace {
// A 42-unit stencil grid. Open slots remain transparent over selected
// and idle cards. Each plate is a convex fan.
struct Stencil {
    Hud& hud;
    Vec2 center;
    float scale;
    Ink ink;
    bool mirror = false;
    Vec2 point(Vec2 p) const {
        if (mirror) p.x = 42-p.x;
        return center + (p-Vec2{21,21}) * scale;
    }
    void plate(std::initializer_list<Vec2> polygon) {
        const Vec2 a = point(*polygon.begin());
        for (auto i = polygon.begin()+2; i < polygon.end(); ++i)
            hud.tri(a,point(i[-1]),point(*i),ink);
    }
    void bar(float x, float y, float w, float h) {
        hud.rect({center.x+((mirror ? 42-x-w : x)-21)*scale,center.y+(y-21)*scale,w*scale,h*scale},ink);
    }
    void stroke(Vec2 a, Vec2 b, float weight = 3) { hud.line(point(a),point(b),weight*scale,ink); }
    void dot(Vec2 p, float radius) { hud.circle(point(p),radius*scale,ink); }
    void loop(Vec2 p, float radius, float width) { hud.ring(point(p),radius*scale,width*scale,ink); }
    void roleIcon(int role);
    void buildingIcon(int index);
};

void Stencil::roleIcon(int role) {
    if(role==int(Role::Strider))role=int(Role::Brawler);
    if(role==int(Role::Bomber))role=int(Role::Helicopter);
    if(escort(Role(role)))role=int(Role::Gunboat);
    switch (role) {
    case 0: // Brawler. Recessed visor, twin cannon jackets and armored boots.
        plate({{15,10},{17,6},{25,6},{27,10}});
        plate({{12,12},{30,12},{28,21},{25,23},{17,23},{14,21}});
        bar(15,25,12,3);
        for (bool flip : {false,true}) {
            mirror = flip;
            bar(3,3,6,4);
            bar(4,8,4,5);
            plate({{1,15},{3,13},{10,13},{12,22},{9,25},{1,25}});
            plate({{10,27},{17,27},{17,34},{8,34}});
            plate({{8,35},{17,35},{17,39},{5,39}});
        }
        break;
    case 1: // Flanker. Plan view with split tread blocks and swept bow.
        bar(19,1,4,11);
        plate({{12,15},{21,9},{30,15},{30,19},{12,19}});
        plate({{12,21},{30,21},{30,28},{21,33},{12,28}});
        for (bool flip : {false,true}) {
            mirror = flip;
            plate({{3,15},{6,10},{10,10},{10,17},{3,17}});
            for (int n = 0; n < 3; ++n) bar(3,19.f+5*n,7,3);
            plate({{3,34},{10,34},{10,40},{6,40}});
            plate({{12,31},{20,35},{20,39},{12,35}});
        }
        break;
    case 2: // Marksman. Narrow shoulders, rangefinder and outboard laser rails.
        bar(24,1,2,7);
        plate({{17,9},{18,4},{23,4},{25,9}});
        plate({{14,11},{28,11},{25,20},{21,23},{17,20}});
        for (bool flip : {false,true}) {
            mirror = flip;
            plate({{6,14},{12,10},{14,16},{10,22},{4,20}});
            plate({{4,22},{8,23},{3,34},{1,33}});
            plate({{15,21},{20,24},{16,30},{11,30}});
            plate({{11,31},{16,31},{15,37},{12,37}});
            bar(8,38,8,3);
        }
        break;
    case 3: // Artillery. Side elevation with a long barrel and muzzle brake.
        plate({{19,17},{33,6},{36,10},{23,21}});
        plate({{33,4},{38,1},{42,7},{37,10}});
        plate({{5,17},{9,13},{17,13},{24,22},{22,25},{5,25}});
        plate({{2,27},{32,27},{38,31},{2,31}});
        plate({{2,33},{38,33},{34,39},{6,39}});
        break;
    case 4: // Rifleman
        plate({{7,14},{9,7},{13,4},{21,4},{25,7},{27,14}});
        bar(5,14,24,3);
        plate({{10,19},{24,19},{21,25},{14,25}});
        plate({{3,31},{12,26},{20,29},{16,38},{3,38}});
        stroke({21,38},{33,16},6);
        stroke({33,16},{39,5},3);
        bar(28,30,7,5);
        break;
    case 5: // Rocketeer
        plate({{3,28},{5,20},{10,17},{15,17},{21,23},{16,28}});
        plate({{6,30},{15,30},{12,36},{7,36}});
        stroke({11,39},{28,17},7);
        plate({{21,14},{30,4},{40,1},{39,11},{30,21}});
        plate({{21,23},{29,22},{28,29}});
        plate({{23,31},{31,28},{37,39},{19,39}});
        break;
    case 6: // Engineer with hard hat and open spanner
        bar(13,3,5,11);
        plate({{4,14},{6,8},{11,5},{11,14}});
        plate({{20,5},{25,8},{27,14},{20,14}});
        bar(2,14,27,3);
        plate({{7,19},{23,19},{20,26},{11,26}});
        plate({{2,38},{3,31},{10,28},{21,29},{15,38}});
        stroke({21,39},{34,21},6);
        plate({{28,23},{28,16},{34,12},{31,20}});
        plate({{28,23},{31,20},{33,25}});
        plate({{30,25},{33,20},{37,20},{41,16},{40,24},{35,27}});
        break;
    case 7: // Harvester
        plate({{1,9},{25,9},{25,23},{9,23}});
        plate({{27,10},{35,10},{40,19},{40,23},{27,23}});
        bar(4,25,36,4);
        for (float x : {10.f,21.f,33.f}) dot({x,34},4.4f);
        plate({{5,7},{12,2},{18,2},{22,7}});
        break;
    case 8: // Gunboat
        plate({{1,24},{41,24},{32,33},{7,33}});
        plate({{7,22},{10,14},{20,14},{23,22}});
        bar(12,4,3,10);
        bar(9,7,9,2);
        bar(26,18,8,4);
        stroke({31,18},{40,13});
        for (float x : {4.f,17.f,30.f}) bar(x,36,9,2.5f);
        break;
    case 9: // Warden. Four ducted rotors and narrow central armor.
        plate({{16,14},{21,4},{26,14},{24,33},{18,33}});
        for(bool flip:{false,true}) {
            mirror=flip;
            stroke({12,12},{19,20},4);
            stroke({12,30},{19,22},4);
            for(float y:{9.f,33.f}) {
                loop({8,y},6,3);
                dot({8,y},2);
            }
        }
        break;
    case 10: // Repair truck. Folded boom and lifting cable.
        bar(2,27,38,4);
        plate({{4,25},{4,19},{12,19},{15,25}});
        plate({{26,25},{26,15},{34,15},{39,21},{39,25}});
        stroke({9,19},{20,6},5);
        stroke({20,6},{35,4},4);
        bar(34,5,2,6);
        dot({35,12},2);
        for(float x:{8.f,18.f,33.f}) dot({x,36},4);
        break;
    case 11: // Flame tank
        plate({{2,33},{38,33},{34,39},{6,39}});
        plate({{2,31},{4,26},{30,26},{38,31}});
        bar(3,16,5,9);
        plate({{10,24},{10,15},{19,15},{24,24}});
        stroke({18,19},{28,12},5);
        plate({{27,10},{26,4},{30,7},{30,13}});
        plate({{30,7},{37,1},{35,8},{30,13}});
        plate({{30,13},{35,8},{41,10},{33,14}});
        break;
    case int(Role::Carrier):
        for(float x:{8.f,34.f})for(float y:{8.f,34.f}) {
            dot({x,y},6);
            stroke({x,y},{21,21},4);
        }
        bar(16,6,10,30);
        break;
    case int(Role::APC):
        plate({{3,24},{10,13},{34,13},{39,24}});
        plate({{2,27},{40,27},{34,35},{8,35}});
        bar(11,7,9,5);
        break;
    case int(Role::Dropship):
        bar(1,6,18,3); bar(23,6,18,3);
        bar(9,8,2,8); bar(31,8,2,8);
        plate({{2,24},{8,15},{34,15},{40,24},{33,30},{9,30}});
        bar(7,33,27,3);
        break;
    case int(Role::LandingCraft):
        plate({{1,21},{41,21},{34,33},{9,33}});
        bar(7,11,12,8);bar(12,5,3,7);
        bar(25,15,12,4);
        break;
    case int(Role::Submarine):
        plate({{1,24},{8,18},{34,18},{41,24},{33,30},{8,30}});
        bar(15,10,9,9);bar(19,5,3,7);bar(19,5,7,3);
        break;
    case int(Role::Bastion):
        plate({{2,28},{40,28},{34,37},{8,37}});
        bar(7,18,20,8);
        stroke({19,22},{36,5},6);
        break;
    case int(Role::Tank):
        // Side profile with a stepped turret, muzzle brake and running gear.
        bar(12,6,7,3);
        plate({{6,18},{10,11},{22,11},{26,18}});
        bar(22,12,16,3);bar(37,10,4,6);
        plate({{1,26},{5,20},{32,20},{39,26}});
        for(float x:{7.f,15.f,23.f,31.f}) dot({x,31},3.4f);
        break;
    case int(Role::Medic):
        bar(15,4,12,34);bar(4,15,34,12);break;
    case int(Role::GunnerBot):
    case int(Role::FlameBot):
    case int(Role::LaserBot):
        // Shared sensor head above the weapon's silhouette.
        plate({{4,13},{8,6},{20,6},{24,13}});
        plate({{6,16},{22,16},{19,22},{9,22}});
        plate({{2,37},{2,29},{8,25},{16,25},{11,37}});
        if(role==int(Role::GunnerBot)) {
            stroke({16,37},{27,22},7);
            for(float x:{0.f,6.f,12.f}) stroke({19+x,23},{28+x,11},3);
        } else if(role==int(Role::FlameBot)) {
            stroke({17,37},{26,27},7);
            plate({{24,20},{32,7},{34,18},{31,25},{25,25}});
            plate({{32,24},{40,15},{40,23},{35,27},{30,26}});
        } else {
            stroke({17,37},{27,26},7);
            stroke({26,27},{40,13},3);
            stroke({23,21},{30,14},3);
            stroke({32,30},{39,23},3);
        }
        break;
    case int(Role::Minelayer):
        loop({21,22},12,5);bar(18,3,6,6);bar(2,19,6,6);bar(34,19,6,6);bar(17,18,8,8);break;
    case int(Role::Crawler):
        bar(3,29,36,8);bar(5,16,11,11);bar(19,10,17,17);bar(24,4,7,5);break;
    case int(Role::BunkerTruck):
        plate({{2,22},{7,15},{14,15},{14,28},{2,28}});
        plate({{16,14},{20,8},{36,8},{40,14}});
        bar(18,18,20,10);bar(26,14,4,4);
        for(float x:{8.f,22.f,33.f}) dot({x,34},4);
        break;
    case int(Role::Grenadier):
        dot({20,25},13);bar(16,6,9,7);bar(22,4,11,4);stroke({31,5},{37,17},3);break;
    case int(Role::AtlasLauncher):
        bar(3,34,36,5);bar(16,13,10,19);
        plate({{16,11},{21,2},{26,11}});stroke({10,31},{16,23},4);stroke({32,31},{26,23},4);break;
    case int(Role::Crucible):
        bar(2,29,36,6);bar(6,23,27,5);
        stroke({16,22},{31,7},10);stroke({24,5},{34,15},4);
        for(float x:{7.f,17.f,27.f,35.f}) dot({x,37},3);
        break;
    case int(Role::Tempest):
        bar(2,29,36,6);bar(6,23,27,5);bar(6,11,8,12);
        stroke({14,15},{27,6},3);stroke({27,6},{24,16},3);stroke({24,16},{37,9},3);
        for(float x:{7.f,17.f,27.f,35.f}) dot({x,37},3);
        break;
    case int(Role::Resonator):
        bar(2,29,36,6);bar(6,23,27,5);bar(9,14,9,10);
        for(float x:{18.f,25.f,32.f}) {
            stroke({x,4},{x+5,12},2.6f);stroke({x+5,12},{x,20},2.6f);
        }
        for(float x:{7.f,17.f,27.f,35.f}) dot({x,37},3);
        break;
    case int(Role::Listener):
        bar(2,27,38,5);bar(4,17,10,9);bar(23,8,4,19);
        for(float x:{8.f,23.f,34.f}) dot({x,36},3);
        for(float x:{13.f,20.f,27.f,34.f}) bar(x,3,4,10);
        bar(11,7,28,3);break;
    case int(Role::Surveyor):
        bar(3,30,36,6);bar(18,16,6,15);
        plate({{4,5},{34,18},{22,23},{10,19}});stroke({20,16},{25,5},3);dot({25,5},3);break;
    case int(Role::Rotorcraft):
        bar(4,4,34,3);bar(19,7,4,7);dot({15,22},10);
        stroke({20,24},{37,16},5);bar(34,12,4,12);bar(6,34,24,3);break;
    case int(Role::Custom): // Editable blueprint
        bar(4,3,28,3);
        bar(4,6,3,33);
        bar(7,36,25,3);
        bar(29,6,3,6);
        bar(10,11,13,3);
        bar(10,17,8,3);
        plate({{16,27},{30,13},{36,19},{22,33},{15,34}});
        stroke({35,14},{39,10},8);
        break;
    }
}

void Stencil::buildingIcon(int index) {
    switch(Structure(index)) {
        case Structure::RelayPost:
            bar(6,35,30,4);bar(19,15,4,20);
            for(float x:{4.f,10.f,28.f,34.f}) bar(x,x==4 || x==34?5.f:10.f,4,14);
            stroke({12,35},{21,20},3);stroke({30,35},{21,20},3);return;
        case Structure::Forge:
            bar(2,34,38,5);bar(9,8,24,6);bar(5,3,32,5);
            bar(6,10,5,24);bar(31,10,5,24);bar(17,14,8,6);bar(14,26,14,8);return;
        case Structure::SalvageYard:
            bar(4,35,34,4);bar(8,10,5,25);
            stroke({3,14},{30,4},5);bar(28,5,3,13);
            stroke({29,17},{22,23},3);stroke({30,17},{36,23},3);bar(20,28,18,6);return;
        case Structure::CounterBattery:
            bar(4,34,34,5);bar(19,15,4,19);
            stroke({8,32},{21,15},3);stroke({34,32},{21,15},3);
            bar(5,4,32,5);bar(5,11,32,5);return;
        case Structure::LaserTower:
            bar(5,34,32,5);bar(15,21,12,13);dot({21,17},7);stroke({22,16},{38,3},3);return;
        case Structure::RotaryBattery:
            for(float x:{6.f,26.f}) {
                bar(x,4,4,17);bar(x+6,4,4,17);bar(x-1,18,12,7);
            }
            bar(12,24,18,7);bar(5,32,32,6);return;
        case Structure::Flak:
            stroke({16,24},{32,4},6);stroke({25,5},{34,12},4);
            dot({15,25},8);bar(4,33,34,5);return;
        case Structure::WireWall:
            for(float x:{4.f,20.f,36.f}) bar(x-2,6,4,32);
            for(float x:{5.f,21.f}) {stroke({x,8},{x+15,31},3);stroke({x,31},{x+15,8},3);}
            return;
        case Structure::SteelBunker:
        case Structure::SandbagBunker:
        case Structure::Bunker:
        case Structure::FieldBunker:
            plate({{3,17},{8,10},{34,10},{39,17}});
            bar(6,17,4,5);bar(19,17,4,5);bar(32,17,4,5);
            plate({{1,35},{5,22},{37,22},{41,35}});
            if(index==int(Structure::Bunker)) bar(14,5,14,4);
            else {bar(6,36,7,3);bar(29,36,7,3);}
            return;
        case Structure::Wall:
            for(float y:{6.f,26.f}) {bar(2,y,18,8);bar(22,y,18,8);}
            bar(2,16,8,8);bar(12,16,18,8);bar(32,16,8,8);return;
        case Structure::Tech:plate({{17,3},{25,3},{25,16},{37,36},{5,36},{17,16}});return;
        case Structure::Reactor:bar(3,14,10,23);bar(16,6,10,31);bar(29,14,10,23);return;
        case Structure::Jammer:stroke({4,9},{38,34},4);stroke({4,34},{38,9},4);bar(19,5,4,34);return;
        default:break;
    }
    switch (index>=int(Structure::Turret)?10+index-int(Structure::Turret):index) {
    case 0: // Headquarters
        bar(19,1,3,13);
        plate({{22,2},{34,4},{32,10},{22,9}});
        plate({{13,17},{21,12},{29,17},{29,24},{13,24}});
        for (bool flip : {false,true}) {
            mirror = flip;
            bar(3,21,8,17);
            bar(13,26,6,12);
        }
        break;
    case 1: // Power plant
        plate({{21,2},{33,2},{22,21},{7,23}});
        plate({{17,18},{35,18},{12,41}});
        break;
    case 2: // Refinery
        bar(3,15,10,23);
        bar(4,9,8,4);
        bar(16,3,9,5);
        bar(15,10,11,28);
        plate({{28,21},{31,17},{36,17},{39,21}});
        bar(28,23,11,15);
        break;
    case 3: // Barracks
        plate({{1,20},{17,6},{25,6},{41,20}});
        bar(5,22,32,4);
        bar(5,26,11,11);
        bar(26,26,11,11);
        break;
    case 4: // Factory
        plate({{3,22},{15,14},{15,22}});
        plate({{15,22},{27,14},{27,22}});
        bar(30,4,8,6);
        bar(30,12,8,10);
        bar(3,22,35,5);
        for (float x : {3.f,13.f,23.f,33.f}) bar(x,27,5,6);
        bar(3,33,35,5);
        break;
    case 5: // Silo
        plate({{8,11},{15,4},{27,4},{34,11}});
        bar(8,13,26,14);
        plate({{8,29},{34,29},{24,35},{18,35}});
        bar(8,29,4,10);
        bar(30,29,4,10);
        break;
    case 6: // Radar
        plate({{4,5},{32,28},{21,29},{11,25},{5,17}});
        stroke({19,15},{28,6});
        dot({29,5},3);
        plate({{16,27},{22,28},{26,36},{12,36}});
        bar(7,36,24,3);
        break;
    case 7: // Repair pad
        bar(16,4,10,9);
        bar(7,13,28,10);
        bar(16,23,10,9);
        bar(3,35,36,4);
        break;
    case 8: // Shipyard
        bar(3,9,36,4);
        bar(5,13,6,20);
        stroke({8,9},{17,3});
        stroke({17,3},{34,9});
        bar(29,13,3,7);
        loop({30.5f,22},3,2.5f);
        plate({{15,28},{41,28},{36,33},{19,33}});
        for (float x : {1.f,15.f,29.f}) bar(x,36,11,3);
        break;
    case 9: // Helipad
        loop({21,21},17,4);
        bar(12,11,5,20);
        bar(25,11,5,20);
        bar(17,18.5f,8,5);
        break;
    case 10: // Twin machine gun turret
        for (float x : {11.f,25.f}) {
            bar(x,3,6,4);
            bar(x+1,8,4,10);
        }
        plate({{6,25},{9,18},{33,18},{36,25},{32,30},{10,30}});
        plate({{9,32},{33,32},{39,39},{3,39}});
        break;
    case 11: // Cannon emplacement
        stroke({15,22},{34,7},7);
        stroke({33,8},{38,4},10);
        plate({{6,30},{9,21},{15,19},{23,25},{25,30}});
        plate({{7,32},{31,32},{39,39},{2,39}});
        break;
    case 12: // Missile battery
        for (float x : {4.f,17.f,30.f}) {
            const float top = x == 17 ? 1.f : 7.f;
            plate({{x,top+9},{x+4,top},{x+8,top+9}});
            bar(x,top+11,8,20-top);
        }
        bar(2,33,38,5);
        break;
    case 13: // Flame turret
        plate({{4,39},{10,33},{32,33},{38,39}});
        plate({{9,31},{12,22},{21,19},{28,22},{31,31}});
        bar(3,20,5,11);
        stroke({21,22},{28,14},6);
        plate({{25,12},{21,4},{28,7},{30,15}});
        plate({{28,7},{36,1},{35,9},{30,15}});
        plate({{30,15},{35,9},{41,13},{34,16}});
        break;
    }
}
} // namespace

void Hud::wrench(Vec2 head,float scale,Ink ink) {
    const auto outline=rgb(0x04111b);
    const auto end=head+Vec2{-16,16}*scale;
    for(int pass=0;pass<2;pass++) {
        const auto color=pass?ink:outline;
        line(end,head+Vec2{-1,1}*scale,(pass?5.f:8.f)*scale,color);
        circle(end,(pass?4.f:5.5f)*scale,color);
        circle(head,(pass?7.f:9.f)*scale,color);
    }
    circle(end,1.8f*scale,outline);
    line(head,head+Vec2{7,-7}*scale,6*scale,outline);
    circle(head,3*scale,outline);
}

void Hud::roleIcon(int role, Vec2 center, float size, Ink ink) {
    if (size > 0) Stencil{*this,center,size/42,ink}.roleIcon(role);
}

void Hud::buildingIcon(int index, Vec2 center, float size, Ink ink) {
    if (size > 0) Stencil{*this,center,size/42,ink}.buildingIcon(index);
}

} // namespace tc
