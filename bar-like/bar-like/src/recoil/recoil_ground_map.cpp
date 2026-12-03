/**
 * @file recoil_ground_map.cpp
 * This file puts the map of bar-like into the slot RecoilEngine keeps its map in. Recoil's
 * simulation, its path finder and the scripts of a game read the map as grids of heights that
 * the class CReadMap holds; the class below fills those grids by asking a ground_t of bar-like,
 * so Recoil reads no map file. The ground is drawn by the scene of bar-like; the object
 * Recoil asks to draw it is made in recoil_ground_drawer.cpp, and the textures Recoil and a
 * game read the ground through are made in recoil_ground_textures.cpp. It is compiled as a
 * file of RecoilEngine is. 02-12-2026
 */

#include "bar_like_map.h"

#include <algorithm>
#include <memory>

#include "Map/BaseGroundDrawer.h"
#include "Map/ReadMap.h"
#include "Rendering/GL/myGL.h"
#include "Rendering/Map/InfoTexture/IInfoTextureHandler.h"
#include "System/Exceptions.h"
#include "System/LoadLock.h"
#include "System/Log/ILog.h"

#include "recoil_composer/ground_drawer.h"
#include "recoil_composer/ground_textures.h"

namespace {

/* The map that bar-like gave, kept until Recoil loads its map. 01-12-2026 */
recoil_map_t given_map;

/* The map of bar-like as Recoil keeps a map. The heights are asked from the ground once, in
one question for the whole rectangle, when the object is made; what Recoil's simulation
changes afterwards stays in Recoil's grids and the ground of bar-like does not learn of it.
02-12-2026 */
class ground_read_map_t final : public CReadMap {
public:
    explicit ground_read_map_t(const recoil_map_t& map);

    /* The textures Recoil and the scripts of a game read the ground through. The engine's
    own grass is not drawn on this ground, so its question about the colour under grass is
    still answered with 0, OpenGL's "no texture"; a script that asks for that colour by name
    gets the plain one. 01-12-2026 */
    void ReloadTextures() override {}
    void UpdateShadingTexture() override { textures.follow_sun(); }
    uint32_t GetMiniMapTexture() const override { return GetTexture(MAP_BASE_MINIMAP_TEX); }
    uint32_t GetShadingTexture() const override { return GetTexture(MAP_BASE_SHADING_TEX); }
    uint32_t GetHeightMapTexture() const override { return textures.heights().GetID(); }
    const MapTexture& GetHeightMapTextureObj() const override { return textures.heights(); }
    uint32_t GetTexture(uint32_t type, uint32_t = 0) const override {
        return textures.texture(type);
    }
    int2 GetTextureSize(uint32_t type, uint32_t = 0) const override {
        return textures.size(type);
    }
    void BindMiniMapTextures() const override;

    void InitGroundDrawer() override { drawer = ground_drawer_make(); }
    void KillGroundDrawer() override { drawer.reset(); }
    CBaseGroundDrawer* GetGroundDrawer() override { return drawer.get(); }

    /* The map places no trees, rocks or wrecks. 01-12-2026 */
    int GetNumFeatures() override { return 0; }
    int GetNumFeatureTypes() override { return 0; }
    void GetFeatureInfo(MapFeatureInfo*) override {}
    const char* GetFeatureTypeName(int) override { return ""; }

    unsigned char* GetInfoMap(const char* name, MapBitmapInfo* size) override;
    void FreeInfoMap(const char*, unsigned char* data) override { delete[] data; }

    void GridVisibility(CCamera*, IQuadDrawer* quads, float, int quad_size, int) override;

    int2 GetPatch(int patch_x, int patch_z) const override;
    const float3& GetUnsyncedHeightInfo(int patch_x, int patch_z) const override;

private:
    void UpdateHeightMapUnsynced(const SRectangle& corners) override;
    void UpdateHeightMapUnsyncedPost() override {}

    void copy_heights(const SRectangle& corners);
    void update_normals(const SRectangle& corners);
    void update_patches(const SRectangle& corners);

    /* Recoil keeps the heights twice: the grid the simulation counts with, and the grid the
    player's side reads, which follows the first only where the player can see. One height
    stands at every corner of a square. 01-12-2026 */
    std::vector<float> sim_heights;
    std::vector<float> seen_heights;

