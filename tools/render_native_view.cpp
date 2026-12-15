#include "apps/native_level_renderer.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
int main(int argc,char**argv){
  if(argc!=7){std::cerr<<"usage: render-native-view <disassembly-root> <stage> <camera-x> <camera-y> <width> <height>\n";return 2;}
  try {
    const std::filesystem::path root=argv[1]; const std::string stage=argv[2];
    const int cx=std::stoi(argv[3]), cy=std::stoi(argv[4]); const auto w=std::stoul(argv[5]),h=std::stoul(argv[6]);
    // Stage 1-1's extracted dimensions are documented in Levels.asm (200x31 blocks).
    if(stage!="1-1") throw std::runtime_error("this first CLI version intentionally supports validated stage 1-1 only");
    auto level=native_level_data::LevelTileLookup::load(root/"level/1-1_BlkPlane1.bin",root/"level/1-1_BlkTileMap.bin",200,31);
    auto img=native_level_renderer::render(level,root/"level/1-1_TileData.bin",cx,cy,w,h);
    native_level_renderer::write_pgm(img,"native-level-view.pgm");
    auto palette=native_palette::load_plane(root/"art/_palCollection.pal",root/"level/1-1_PalsPlane1.bin");
    auto rgb=native_level_renderer::colorize(img,palette);
    native_level_renderer::write_ppm(rgb,"native-level-view.ppm");
    std::cout<<"Wrote native-level-view.pgm (indexed) and native-level-view.ppm (RGB from extracted plane palette)\n";
  } catch(const std::exception&e){std::cerr<<"render failed: "<<e.what()<<"\n";return 1;}
}
