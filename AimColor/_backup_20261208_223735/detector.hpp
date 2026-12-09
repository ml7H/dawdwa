#pragma once

struct Point { int x, y; };

struct Target {
    bool found   = false;
    int  x       = -1;
    int  y       = -1;
    int  top     = 0;
    int  bottom  = 0;
    int  height  = 0;
    int  width   = 0;
    int  pixels  = 0;
};

class ColorDetector {
public:
    static Target FindTarget(unsigned char* buffer, int width, int height);
    static void Reset();
};