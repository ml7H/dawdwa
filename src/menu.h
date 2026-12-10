#pragma once
#include "sdk.h"

struct s_menu_rect { float x = 0, y = 0, w = 0, h = 0; };
extern s_menu_rect g_menu_rect;

void draw_menu(c_game& g, bool& open, bool& attached);