    ground_textures_t textures;
    std::unique_ptr<CBaseGroundDrawer> drawer;

    /* How many patches of PATCH_SIZE squares the map has along x and along z. 01-12-2026 */
    int patches_x = 0;
    int patches_z = 0;
};

/* Throws the error Recoil reports for content it cannot load when the rectangle is not one
Recoil can keep. 01-12-2026 */
void check_size(const recoil_map_t& map) {
    const bool whole_patches = map.squares_x % CReadMap::PATCH_SIZE == 0
            && map.squares_z % CReadMap::PATCH_SIZE == 0;
    if (map.squares_x <= 0 || map.squares_z <= 0 || !whole_patches)
        throw content_error("[bar-like] the map given to Recoil must have a positive number "
                "of squares along x and z, each a multiple of 128");
}

ground_read_map_t::ground_read_map_t(const recoil_map_t& map) {
    check_size(map);
    mapDims.mapx = map.squares_x;
    mapDims.mapy = map.squares_z;
    patches_x = map.squares_x / PATCH_SIZE;
    patches_z = map.squares_z / PATCH_SIZE;

    const int corners_x = map.squares_x + 1;
    const int corners_z = map.squares_z + 1;
    static_assert(SQUARE_SIZE == GROUND_STEP, "the ground answers its exact heights at the "
            "corners of Recoil's squares");
    sim_heights.resize(corners_x * corners_z);
    map.ground->heights(0.0, 0.0, corners_x, corners_z, sim_heights.data());
    seen_heights = sim_heights;

    heightMapSyncedPtr = &sim_heights;
    heightMapUnsyncedPtr = &seen_heights;
    CReadMap::Initialize();
    {
        /* Recoil loads a match on a thread of its own, which may call OpenGL only while it
        holds this lock. 01-12-2026 */
        auto lock = CLoadLock::GetUniqueLock();
        textures.create(corners_x, corners_z, map.colour);
    }

    LOG("[bar-like] the map is the ground of bar-like: %d x %d squares, heights %.1f to %.1f",
            map.squares_x, map.squares_z, GetInitMinHeight(), GetInitMaxHeight());
}

/* Recoil asks by name for a grid of bytes with one value for every two squares along each
side. The ground of bar-like says nothing yet about metal or about kinds of terrain, so both of
those grids are answered with zeros: no metal, and everywhere the first kind of terrain. No
grass grows. 01-12-2026 */
unsigned char* ground_read_map_t::GetInfoMap(const char* name, MapBitmapInfo* size) {
    const std::string asked = name;
    if (asked != "metal" && asked != "type") {
        *size = MapBitmapInfo(0, 0);
        return nullptr;
    }
    *size = MapBitmapInfo(mapDims.hmapx, mapDims.hmapy);
    return new unsigned char[mapDims.hmapx * mapDims.hmapy]();
}

/* Recoil asks which parts of the map its camera can see, as a grid of quads, and hands each
seen quad to `quads`. Every quad is answered as seen. That is right for the callers, which
check what stands in a quad on their own, and it costs them time on a large map. 01-12-2026 */
void ground_read_map_t::GridVisibility(CCamera*, IQuadDrawer* quads, float, int quad_size, int) {
    for (int z = 0; z < mapDims.mapy / quad_size; z++) {
        for (int x = 0; x < mapDims.mapx / quad_size; x++)
            quads->DrawQuad(x, z);
    }
}

int2 ground_read_map_t::GetPatch(int patch_x, int patch_z) const {
    return int2{std::clamp(patch_x, 0, patches_x - 1), std::clamp(patch_z, 0, patches_z - 1)};
}

const float3& ground_read_map_t::GetUnsyncedHeightInfo(int patch_x, int patch_z) const {
    return unsyncedHeightInfo[patch_z * patches_x + patch_x];
}

/* Recoil calls this when the player's side may see a changed part of the ground; the
rectangle is counted in corners and both its ends are inside it. 01-12-2026 */
void ground_read_map_t::UpdateHeightMapUnsynced(const SRectangle& corners) {
    copy_heights(corners);
    update_normals(corners);
    update_patches(corners);
    textures.follow_heights(seen_heights.data(), corners);
}

/* Recoil draws the ground of its small map from three textures: the light on the ground,
the picture of the ground, and the texture that shows what the player asked to see laid
over the map, such as what their units see. While nothing is laid over, the third is the
light again, as on Recoil's own maps. 01-12-2026 */
void ground_read_map_t::BindMiniMapTextures() const {
    const bool laid_over = infoTextureHandler->IsEnabled();
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, GetMiniMapTexture());
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D,
            laid_over ? infoTextureHandler->GetCurrentInfoTexture() : GetShadingTexture());
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, GetShadingTexture());
}

