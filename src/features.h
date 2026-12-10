#pragma once
#include <deque>
#include "sdk.h"

struct s_trail { vec2 p; vec3 w; float t; float thick; bool alive; };
extern std::deque<s_trail> trails[64];

namespace features {
    void reset();
    bool bone_enabled(int id);
    int best_bone(c_game& g, const s_actor& a);
    void run(c_game& g, float dt, bool menu_open);
    void draw(c_game& g, bool menu_open);
}
