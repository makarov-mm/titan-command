#include "battle.hpp"
#include "hud.hpp"
#include "i18n.hpp"
#include "water.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace {
using namespace tc;

void check(bool pass, std::string_view reason, std::string_view key = {}) {
    if (pass) return;
    std::cerr << reason << "  " << key << '\n';
    std::exit(1);
}

void checkDictionary() {
    check(!translationKeys().empty(), "Empty dictionary");
    for (auto key : translationKeys()) {
        check(hasTranslation(key) && tr(key, Language::English) == key, "Invalid English key", key);
        for (int i = 0; i < int(Language::Count); ++i) {
            const auto text = tr(key, Language(i));
            check(text.find_first_not_of(" \t\r\n") != text.npos, "Empty translation", key);
            check(Hud::supports(text), "Unsupported character", text);
        }
    }
    for (int i = 0; i < int(Language::Count); ++i) {
        const std::string_view name = languageName(Language(i));
        check(!name.empty() && Hud::supports(name), "Unsupported language name", name);
    }
    check(tr("Language", Language::Ukrainian) == "Мова", "Ukrainian lookup");
    check(tr("Language", Language::Russian) == "Язык", "Russian lookup");
    check(tr("Language", Language::Count) == "Language", "Invalid language fallback");
    check(!hasTranslation("Unknown key") && tr("Unknown key", Language::French) == "Unknown key",
          "Unknown key fallback");
    const auto requireKey = [](std::string_view key) { check(hasTranslation(key), "Key missing", key); };
    for (int i = 0; i < int(Structure::Count); ++i) requireKey(spec(Structure(i)).name);
    for (int i = 0; i <= int(Role::Custom); ++i) requireKey(spec(Role(i)).name);
    requireKey(spec(Design{}).name);
    for (auto key : {"Game over", "Invalid order", "Insufficient credits", "Outside map", "Site blocked",
                     "Build near your base", "Mineral field", "Drill site", "Requires barracks",
                     "Requires factory", "Requires refinery", "Requires shipyard", "Requires helipad",
                     "Build on land", "Place on the shoreline", "Keep the launch channel clear",
                     "Waiting for clear water", "Water route only", "Land route only", "No route",
                     "Land and water", "Build shipyards on the coast. Green markers show available sites.",
                     "Gunboats stay on water. Hovercraft can cross the shoreline."})
        requireKey(key);
}

void checkRadar(const Atlas& atlas) {
    for (int i=0;i<arenaCount;++i) {
        const auto uv=Hud::radarUV(Arena(i));
        check(uv.x>=0 && uv.x+uv.w<Atlas::width && uv.y>=0 && uv.y+uv.h<Atlas::height,
              "Out-of-bounds radar texture");
        int wet=0,dry=0;
        // A six-metre grid lands exactly on texel centers in both axes.
        for(int z=0;z<=40;++z) for(int x=0;x<=40;++x) {
            const int u=int(uv.x+x*uv.w/40.f),v=int(uv.y+z*uv.h/40.f);
            const auto ink=atlas.pixels[v*Atlas::width+u];
            const float depth=titan::waterDepth(Arena(i),{6.f*x-kLimit,0,6.f*z-kLimit});
            check((ink>>24)==255,"Blank radar texel");
            if(std::abs(depth)<2.f) continue;
            const bool water=ink!=rgb(0x172b33);
            check(water==(depth>0),"Radar and shore disagree",arenaCodes[i]);
            if(water) ++wet;
            else ++dry;
        }
        check(wet && dry,"Missing coast",arenaCodes[i]);
    }
}

void checkText() {
    constexpr std::string_view letters =
        "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя"
        "ҐЄІЇґєії’ʼÄÖÜäöüßÀÂÆÇÉÈÊËÎÏÔŒÙÛÜŸàâæçéèêëîïôœùûüÿÑñÁÍÓÚáíóú¿¡ÌÒìò«»–—…";
    check(Hud::supports(letters), "Missing alphabet characters");
    for (auto invalid : {"\x80", "\xc0\xaf", "\xc2", "\xd0!", "\xe0\x80\x80", "\xe2\x82",
                         "\xed\xa0\x80", "\xf0\x80\x80\x80", "\xf4\x90\x80\x80", "\xff"})
        check(!Hud::supports(invalid), "Malformed UTF-8 accepted");

    // Test the generated atlas in memory without a window or Vulkan device.
    Hud hud;
    const auto atlas = hud.makeAtlas(std::filesystem::exists("assets/arenas.bmp") ? "." : "bin");
    checkRadar(atlas);
    check(atlas.pixels.front() == 0xffffffffu, "Solid texel");
    for (const int x : {0, 416, 832, 1247})
        for (const int y : {608, 816, 1023})
            check(atlas.pixels[y*Atlas::width+x] >> 24 == 255, "Missing preview texel");
    std::vector<OverlayVertex> vertices;
    hud.vertices = &vertices;
    const auto checkIcon = [&](std::string_view key) {
        for (int i = 0; i < int(Language::Count); ++i) {
            const auto card = shortName(key,Language(i));
            check(!card.empty() && Hud::supports(card), "Invalid card label", key);
            check(hud.measure(13.f,card) <= 97.f, "Card label is too wide", card);
        }
        check(!vertices.empty() && vertices.size()%3 == 0, "Missing icon geometry", key);
        for (auto v : vertices)
            check(v.position.x >= 0 && v.position.y >= 0 && v.position.x <= 42 && v.position.y <= 42,
                  "Icon extends beyond its tile", key);
        vertices.clear();
    };
    for (int i = 0; i < int(Structure::Count); ++i) {
        hud.buildingIcon(i, {21,21}, 42, white);
        checkIcon(spec(Structure(i)).name);
    }
    for (int i = 0; i <= int(Role::Custom); ++i) {
        hud.roleIcon(i, {21,21}, 42, white);
        checkIcon(spec(Role(i)).name);
    }
    for (bool bold : {false,true}) {
        for (float size : {10.f,12.f,40.f}) {
            vertices.clear();
            hud.text(0,0,size,letters,white,0,bold);
            const auto count = std::count_if(letters.begin(), letters.end(),
                [](unsigned char c) { return (c & 0xc0) != 0x80; });
            check(hud.measure(size,letters,bold) > 0 && vertices.size() == std::size_t(count)*6,
                  "Expected one textured quad per Unicode scalar");
            for (std::size_t i = 0; i < vertices.size(); i += 6) {
                const Vec2 a = vertices[i].uv, b = vertices[i+2].uv;
                check(a.x >= 0 && a.y >= 0 && b.x <= 1 && b.y <= 1, "Invalid glyph bounds");
                bool visible = false;
                for (int y = int(a.y*Atlas::height); !visible && y < int(b.y*Atlas::height); ++y)
                    for (int x = int(a.x*Atlas::width); x < int(b.x*Atlas::width); ++x)
                        if (atlas.pixels[y*Atlas::width+x] >> 24) { visible = true; break; }
                check(visible, "Empty glyph in generated atlas");
            }
        }
    }
}
} // namespace

int main() {
    checkDictionary();
    checkText();
    std::cout << tc::translationKeys().size() << " keys checked across "
              << int(tc::Language::Count) << " languages. UTF-8 and font atlas passed.\n";
}