/* Copies the heights of the rectangle from the simulation's grid to the player's. 01-12-2026 */
void ground_read_map_t::copy_heights(const SRectangle& corners) {
    for (int z = corners.z1; z <= corners.z2; z++) {
        const auto row = sim_heights.begin() + z * mapDims.mapxp1;
        std::copy(row + corners.x1, row + corners.x2 + 1,
                seen_heights.begin() + z * mapDims.mapxp1 + corners.x1);
    }
}

/* Counts again, from the player's heights, the directions the ground faces in every square
that has a corner in the rectangle. A square is two triangles; Recoil keeps one direction for
each and one for the square. 01-12-2026 */
void ground_read_map_t::update_normals(const SRectangle& corners) {
    const int first_x = std::max(corners.x1 - 1, 0);
    const int first_z = std::max(corners.z1 - 1, 0);
    const int last_x = std::min(corners.x2, mapDims.mapxm1);
    const int last_z = std::min(corners.z2, mapDims.mapym1);

    for (int z = first_z; z <= last_z; z++) {
        for (int x = first_x; x <= last_x; x++) {
            const float* row = &seen_heights[z * mapDims.mapxp1 + x];
            const float* next_row = row + mapDims.mapxp1;
            const float3 near_half =
                    float3(row[0] - row[1], SQUARE_SIZE, row[0] - next_row[0]).Normalize();
            const float3 far_half = float3(next_row[0] - next_row[1], SQUARE_SIZE,
                    row[1] - next_row[1]).Normalize();

            const int square = z * mapDims.mapx + x;
            faceNormalsUnsynced[square * 2] = near_half;
            faceNormalsUnsynced[square * 2 + 1] = far_half;
            centerNormalsUnsynced[square] = (near_half + far_half).Normalize();
        }
    }
}

/* Counts again the lowest, the highest and the mean height the player sees in every patch the
rectangle touches. A patch owns the corners on all four of its sides. 01-12-2026 */
void ground_read_map_t::update_patches(const SRectangle& corners) {
    const int last_patch_x = std::min(corners.x2 / PATCH_SIZE, patches_x - 1);
    const int last_patch_z = std::min(corners.z2 / PATCH_SIZE, patches_z - 1);

    for (int pz = corners.z1 / PATCH_SIZE; pz <= last_patch_z; pz++) {
        for (int px = corners.x1 / PATCH_SIZE; px <= last_patch_x; px++) {
            float lowest = seen_heights[pz * PATCH_SIZE * mapDims.mapxp1 + px * PATCH_SIZE];
            float highest = lowest;
            double sum = 0;
            for (int z = pz * PATCH_SIZE; z <= (pz + 1) * PATCH_SIZE; z++) {
                for (int x = px * PATCH_SIZE; x <= (px + 1) * PATCH_SIZE; x++) {
                    const float height = seen_heights[z * mapDims.mapxp1 + x];
                    lowest = std::min(lowest, height);
                    highest = std::max(highest, height);
                    sum += height;
                }
            }
            const double count = (PATCH_SIZE + 1) * (PATCH_SIZE + 1);
            unsyncedHeightInfo[pz * patches_x + px] =
                    float3(lowest, highest, static_cast<float>(sum / count));
        }
    }
}

} // namespace

void bar_like_give_map(const recoil_map_t& map) {
    given_map = map;
    ground_drawer_forget_view();
}

const recoil_map_t& bar_like_given_map() {
    return given_map;
}

CReadMap* bar_like_read_map() {
    if (!given_map.ground)
        return nullptr;
    return new ground_read_map_t(given_map);
}
