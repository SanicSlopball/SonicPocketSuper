#include "apps/native_level_renderer.h"
#include "apps/native_palette.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    // Synthetic palette collection: palette 0 has black/red/green/blue;
    // palette 1 has white and the three primary channel maxima.
    auto dir = std::filesystem::temp_directory_path() / "spa-native-palette-test";
    std::filesystem::create_directories(dir);
    auto collection = dir / "collection.pal";
    auto assignments = dir / "plane.bin";
    {
        std::ofstream out(collection, std::ios::binary|std::ios::trunc);
        const uint16_t words[] = {0x0000,0x000f,0x00f0,0x0f00, 0x0fff,0x000f,0x00f0,0x0f00};
        for (auto w: words) { out.put(char(w&255)); out.put(char(w>>8)); }
    }
    {
        std::ofstream out(assignments, std::ios::binary|std::ios::trunc);
        for (int i=0;i<16;++i) { uint16_t id=(i==1)?1:0; out.put(char(id&255)); out.put(char(id>>8)); }
        out.put(char(0xff)); out.put(char(0xff));
    }
    auto p = native_palette::load_plane(collection, assignments);
    assert(p[0].r==0 && p[0].g==0 && p[0].b==0);
    assert(p[1].r==255 && p[1].g==0 && p[1].b==0);
    assert(p[2].r==0 && p[2].g==255 && p[2].b==0);
    assert(p[3].r==0 && p[3].g==0 && p[3].b==255);
    assert(p[4].r==255 && p[4].g==255 && p[4].b==255);
    native_level_renderer::Image8 indexed{2,1,{1,3}};
    auto rgb=native_level_renderer::colorize(indexed,p);
    assert(rgb.valid() && rgb.pixels.size()==6);
    assert(rgb.pixels[0]==255 && rgb.pixels[1]==0 && rgb.pixels[2]==0);
    assert(rgb.pixels[3]==0 && rgb.pixels[4]==0 && rgb.pixels[5]==255);
    if (argc == 2) {
        auto root=std::filesystem::path(argv[1]);
        auto real=native_palette::load_plane(root/"art/_palCollection.pal", root/"level/1-1_PalsPlane1.bin");
        (void)real;
    }
    std::filesystem::remove_all(dir);
    std::cout << "native palette assignment tests passed\n";
}
