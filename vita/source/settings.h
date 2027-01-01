#pragma once

#include <string>
#include <vector>

#include "platform/platform.h"

namespace t4r {

struct Settings {
    int shape = 0;    // 16:9, 4:3
    int bars = 0;     // the console's place, to the sides
    int films = 1;    // 4:3, 16:9, 16:9 cut
    int stories = 0;  // 4:3, 16:9
    int height = 0;   // 544 lines, 448, 368
    int textures = 0; // full, half
    int filter = 0;   // smooth, the console's, sharp
    int models = 0;   // Recorder::Look::models
    int lock = 0;     // 60 fps, 30
    int back = 0;     // the rear touch pad: L2 and R2, off
    int endless = 0;
    int fast_math = 0; // the fight's accuracy: the PS2's, or fast
    std::vector<Setting> lines() const { // of the display page, in the order of Console::set_display
        return {{"ASPECT RATIO", "16:9 fills the screen and shows more of the stage\nat the sides. 4:3 is the console's.", {"16:9", "4:3"}, shape},
                {"LIFE BARS", "In a fight: 4:3 keeps the console's place, 16:9\ngoes to the sides of a wide picture.", {"4:3", "16:9"}, bars},
                {"MOVIES", "4:3 is how they were made. 16:9 draws them out,\n16:9 CUT leaves out their top and bottom.", {"4:3", "16:9", "16:9 CUT"}, films},
                {"STORY PICTURES", "The paintings that tell a story. 4:3 is how they\nwere made, 16:9 draws them out.", {"4:3", "16:9"}, stories},
                {"RESOLUTION", "How finely the picture is drawn. Fewer lines are\nless work for the graphics chip.", {"544 LINES", "448 LINES", "368 LINES"}, height},
                {"TEXTURES", "Half takes a quarter of the memory and is\nquicker to draw.", {"FULL", "HALF"}, textures},
                {"TEXTURE FILTER", "Smooth filters everything, Console what the game\nfiltered, Sharp nothing.", {"SMOOTH", "CONSOLE", "SHARP"}, filter},
                {"MODELS", "For testing. Meshes is the quick way, Strips the old\none; or only the stage or the fighters as meshes.", {"MESHES", "STAGE ONLY", "FIGHTERS ONLY", "STRIPS"}, models},
                {"FRAME RATE", "30 draws only every other frame of a fight, so that it\nkeeps its speed where 60 are too many.", {"60 FPS", "30 FPS"}, lock},
                {"REAR TOUCH PAD", "L2 and R2 are the upper half of the back, left and\nright. Off: touching it does nothing.", {"L2 AND R2", "OFF"}, back}};
    }
    void load(const std::string& path);
    bool save(const std::string& path) const;
};

} // namespace t4r
