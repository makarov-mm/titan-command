#include "world/materials.hpp"

namespace titan {

std::vector<MaterialData> materialTable() {
    // Layers 0 through 3 are concrete, metal, plaster and masonry. Layer 4 holds rain ripples.
    constexpr float tri = float(kMaterialTriplanar);
    std::vector<MaterialData> t(static_cast<std::size_t>(Material::Count));
    const auto set = [&](Material m, MaterialData d) { t[std::size_t(m)] = d; };
    set(Material::Concrete, {{1, 1, 1, 1}, {0, 1 / 2.4f, 0, 1.0f}, {0, 0, 0, tri}});
    set(Material::ConcreteDark, {{0.55f, 0.55f, 0.56f, 1}, {0, 1 / 3.1f, 0, 1.0f}, {0, 0, 0, tri}});
    set(Material::GalvanizedSteel, {{0.98f, 0.95f, 0.90f, 1.15f}, {1, 1, 0.60f, 0.6f}, {0, 0, 0, 0}});  // a weathered zinc coat is half matt
    set(Material::PaintedMetal, {{1, 1, 1, 0.62f}, {2, 1 / 1.5f, 0, 0.12f}, {0, 0, 0, 0}});
    set(Material::DarkMetal, {{0.16f, 0.165f, 0.175f, 1.1f}, {1, 1, 0.75f, 0.4f}, {0, 0, 0, 0}});
    set(Material::LampWarm, {{1, 1, 1, 0.5f}, {2, 1, 0, 0}, {26, 17, 8.5f, 0}});
    set(Material::LampCold, {{1, 1, 1, 0.5f}, {2, 1, 0, 0}, {20, 23, 26, 0}});
    set(Material::SignalRed, {{1, 1, 1, 0.4f}, {2, 1, 0, 0}, {16, 0.5f, 0.2f, 0}});
    set(Material::SignalGreen, {{1, 1, 1, 0.4f}, {2, 1, 0, 0}, {0.6f, 11, 3.5f, 0}});
    set(Material::SignalAmber, {{1, 1, 1, 0.4f}, {2, 1, 0, 0}, {15, 6.0f, 0.4f, float(kMaterialBlink)}});
    set(Material::WindowGlass, {{0.035f, 0.045f, 0.055f, 0.10f}, {2, 1, 0.0f, 0}, {0, 0, 0, 0}});
    set(Material::WindowLit, {{0.5f, 0.4f, 0.3f, 0.10f}, {2, 1, 0.0f, 0}, {0.70f, 0.44f, 0.20f, float(kMaterialLamp)}});
    // Facades: the numbers after the texture layer are the width of a bay, the height of a storey and the glazed share of both.
    set(Material::FacadeGlass, {{0.10f, 0.115f, 0.13f, 1}, {1, 1.5f, 3.6f, 0.90f}, {0.62f, 0.62f, 0.62f, float(kMaterialFacade | kMaterialLamp)}});
    set(Material::FacadeConcrete, {{0.80f, 0.79f, 0.76f, 1}, {0, 3.1f, 3.0f, 0.52f}, {0.55f, 0.55f, 0.55f, float(kMaterialFacade | kMaterialLamp)}});
    set(Material::FacadeBrick, {{0.52f, 0.27f, 0.20f, 1}, {3, 4.2f, 4.0f, 0.48f}, {0.45f, 0.45f, 0.45f, float(kMaterialFacade | kMaterialLamp)}});
    set(Material::Neon, {{0.10f, 0.10f, 0.10f, 0.4f}, {2, 1, 0, 0}, {5.0f, 5.0f, 5.0f, float(kMaterialLamp)}});
    set(Material::Deck, {{0.58f,0.61f,0.64f,1}, {0,0.19f,0,0.62f}, {0,0,0,tri}});
    return t;
}

}  // namespace titan
