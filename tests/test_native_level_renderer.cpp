#include "apps/native_level_renderer.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <vector>
using namespace native_level_renderer;
int main(int argc, char** argv) {
    namespace fs=std::filesystem;
    const auto dir=fs::temp_directory_path()/"spa_native_renderer_test";
    fs::create_directories(dir);
    // One block, sixteen identical tile-map words. Every tile references pattern 0,
    // palette bank 2, with no flips. Pattern 0 encodes pen 1 at x=0, pen 2 at x=1.
    { std::ofstream o(dir/"plane.bin",std::ios::binary); o.put(0); o.put(0); }
    { std::ofstream o(dir/"map.bin",std::ios::binary); for(int i=0;i<16;i++){ o.put(char(0x00)); o.put(char(0x04)); } }
    unsigned char pattern[16]{}; pattern[1]=0x60;
    { std::ofstream o(dir/"tiles.bin",std::ios::binary); for(auto c:pattern)o.put(char(c)); }
    assert(tile_pen(pattern,0,0,false,false)==1);
    assert(tile_pen(pattern,1,0,false,false)==2);
    assert(tile_pen(pattern,7,0,true,false)==1); // horizontal flip mirrors pen 1 to x=7
    assert(tile_pen(pattern,0,7,false,true)==1); // vertical flip maps output row 7 to source row 0
    auto level=native_level_data::LevelTileLookup::load(dir/"plane.bin",dir/"map.bin",1,1);
    auto img=render(level,dir/"tiles.bin",0,0,16,8);
    assert(img.valid() && img.width==16 && img.height==8);
    assert(img.at(0,0)==9); // bank 2 * 4 + pen 1
    assert(img.at(1,0)==10); // bank 2 * 4 + pen 2
    assert(img.at(8,0)==9); // next tile repeats pattern
    // A viewport rendered in horizontal chunks must exactly match the same
    // world strip rendered in one pass. This catches camera-origin / chunk seam
    // regressions independently of the renderer's internal tile cache.
    auto panorama = render(level,dir/"tiles.bin",0,0,32,8);
    for (uint32_t chunk_x = 0; chunk_x < panorama.width; chunk_x += 8) {
      auto chunk = render(level,dir/"tiles.bin",static_cast<int32_t>(chunk_x),0,8,8);
      for (uint32_t y = 0; y < panorama.height; ++y)
        for (uint32_t x = 0; x < chunk.width; ++x)
          assert(chunk.at(x,y) == panorama.at(chunk_x+x,y));
    }
    auto clipped=render(level,dir/"tiles.bin",24,24,16,16);
    assert(clipped.at(0,0)==9);
    assert(clipped.at(8,0)==0); // beyond level's right edge
    assert(clipped.at(0,8)==0); // beyond level's bottom edge
    bool bad=false; try { (void)img.at(16,0); } catch(const std::out_of_range&) { bad=true; } assert(bad);
    fs::remove_all(dir);
    if(argc==2) {
      const fs::path root=argv[1];
      auto real=native_level_data::LevelTileLookup::load(root/"level/1-1_BlkPlane1.bin",root/"level/1-1_BlkTileMap.bin",200,31);
      const auto tile_path=root/"level/1-1_TileData.bin";
      auto view=render(real,tile_path,1200,200,480,240);
      assert(view.valid() && view.pixels.size()==480u*240u);
      for(auto p:view.pixels) assert(p<64);
      // Real Stage 1-1 asset oracle: wide render and overlapping camera windows
      // must agree pixel-for-pixel where their world coordinates overlap.
      for (const int camera_x : {0, 31, 255, 992, 1200, 2048, 4096}) {
        const auto wide = render(real,tile_path,camera_x,160,384,96);
        const auto left = render(real,tile_path,camera_x,160,192,96);
        const auto right = render(real,tile_path,camera_x+192,160,192,96);
        for (uint32_t y=0; y<wide.height; ++y) {
          for (uint32_t x=0; x<192; ++x) {
            assert(wide.at(x,y)==left.at(x,y));
            assert(wide.at(x+192,y)==right.at(x,y));
          }
        }
      }
    }
    return 0;
}
